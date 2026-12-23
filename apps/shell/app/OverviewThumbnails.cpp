#include "OverviewThumbnails.h"

#include "OverviewBufferFormat.h"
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

#include <algorithm>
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

    QImage requestImage(const QString& key, QSize* size, [[maybe_unused]] const QSize& requested_size) override {
      const auto window_id = key.section(u'/', 0, 0);
      const auto revision = key.section(u'/', 1, 1).toUInt();
      QMutexLocker lock(&frames_->mutex);
      const auto frame = frames_->images.constFind(window_id);
      if (frame == frames_->images.cend() || frame->revision != revision) {
        return {};
      }
      if (size != nullptr) {
        *size = frame->image.size();
      }
      return frame->image;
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
      : owner_(owner), backend_(backend), resolve_(std::move(resolve)), display_(wl_display_connect(nullptr)) {
    if (display_ == nullptr) {
      return;
    }
    const int descriptor = wl_display_get_fd(display_);
    reader_ = std::make_unique<QSocketNotifier>(descriptor, QSocketNotifier::Read);
    writer_ = std::make_unique<QSocketNotifier>(descriptor, QSocketNotifier::Write);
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

  Connection(const Connection&) = delete;
  Connection& operator=(const Connection&) = delete;
  Connection(Connection&&) = delete;
  Connection& operator=(Connection&&) = delete;
  ~Connection() { disconnect(); }
  [[nodiscard]] bool active() const { return display_ != nullptr && supported(); }
  void setPreviewSizes(const QVariantMap& edges, const QString& inspected) {
    edges_ = edges;
    inspected_ = inspected;
  }
  void setWindows(const QStringList& ids) {
    desired_ = ids;
    tick();
  }

 private:
  struct Toplevel {
    Toplevel(Connection& owner, ext_foreign_toplevel_handle_v1* toplevel_handle)
        : connection(owner), handle(toplevel_handle) {}

    Toplevel(const Toplevel&) = delete;
    Toplevel& operator=(const Toplevel&) = delete;
    Toplevel(Toplevel&&) = delete;
    Toplevel& operator=(Toplevel&&) = delete;

    std::reference_wrapper<Connection> connection;
    ext_foreign_toplevel_handle_v1* handle;
    QString identifier{};
    QString address{};
    bool announced{false};
    bool closed{false};

    ~Toplevel() { ext_foreign_toplevel_handle_v1_destroy(handle); }
  };

  struct Stream {
    Stream(Connection& owner, Toplevel& captured_toplevel, QString identifier)
        : connection(owner), toplevel(captured_toplevel), window_id(std::move(identifier)) {}

    Stream(const Stream&) = delete;
    Stream& operator=(const Stream&) = delete;
    Stream(Stream&&) = delete;
    Stream& operator=(Stream&&) = delete;

    std::reference_wrapper<Connection> connection;
    std::reference_wrapper<Toplevel> toplevel;
    QString window_id;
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
      const auto stride = overview::rowStride(size.width(), format);
      const auto length = static_cast<qint64>(stride) * size.height();
      if (length <= 0 || length > kMaxBufferBytes) {
        return false;
      }
      const int descriptor = memfd_create("holonight-overview", MFD_CLOEXEC);
      if (descriptor < 0) {
        return false;
      }
      if (ftruncate(descriptor, length) == 0) {
        pixels = mmap(nullptr, static_cast<size_t>(length), PROT_READ | PROT_WRITE, MAP_SHARED, descriptor, 0);
      }
      if (pixels != MAP_FAILED) {
        bytes = static_cast<size_t>(length);
        auto* pool = wl_shm_create_pool(connection.get().shm_, descriptor, static_cast<int>(bytes));
        buffer = wl_shm_pool_create_buffer(pool, 0, size.width(), size.height(), stride, format);
        wl_shm_pool_destroy(pool);
        buffer_size = size;
        buffer_format = format;
      }
      close(descriptor);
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
        connection.get().clearFrame(window_id);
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
      const QImage view(static_cast<const uchar*>(pixels), buffer_size.width(), buffer_size.height(),
                        overview::rowStride(buffer_size.width(), buffer_format), overview::imageFormat(buffer_format));
      const auto& owner = connection.get();
      const int edge = owner.inspected_ == window_id
                           ? 1280
                           : std::clamp(owner.edges_.value(window_id, kPreviewEdge).toInt(), 1, 640);
      const auto bounds = QSize(edge, edge);
      auto image = (view.width() > edge || view.height() > edge)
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
      if (!stopped && !toplevel.get().closed && has_shm) {
        connection.get().publish(window_id, std::move(image));
      }
    }

    void stop() {
      stopped = true;
      finishFrame();
      connection.get().clearFrame(window_id);
    }

    static const ext_image_copy_capture_frame_v1_listener kFrameListener;

    static const ext_image_copy_capture_session_v1_listener kSessionListener;
  };

  void publish(const QString& window_id, QImage image) {
    if (image.isNull()) {
      return;
    }
    {
      QMutexLocker lock(&owner_.frames_->mutex);
      owner_.frames_->images.insert(encode(window_id),
                                    Frames::Frame{.image = std::move(image), .revision = owner_.revision_ + 1});
    }
    owner_.notifyFrames();
  }

  void clearFrame(const QString& window_id) {
    bool removed = false;
    {
      QMutexLocker lock(&owner_.frames_->mutex);
      removed = owner_.frames_->images.remove(encode(window_id));
    }
    if (removed) {
      owner_.notifyFrames();
    }
  }

  static QString encode(const QString& window_id) { return QString::fromLatin1(window_id.toUtf8().toHex()); }

  void closeToplevel(Toplevel& toplevel) {
    toplevel.closed = true;
    for (auto& [window_id, stream] : streams_) {
      if (&stream->toplevel.get() == &toplevel) {
        stream->stop();
      }
    }
  }

  void addToplevel(ext_foreign_toplevel_handle_v1* handle) {
    auto toplevel = std::make_unique<Toplevel>(*this, handle);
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

  [[nodiscard]] Toplevel* findToplevel(const QString& identifier) const {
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
    for (const auto& window_id : desired_) {
      if (auto* toplevel = findToplevel(resolve_(window_id)); toplevel != nullptr) {
        wanted.emplace(window_id, toplevel);
        if (wanted.size() >= kStreamLimit) {
          break;
        }
      }
    }
    for (auto stream_entry = streams_.begin(); stream_entry != streams_.end();) {
      const auto wanted_entry = wanted.find(stream_entry->first);
      if (wanted_entry == wanted.end() || wanted_entry->second != &stream_entry->second->toplevel.get()) {
        clearFrame(stream_entry->first);
        stream_entry = streams_.erase(stream_entry);
      } else {
        if (stream_entry->second->stopped && stream_entry->second->session != nullptr) {
          stream_entry->second->releaseSession();
        }
        ++stream_entry;
      }
    }
    for (auto mapping_entry = mappings_.begin(); mapping_entry != mappings_.end();) {
      if (mapping_entry->second->closed) {
        hyprland_toplevel_window_mapping_handle_v1_destroy(mapping_entry->first);
        mapping_entry = mappings_.erase(mapping_entry);
      } else {
        ++mapping_entry;
      }
    }
    std::erase_if(toplevels_, [](const auto& pair) { return pair.second->closed; });
    for (const auto& [window_id, toplevel] : wanted) {
      if (!streams_.contains(window_id)) {
        auto stream = std::make_unique<Stream>(*this, *toplevel, window_id);
        stream->source = ext_foreign_toplevel_image_capture_source_manager_v1_create_source(source_, toplevel->handle);
        stream->session = ext_image_copy_capture_manager_v1_create_session(capture_, stream->source, 0);
        ext_image_copy_capture_session_v1_add_listener(stream->session, &Stream::kSessionListener, stream.get());
        streams_.emplace(window_id, std::move(stream));
      }
    }
    const auto now = clock_.elapsed();
    for (auto& [window_id, stream] : streams_) {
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
      void* bound = wl_registry_bind(registry_, name, &interface, 1);
      target = static_cast<T*>(bound);
      globals_.insert(name, static_cast<wl_proxy*>(bound));
    }
  }

  static const wl_callback_listener kSyncListener;
  static const wl_registry_listener kRegistryListener;

  static const ext_foreign_toplevel_handle_v1_listener kToplevelListener;

  static const hyprland_toplevel_window_mapping_handle_v1_listener kMappingListener;

  OverviewThumbnails& owner_;
  Backend backend_;
  ResolveIdentifier resolve_;
  QTimer timer_;
  QElapsedTimer clock_;
  std::unique_ptr<QSocketNotifier> reader_;
  std::unique_ptr<QSocketNotifier> writer_;
  wl_display* display_;
  wl_registry* registry_{};
  wl_callback* initial_sync_{};
  wl_shm* shm_{};
  ext_foreign_toplevel_list_v1* list_{};
  ext_foreign_toplevel_image_capture_source_manager_v1* source_{};
  ext_image_copy_capture_manager_v1* capture_{};
  hyprland_toplevel_mapping_manager_v1* mapping_{};
  QHash<uint32_t, wl_proxy*> globals_;
  bool lost_globals_{false};
  QVariantMap edges_;
  QString inspected_;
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
            stream.connection.get().clearFrame(stream.window_id);
          }
        },
};

const ext_image_copy_capture_session_v1_listener OverviewThumbnails::Connection::Stream::kSessionListener{
    .buffer_size =
        [](void* data, auto*, uint32_t width, uint32_t height) {
          auto& stream = *static_cast<Stream*>(data);
          stream.pending_size = width <= kMaxBufferBytes / 4 && height <= kMaxBufferBytes / 4
                                    ? QSize(static_cast<int>(width), static_cast<int>(height))
                                    : QSize{};
        },
    .shm_format =
        [](void* data, auto*, uint32_t format) {
          auto& stream = *static_cast<Stream*>(data);
          if (format == WL_SHM_FORMAT_XRGB8888 ||
              (!stream.pending_shm && overview::imageFormat(format) != QImage::Format_Invalid)) {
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
            stream.connection.get().clearFrame(stream.window_id);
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
            static constexpr ext_foreign_toplevel_list_v1_listener kListListener{
                .toplevel = [](void* data, auto*,
                               auto* handle) { static_cast<Connection*>(data)->addToplevel(handle); },
                .finished = [](void* data, auto*) { static_cast<Connection*>(data)->lost_globals_ = true; },
            };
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

const ext_foreign_toplevel_handle_v1_listener OverviewThumbnails::Connection::kToplevelListener{
    .closed =
        [](void* data, auto*) {
          auto& entry = *static_cast<Toplevel*>(data);
          entry.connection.get().closeToplevel(entry);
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
        [](void* data, auto* mapping, uint32_t high, uint32_t low) {
          auto& entry = *static_cast<Toplevel*>(data);
          entry.address = QStringLiteral("0x") + QString::number((static_cast<quint64>(high) << 32U) | low, 16);
          entry.connection.get().finishMapping(mapping);
        },
    .failed = [](void* data, auto* mapping) { static_cast<Toplevel*>(data)->connection.get().finishMapping(mapping); },
};

OverviewThumbnails::OverviewThumbnails(QObject* parent) : QObject(parent), frames_(std::make_shared<Frames>()) {}

OverviewThumbnails::~OverviewThumbnails() = default;

void OverviewThumbnails::reconcile(Backend backend, ResolveIdentifier resolve) {
  if (connection_ && connection_->backend_ == backend) {
    // A restored window can keep its identifier after its old session stopped.
    std::erase_if(connection_->streams_, [](const auto& entry) { return entry.second->stopped; });
    connection_->resolve_ = std::move(resolve);
    connection_->tick();
    return;
  }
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

void OverviewThumbnails::setPreviewSizes(const QVariantMap& edges, const QString& inspected) {
  if (connection_) {
    connection_->setPreviewSizes(edges, inspected);
  }
}

void OverviewThumbnails::setWindows(const QStringList& ids) {
  if (active()) {
    connection_->setWindows(ids);
  }
}

QUrl OverviewThumbnails::frameUrl(const QString& window_id, [[maybe_unused]] quint32 revision) const {
  // The revision argument makes QML bindings reevaluate when the frames change.
  const auto key = Connection::encode(window_id);
  QMutexLocker lock(&frames_->mutex);
  const auto frame = frames_->images.constFind(key);
  if (frame == frames_->images.cend()) {
    return {};
  }
  return {QStringLiteral("image://overview-thumbnail/%1/%2").arg(key).arg(frame->revision)};
}

void OverviewThumbnails::notifyFrames() {
  ++revision_;
  emit framesChanged();
}
