#include "OverviewThumbnails.h"

#include "ext-foreign-toplevel-list-v1-client.h"
#include "ext-image-capture-source-v1-client.h"
#include "ext-image-copy-capture-v1-client.h"
#include "hyprland-toplevel-mapping-v1-client.h"

#include <QElapsedTimer>
#include <QHash>
#include <QImage>
#include <QMutex>
#include <QQmlEngine>
#include <QQuickImageProvider>
#include <QSet>
#include <QSocketNotifier>
#include <QTimer>
#include <QTransform>

#include <cerrno>
#include <cstring>
#include <map>
#include <sys/mman.h>
#include <unistd.h>

namespace {
constexpr auto kFrameInterval = 200;
constexpr auto kStreamLimit = 8;
constexpr auto kPreviewEdge = 320;
constexpr auto kMaxBufferBytes = 64 * 1024 * 1024;
}  // namespace

class OverviewThumbnails::Frames {
 public:
  struct Frame {
    QImage image;
    quint32 revision;
  };

  class Provider final : public QQuickImageProvider {
   public:
    explicit Provider(std::shared_ptr<Frames> frames)
        : QQuickImageProvider(QQuickImageProvider::Image), frames_(std::move(frames)) {}

    QImage requestImage(const QString& key, QSize* size, const QSize&) override {
      const auto id = key.section(u'/', 0, 0);
      const auto revision = key.section(u'/', 1, 1).toUInt();
      QMutexLocker lock(&frames_->mutex);
      const auto it = frames_->images.constFind(id);
      if (it == frames_->images.cend() || it->revision != revision) {
        return {};
      }
      if (size != nullptr) {
        *size = it->image.size();
      }
      return it->image;
    }

   private:
    std::shared_ptr<Frames> frames_;
  };

  QMutex mutex;
  QHash<QString, Frame> images;
};

class OverviewThumbnails::Connection {
 public:
  Connection(OverviewThumbnails& owner, Backend backend, ResolveIdentifier resolve)
      : owner_(owner), backend_(backend), resolve_(std::move(resolve)) {
    display_ = wl_display_connect(nullptr);
    if (display_ == nullptr) {
      return;
    }
    const int fd = wl_display_get_fd(display_);
    reader_ = std::make_unique<QSocketNotifier>(fd, QSocketNotifier::Read);
    writer_ = std::make_unique<QSocketNotifier>(fd, QSocketNotifier::Write);
    writer_->setEnabled(false);
    QObject::connect(reader_.get(), &QSocketNotifier::activated, &timer_, [this] {
      if (wl_display_dispatch(display_) < 0) {
        fail();
        return;
      }
      tick();
    });
    QObject::connect(writer_.get(), &QSocketNotifier::activated, &timer_, [this] { flush(); });
    QObject::connect(&timer_, &QTimer::timeout, &timer_, [this] { tick(); });
    registry_ = wl_display_get_registry(display_);
    wl_registry_add_listener(registry_, &kRegistryListener, this);
    initial_sync_ = wl_display_sync(display_);
    wl_callback_add_listener(initial_sync_, &kSyncListener, this);
    clock_.start();
    timer_.start(kFrameInterval);
    flush();
  }

  ~Connection() { disconnect(); }
  [[nodiscard]] bool active() const { return display_ != nullptr && supported(); }
  void setWindows(const QStringList& ids) {
    desired_ = ids;
    tick();
  }

 private:
  struct Toplevel {
    Connection& connection;
    ext_foreign_toplevel_handle_v1* handle;
    QString identifier{};
    QString address{};
    bool announced{false};
    bool closed{false};

    ~Toplevel() { ext_foreign_toplevel_handle_v1_destroy(handle); }
  };

  struct Stream {
    Connection& connection;
    Toplevel& toplevel;
    QString id;
    ext_image_capture_source_v1* source{};
    ext_image_copy_capture_session_v1* session{};
    ext_image_copy_capture_frame_v1* frame{};
    wl_buffer* buffer{};
    void* pixels{MAP_FAILED};
    size_t bytes{};
    QSize size;
    QSize pending_size;
    QSize buffer_size;
    uint32_t format{};
    uint32_t pending_format{};
    uint32_t buffer_format{};
    uint32_t transform{};
    qint64 next_request{};
    bool pending_shm{false};
    bool has_shm{false};
    bool stopped{false};

    ~Stream() { releaseSession(); }

    void releaseSession() {
      finishFrame();
      if (session != nullptr) {
        ext_image_copy_capture_session_v1_destroy(session);
        ext_image_capture_source_v1_destroy(source);
        session = nullptr;
        source = nullptr;
      }
      releaseBuffer();
    }

    void finishFrame() {
      if (frame != nullptr) {
        ext_image_copy_capture_frame_v1_destroy(frame);
        frame = nullptr;
      }
    }

    void releaseBuffer() {
      if (buffer != nullptr) {
        wl_buffer_destroy(buffer);
        buffer = nullptr;
      }
      if (pixels != MAP_FAILED) {
        munmap(pixels, bytes);
        pixels = MAP_FAILED;
      }
    }

    bool allocateBuffer() {
      const auto length = qint64(size.width()) * size.height() * 4;
      if (length <= 0 || length > kMaxBufferBytes) {
        return false;
      }
      const int fd = memfd_create("holonight-overview", MFD_CLOEXEC);
      if (fd < 0) {
        return false;
      }
      if (ftruncate(fd, length) == 0) {
        pixels = mmap(nullptr, length, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
      }
      if (pixels != MAP_FAILED) {
        bytes = length;
        auto* pool = wl_shm_create_pool(connection.shm_, fd, static_cast<int>(bytes));
        buffer = wl_shm_pool_create_buffer(pool, 0, size.width(), size.height(), size.width() * 4, format);
        wl_shm_pool_destroy(pool);
        buffer_size = size;
        buffer_format = format;
      }
      close(fd);
      return buffer != nullptr;
    }

    void request(qint64 now) {
      if (stopped || frame != nullptr || !has_shm || now < next_request) {
        return;
      }
      next_request = now + kFrameInterval;
      if (buffer_size != size || buffer_format != format) {
        releaseBuffer();
      }
      if (buffer == nullptr && !allocateBuffer()) {
        connection.clearFrame(id);
        return;
      }
      frame = ext_image_copy_capture_session_v1_create_frame(session);
      transform = WL_OUTPUT_TRANSFORM_NORMAL;
      ext_image_copy_capture_frame_v1_add_listener(frame, &kFrameListener, this);
      ext_image_copy_capture_frame_v1_attach_buffer(frame, buffer);
      ext_image_copy_capture_frame_v1_damage_buffer(frame, 0, 0, buffer_size.width(), buffer_size.height());
      ext_image_copy_capture_frame_v1_capture(frame);
    }

    void ready() {
      const QImage view(
          static_cast<const uchar*>(pixels), buffer_size.width(), buffer_size.height(), buffer_size.width() * 4,
          buffer_format == WL_SHM_FORMAT_ARGB8888 ? QImage::Format_ARGB32_Premultiplied : QImage::Format_RGB32);
      const auto bounds = QSize(kPreviewEdge, kPreviewEdge);
      auto image = (view.width() > kPreviewEdge || view.height() > kPreviewEdge)
                       ? view.scaled(bounds, Qt::KeepAspectRatio, Qt::SmoothTransformation)
                       : view.copy();
      // The event describes what the compositor applied, so undo that transform.
      const bool flipped = transform >= WL_OUTPUT_TRANSFORM_FLIPPED && transform <= WL_OUTPUT_TRANSFORM_FLIPPED_270;
      const auto rotation = static_cast<int>(transform & 3U);
      if (flipped) {
        image = image.flipped(Qt::Horizontal);
      }
      if (rotation != 0) {
        image = image.transformed(QTransform().rotate((flipped ? -90 : 90) * rotation));
      }
      finishFrame();
      if (!stopped && !toplevel.closed && has_shm) {
        connection.publish(id, std::move(image));
      }
    }

    void stop() {
      stopped = true;
      finishFrame();
      connection.clearFrame(id);
    }

    static const ext_image_copy_capture_frame_v1_listener kFrameListener;

    static const ext_image_copy_capture_session_v1_listener kSessionListener;
  };

  void publish(const QString& id, QImage image) {
    if (image.isNull()) {
      return;
    }
    {
      QMutexLocker lock(&owner_.frames_->mutex);
      owner_.frames_->images.insert(encode(id), {std::move(image), owner_.revision_ + 1});
    }
    owner_.notifyFrames();
  }

  void clearFrame(const QString& id) {
    bool removed = false;
    {
      QMutexLocker lock(&owner_.frames_->mutex);
      removed = owner_.frames_->images.remove(encode(id));
    }
    if (removed) {
      owner_.notifyFrames();
    }
  }

  static QString encode(const QString& id) { return QString::fromLatin1(id.toUtf8().toHex()); }

  void closeToplevel(Toplevel& toplevel) {
    toplevel.closed = true;
    for (auto& [id, stream] : streams_) {
      if (&stream->toplevel == &toplevel) {
        stream->stop();
      }
    }
  }

  void addToplevel(ext_foreign_toplevel_handle_v1* handle) {
    auto toplevel = std::unique_ptr<Toplevel>(new Toplevel{*this, handle});
    ext_foreign_toplevel_handle_v1_add_listener(handle, &kToplevelListener, toplevel.get());
    if (mapping_ != nullptr) {
      auto* mapping = hyprland_toplevel_mapping_manager_v1_get_window_for_toplevel(mapping_, handle);
      hyprland_toplevel_window_mapping_handle_v1_add_listener(mapping, &kMappingListener, toplevel.get());
      mappings_.emplace(mapping, toplevel.get());
    }
    toplevels_.emplace(handle, std::move(toplevel));
  }

  void finishMapping(hyprland_toplevel_window_mapping_handle_v1* mapping) {
    hyprland_toplevel_window_mapping_handle_v1_destroy(mapping);
    mappings_.erase(mapping);
  }

  Toplevel* findToplevel(const QString& identifier) const {
    if (identifier.isEmpty()) {
      return nullptr;
    }
    Toplevel* match = nullptr;
    for (const auto& [handle, entry] : toplevels_) {
      const auto& key = backend_ == Backend::Hyprland ? entry->address : entry->identifier;
      if (entry->announced && !entry->closed && key == identifier) {
        if (match != nullptr) {
          return nullptr;
        }
        match = entry.get();
      }
    }
    return match;
  }

  [[nodiscard]] bool supported() const {
    return list_ != nullptr && source_ != nullptr && capture_ != nullptr && shm_ != nullptr &&
           (backend_ != Backend::Hyprland || mapping_ != nullptr);
  }

  void tick() {
    if (display_ == nullptr) {
      return;
    }
    if (lost_globals_ || (initial_sync_ == nullptr && !supported())) {
      fail();
      return;
    }
    if (supported()) {
      reconcile();
    }
    flush();
  }

  void reconcile() {
    std::map<QString, Toplevel*> wanted;
    for (const auto& id : desired_) {
      if (auto* toplevel = findToplevel(resolve_(id)); toplevel != nullptr) {
        wanted.emplace(id, toplevel);
        if (wanted.size() >= kStreamLimit) {
          break;
        }
      }
    }
    for (auto it = streams_.begin(); it != streams_.end();) {
      const auto found = wanted.find(it->first);
      if (found == wanted.end() || found->second != &it->second->toplevel) {
        clearFrame(it->first);
        it = streams_.erase(it);
      } else {
        if (it->second->stopped && it->second->session != nullptr) {
          it->second->releaseSession();
        }
        ++it;
      }
    }
    for (auto it = mappings_.begin(); it != mappings_.end();) {
      if (it->second->closed) {
        hyprland_toplevel_window_mapping_handle_v1_destroy(it->first);
        it = mappings_.erase(it);
      } else {
        ++it;
      }
    }
    std::erase_if(toplevels_, [](const auto& pair) { return pair.second->closed; });
    for (const auto& [id, toplevel] : wanted) {
      if (!streams_.contains(id)) {
        auto stream = std::unique_ptr<Stream>(new Stream{*this, *toplevel, id});
        stream->source = ext_foreign_toplevel_image_capture_source_manager_v1_create_source(source_, toplevel->handle);
        stream->session = ext_image_copy_capture_manager_v1_create_session(capture_, stream->source, 0);
        ext_image_copy_capture_session_v1_add_listener(stream->session, &Stream::kSessionListener, stream.get());
        streams_.emplace(id, std::move(stream));
      }
    }
    const auto now = clock_.elapsed();
    for (auto& [id, stream] : streams_) {
      stream->request(now);
    }
  }

  void flush() {
    if (wl_display_flush(display_) >= 0) {
      writer_->setEnabled(false);
    } else if (errno == EAGAIN) {
      writer_->setEnabled(true);
    } else {
      fail();
    }
  }

  void fail() {
    disconnect();
    emit owner_.activeChanged();
  }

  void disconnect() {
    if (display_ == nullptr) {
      return;
    }
    timer_.stop();
    reader_->setEnabled(false);
    writer_->setEnabled(false);
    streams_.clear();
    for (const auto& [mapping, toplevel] : mappings_) {
      hyprland_toplevel_window_mapping_handle_v1_destroy(mapping);
    }
    mappings_.clear();
    toplevels_.clear();
    for (auto* proxy : globals_) {
      wl_proxy_destroy(proxy);
    }
    if (initial_sync_ != nullptr) {
      wl_callback_destroy(initial_sync_);
      initial_sync_ = nullptr;
    }
    wl_registry_destroy(registry_);
    wl_display_disconnect(display_);
    display_ = nullptr;
    bool removed = false;
    {
      QMutexLocker lock(&owner_.frames_->mutex);
      removed = !owner_.frames_->images.isEmpty();
      owner_.frames_->images.clear();
    }
    if (removed) {
      owner_.notifyFrames();
    }
  }

  template <typename T>
  void bind(T*& target, uint32_t name, const wl_interface& interface) {
    if (target == nullptr) {
      target = static_cast<T*>(wl_registry_bind(registry_, name, &interface, 1));
      globals_.insert(name, reinterpret_cast<wl_proxy*>(target));
    }
  }

  static const wl_callback_listener kSyncListener;
  static const wl_registry_listener kRegistryListener;

  static const ext_foreign_toplevel_list_v1_listener kListListener;

  static const ext_foreign_toplevel_handle_v1_listener kToplevelListener;

  static const hyprland_toplevel_window_mapping_handle_v1_listener kMappingListener;

  OverviewThumbnails& owner_;
  Backend backend_;
  ResolveIdentifier resolve_;
  QTimer timer_;
  QElapsedTimer clock_;
  std::unique_ptr<QSocketNotifier> reader_;
  std::unique_ptr<QSocketNotifier> writer_;
  wl_display* display_{};
  wl_registry* registry_{};
  wl_callback* initial_sync_{};
  wl_shm* shm_{};
  ext_foreign_toplevel_list_v1* list_{};
  ext_foreign_toplevel_image_capture_source_manager_v1* source_{};
  ext_image_copy_capture_manager_v1* capture_{};
  hyprland_toplevel_mapping_manager_v1* mapping_{};
  QHash<uint32_t, wl_proxy*> globals_;
  bool lost_globals_{false};
  QStringList desired_;
  std::map<ext_foreign_toplevel_handle_v1*, std::unique_ptr<Toplevel>> toplevels_;
  std::map<hyprland_toplevel_window_mapping_handle_v1*, Toplevel*> mappings_;
  std::map<QString, std::unique_ptr<Stream>> streams_;

  friend class OverviewThumbnails;
};

const ext_image_copy_capture_frame_v1_listener OverviewThumbnails::Connection::Stream::kFrameListener{
    .transform = [](void* data, auto*, uint32_t transform) { static_cast<Stream*>(data)->transform = transform; },
    .damage = [](void*, auto*, int32_t, int32_t, int32_t, int32_t) {},
    .presentation_time = [](void*, auto*, uint32_t, uint32_t, uint32_t) {},
    .ready = [](void* data, auto*) { static_cast<Stream*>(data)->ready(); },
    .failed =
        [](void* data, auto*, uint32_t reason) {
          auto& stream = *static_cast<Stream*>(data);
          stream.finishFrame();
          if (reason == EXT_IMAGE_COPY_CAPTURE_FRAME_V1_FAILURE_REASON_STOPPED) {
            stream.stop();
          } else {
            stream.connection.clearFrame(stream.id);
          }
        },
};

const ext_image_copy_capture_session_v1_listener OverviewThumbnails::Connection::Stream::kSessionListener{
    .buffer_size =
        [](void* data, auto*, uint32_t w, uint32_t h) {
          auto& stream = *static_cast<Stream*>(data);
          stream.pending_size = w <= kMaxBufferBytes / 4 && h <= kMaxBufferBytes / 4
                                    ? QSize(static_cast<int>(w), static_cast<int>(h))
                                    : QSize{};
        },
    .shm_format =
        [](void* data, auto*, uint32_t format) {
          auto& stream = *static_cast<Stream*>(data);
          if (format == WL_SHM_FORMAT_XRGB8888 || (format == WL_SHM_FORMAT_ARGB8888 && !stream.pending_shm)) {
            stream.pending_format = format;
            stream.pending_shm = true;
          }
        },
    .dmabuf_device = [](void*, auto*, wl_array*) {},
    .dmabuf_format = [](void*, auto*, uint32_t, wl_array*) {},
    .done =
        [](void* data, auto*) {
          auto& stream = *static_cast<Stream*>(data);
          stream.size = stream.pending_size;
          stream.format = stream.pending_format;
          stream.has_shm = stream.pending_shm && !stream.size.isEmpty();
          stream.pending_shm = false;
          if (!stream.has_shm) {
            stream.connection.clearFrame(stream.id);
          }
        },
    .stopped = [](void* data, auto*) { static_cast<Stream*>(data)->stop(); },
};

const wl_callback_listener OverviewThumbnails::Connection::kSyncListener{
    .done =
        [](void* data, wl_callback* callback, uint32_t) {
          auto& self = *static_cast<Connection*>(data);
          wl_callback_destroy(callback);
          self.initial_sync_ = nullptr;
          if (self.supported()) {
            emit self.owner_.activeChanged();
          }
        },
};

const wl_registry_listener OverviewThumbnails::Connection::kRegistryListener{
    .global =
        [](void* data, wl_registry*, uint32_t name, const char* interface, uint32_t) {
          auto& self = *static_cast<Connection*>(data);
          if (std::strcmp(interface, wl_shm_interface.name) == 0) {
            self.bind(self.shm_, name, wl_shm_interface);
          } else if (std::strcmp(interface, ext_foreign_toplevel_list_v1_interface.name) == 0 &&
                     self.list_ == nullptr) {
            self.bind(self.list_, name, ext_foreign_toplevel_list_v1_interface);
            ext_foreign_toplevel_list_v1_add_listener(self.list_, &kListListener, &self);
          } else if (std::strcmp(interface, ext_foreign_toplevel_image_capture_source_manager_v1_interface.name) == 0) {
            self.bind(self.source_, name, ext_foreign_toplevel_image_capture_source_manager_v1_interface);
          } else if (std::strcmp(interface, ext_image_copy_capture_manager_v1_interface.name) == 0) {
            self.bind(self.capture_, name, ext_image_copy_capture_manager_v1_interface);
          } else if (self.backend_ == Backend::Hyprland &&
                     std::strcmp(interface, hyprland_toplevel_mapping_manager_v1_interface.name) == 0) {
            self.bind(self.mapping_, name, hyprland_toplevel_mapping_manager_v1_interface);
          }
        },
    .global_remove =
        [](void* data, wl_registry*, uint32_t name) {
          auto& self = *static_cast<Connection*>(data);
          if (self.globals_.contains(name)) {
            self.lost_globals_ = true;
          }
        },
};

const ext_foreign_toplevel_list_v1_listener OverviewThumbnails::Connection::kListListener{
    .toplevel = [](void* data, auto*, auto* handle) { static_cast<Connection*>(data)->addToplevel(handle); },
    .finished = [](void* data, auto*) { static_cast<Connection*>(data)->lost_globals_ = true; },
};

const ext_foreign_toplevel_handle_v1_listener OverviewThumbnails::Connection::kToplevelListener{
    .closed =
        [](void* data, auto*) {
          auto& entry = *static_cast<Toplevel*>(data);
          entry.connection.closeToplevel(entry);
        },
    .done = [](void* data, auto*) { static_cast<Toplevel*>(data)->announced = true; },
    .title = [](void*, auto*, const char*) {},
    .app_id = [](void*, auto*, const char*) {},
    .identifier =
        [](void* data, auto*, const char* identifier) {
          static_cast<Toplevel*>(data)->identifier = QString::fromUtf8(identifier);
        },
};

const hyprland_toplevel_window_mapping_handle_v1_listener OverviewThumbnails::Connection::kMappingListener{
    .window_address =
        [](void* data, auto* mapping, uint32_t hi, uint32_t lo) {
          auto& entry = *static_cast<Toplevel*>(data);
          entry.address = QStringLiteral("0x") + QString::number((quint64(hi) << 32U) | lo, 16);
          entry.connection.finishMapping(mapping);
        },
    .failed = [](void* data, auto* mapping) { static_cast<Toplevel*>(data)->connection.finishMapping(mapping); },
};

OverviewThumbnails::OverviewThumbnails(QObject* parent) : QObject(parent), frames_(std::make_shared<Frames>()) {}

OverviewThumbnails::~OverviewThumbnails() = default;

void OverviewThumbnails::start(Backend backend, ResolveIdentifier resolve) {
  stop();
  if (backend != Backend::Unsupported) {
    connection_ = std::make_unique<Connection>(*this, backend, std::move(resolve));
    emit activeChanged();
  }
}

void OverviewThumbnails::stop() {
  if (connection_ != nullptr) {
    connection_.reset();
    emit activeChanged();
  }
}

void OverviewThumbnails::decorateEngine(QQmlEngine& engine) {
  engine.addImageProvider(QStringLiteral("overview-thumbnail"), new Frames::Provider(frames_));
}

bool OverviewThumbnails::active() const { return connection_ != nullptr && connection_->active(); }

void OverviewThumbnails::setWindows(const QStringList& ids) {
  if (active()) {
    connection_->setWindows(ids);
  }
}

QUrl OverviewThumbnails::frameUrl(const QString& id, quint32) const {
  const auto key = Connection::encode(id);
  QMutexLocker lock(&frames_->mutex);
  const auto it = frames_->images.constFind(key);
  if (it == frames_->images.cend()) {
    return {};
  }
  return QUrl(QStringLiteral("image://overview-thumbnail/%1/%2").arg(key).arg(it->revision));
}

void OverviewThumbnails::notifyFrames() {
  ++revision_;
  emit framesChanged();
}
