#include "ClipboardTransport.h"

#include "ext-data-control-v1-client.h"
#include "wlr-data-control-unstable-v1-client.h"

#include <QDateTime>
#include <QGuiApplication>
#include <QHash>
#include <QSocketNotifier>
#include <QTimer>
#include <QUuid>

#include <algorithm>
#include <array>
#include <cerrno>
#include <csignal>
#include <fcntl.h>
#include <functional>
#include <pthread.h>
#include <unistd.h>

namespace {
constexpr int kTransferTimeoutMs = 5000;
constexpr int kReadConcurrency = 4;
constexpr int kWriteConcurrency = 4;
constexpr qsizetype kChunkSize = 64 * 1024;

// A paste target can close its pipe early. Contain SIGPIPE on this thread
// without changing the signal disposition inherited by launched applications.
ssize_t writePipe(int descriptor, const char* data, size_t size) {
  sigset_t mask;
  sigemptyset(&mask);
  sigaddset(&mask, SIGPIPE);
  sigset_t previous;
  pthread_sigmask(SIG_BLOCK, &mask, &previous);
  sigset_t pending;
  sigpending(&pending);
  const ssize_t count = write(descriptor, data, size);
  const int error = errno;
  if (count < 0 && error == EPIPE && sigismember(&pending, SIGPIPE) == 0) {
    const timespec immediate{};
    sigtimedwait(&mask, nullptr, &immediate);
  }
  pthread_sigmask(SIG_SETMASK, &previous, nullptr);
  errno = error;
  return count;
}

class Transfer : public QObject {
 public:
  Transfer(int descriptor, QSocketNotifier::Type direction, QByteArray bytes, std::function<void(QByteArray)> done,
           QObject* parent)
      : QObject(parent),
        fd_(descriptor),
        bytes_(std::move(bytes)),
        notifier_(descriptor, direction, this),
        done_(std::move(done)) {
    connect(&notifier_, &QSocketNotifier::activated, this, [this, direction] {
      if (direction == QSocketNotifier::Read) {
        readChunk();
      } else {
        writeChunk();
      }
    });
    QTimer::singleShot(kTransferTimeoutMs, this, [this] { finish(false); });
  }

  ~Transfer() override {
    if (fd_ >= 0) {
      close(fd_);
    }
  }

 private:
  Q_DISABLE_COPY_MOVE(Transfer)

  void finish(bool success) {
    if (fd_ < 0) {
      return;
    }
    notifier_.setEnabled(false);
    close(fd_);
    fd_ = -1;
    if (done_) {
      done_(success ? std::move(bytes_) : QByteArray{});
    }
    deleteLater();
  }

  void readChunk() {
    std::array<char, kChunkSize> chunk{};
    const ssize_t count = read(fd_, chunk.data(), chunk.size());
    if (count > 0 && bytes_.size() + count <= ClipboardTransport::kEntryLimit) {
      bytes_.append(chunk.data(), count);
    } else if (count >= 0 || (errno != EAGAIN && errno != EINTR)) {
      finish(count == 0);
    }
  }

  void writeChunk() {
    const auto remaining = std::min(kChunkSize, bytes_.size() - offset_);
    const ssize_t count = writePipe(fd_, QByteArrayView(bytes_).sliced(offset_).data(), static_cast<size_t>(remaining));
    if (count > 0) {
      offset_ += count;
      if (offset_ == bytes_.size()) {
        finish(false);
      }
    } else if (count == 0 || (errno != EAGAIN && errno != EINTR)) {
      finish(false);
    }
  }

  int fd_;
  QByteArray bytes_;
  qsizetype offset_ = 0;
  QSocketNotifier notifier_;
  std::function<void(QByteArray)> done_;
};

// Both generated protocols have the same operations at version 1. Keep the
// generated function names and listener types here so marshaling stays typed.
#define CLIPBOARD_PROTOCOL(Type, prefix)                                   \
  struct Type {                                                            \
    using Manager = prefix##_manager_v1;                                   \
    using Device = prefix##_device_v1;                                     \
    using Offer = prefix##_offer_v1;                                       \
    using Source = prefix##_source_v1;                                     \
    using DeviceListener = prefix##_device_v1_listener;                    \
    using OfferListener = prefix##_offer_v1_listener;                      \
    using SourceListener = prefix##_source_v1_listener;                    \
    static constexpr auto interface = &prefix##_manager_v1_interface;      \
    static constexpr auto device = prefix##_manager_v1_get_data_device;    \
    static constexpr auto source = prefix##_manager_v1_create_data_source; \
    static constexpr auto destroyManager = prefix##_manager_v1_destroy;    \
    static constexpr auto destroyDevice = prefix##_device_v1_destroy;      \
    static constexpr auto destroyOffer = prefix##_offer_v1_destroy;        \
    static constexpr auto destroySource = prefix##_source_v1_destroy;      \
    static constexpr auto listenDevice = prefix##_device_v1_add_listener;  \
    static constexpr auto listenOffer = prefix##_offer_v1_add_listener;    \
    static constexpr auto listenSource = prefix##_source_v1_add_listener;  \
    static constexpr auto setSelection = prefix##_device_v1_set_selection; \
    static constexpr auto receive = prefix##_offer_v1_receive;             \
    static constexpr auto advertise = prefix##_source_v1_offer;            \
  }

CLIPBOARD_PROTOCOL(ExtControl, ext_data_control);
CLIPBOARD_PROTOCOL(WlrControl, zwlr_data_control);
#undef CLIPBOARD_PROTOCOL
}  // namespace

class ClipboardTransport::Connection : public QObject {
 public:
  explicit Connection(ClipboardTransport& owner) : owner_(owner) {}

  ~Connection() override {
    shutting_down_ = true;
    disconnectDisplay();
  }

  void start() {
    display_ = wl_display_connect(nullptr);
    if (display_ == nullptr) {
      return;
    }
    const int descriptor = wl_display_get_fd(display_);
    read_ = new QSocketNotifier(descriptor, QSocketNotifier::Read, this);
    write_ = new QSocketNotifier(descriptor, QSocketNotifier::Write, this);
    connect(read_, &QSocketNotifier::activated, this, [this] {
      if (wl_display_dispatch(display_) < 0) {
        disconnectDisplay();
      } else {
        flush();
      }
    });
    connect(write_, &QSocketNotifier::activated, this, [this] { flush(); });

    registry_ = wl_display_get_registry(display_);
    static constexpr wl_registry_listener listener{.global = global, .global_remove = globalRemoved};
    wl_registry_add_listener(registry_, &listener, this);
    sync_ = wl_display_sync(display_);
    static constexpr wl_callback_listener sync_listener{registryReady};
    wl_callback_add_listener(sync_, &sync_listener, this);
    flush();
  }

  [[nodiscard]] bool available() const { return device_ && device_->available(); }

  bool publish(const ClipboardFormats& formats) {
    if (!available()) {
      return false;
    }
    device_->publish(formats);
    return flush();
  }

 private:
  Q_DISABLE_COPY_MOVE(Connection)

  struct Device {
    Device() = default;
    Q_DISABLE_COPY_MOVE(Device)

    virtual ~Device() = default;
    [[nodiscard]] virtual bool available() const = 0;
    virtual void publish(const ClipboardFormats& formats) = 0;
  };

  template <typename Protocol>
  class DataDevice : public Device {
   public:
    using Manager = Protocol::Manager;
    using DeviceProxy = Protocol::Device;
    using Offer = Protocol::Offer;
    using Source = Protocol::Source;

    DataDevice(Connection& connection, uint32_t name)
        : connection_(connection),
          manager_(static_cast<Manager*>(wl_registry_bind(connection.registry_, name, Protocol::interface, 1))),
          device_(Protocol::device(manager_, connection.seat_)) {
      static constexpr typename Protocol::DeviceListener listener{dataOffer, selection, finished, primarySelection};
      Protocol::listenDevice(device_, &listener, this);
    }

    ~DataDevice() override {
      for (Offer* offer : offers_.keys()) {
        Protocol::destroyOffer(offer);
      }
      if (source_) {
        Protocol::destroySource(source_);
      }
      if (device_) {
        Protocol::destroyDevice(device_);
      }
      Protocol::destroyManager(manager_);
    }

    [[nodiscard]] bool available() const override { return device_ != nullptr; }

    void publish(const ClipboardFormats& formats) override {
      if (source_) {
        Protocol::destroySource(source_);
      }
      source_ = Protocol::source(manager_);
      formats_ = formats;
      static constexpr typename Protocol::SourceListener listener{send, cancelled};
      Protocol::listenSource(source_, &listener, this);
      for (const auto& [mime, bytes] : formats_) {
        Protocol::advertise(source_, mime.constData());
      }
      Protocol::advertise(source_, connection_.marker_.constData());
      Protocol::setSelection(device_, source_);
    }

   private:
    Q_DISABLE_COPY_MOVE(DataDevice)

    static void dataOffer(void* data, DeviceProxy* /*unused*/, Offer* offer) {
      auto& self = *static_cast<DataDevice*>(data);
      self.offers_.insert(offer, {});
      static constexpr typename Protocol::OfferListener listener{mimeOffered};
      Protocol::listenOffer(offer, &listener, data);
    }

    static void mimeOffered(void* data, Offer* offer, const char* mime) {
      static_cast<DataDevice*>(data)->offers_[offer].append(QByteArray(mime));
    }

    static void selection(void* data, DeviceProxy* /*unused*/, Offer* offer) {
      if (offer == nullptr) {
        return;
      }
      auto& self = *static_cast<DataDevice*>(data);
      const auto offered = self.offers_.take(offer);
      const QByteArray mime = ClipboardTransport::preferredMime(offered);
      if (!mime.isEmpty() && !offered.contains(self.connection_.marker_)) {
        self.connection_.readOffer(
            mime, [offer, &mime](int descriptor) { Protocol::receive(offer, mime.constData(), descriptor); });
      }
      Protocol::destroyOffer(offer);
    }

    static void primarySelection(void* data, DeviceProxy* /*unused*/, Offer* offer) {
      if (offer != nullptr) {
        static_cast<DataDevice*>(data)->offers_.remove(offer);
        Protocol::destroyOffer(offer);
      }
    }

    static void finished(void* data, DeviceProxy* device) {
      auto& self = *static_cast<DataDevice*>(data);
      Protocol::destroyDevice(device);
      self.device_ = nullptr;
      Q_EMIT self.connection_.owner_.availableChanged();
    }

    static void send(void* data, Source* /*unused*/, const char* mime, int descriptor) {
      auto& self = *static_cast<DataDevice*>(data);
      for (const auto& [type, bytes] : self.formats_) {
        if (type == mime) {
          self.connection_.writeOffer(descriptor, bytes);
          return;
        }
      }
      if (mime == self.connection_.marker_) {
        self.connection_.writeOffer(descriptor, QByteArrayLiteral("1"));
      } else {
        close(descriptor);
      }
    }

    static void cancelled(void* data, Source* source) {
      auto& self = *static_cast<DataDevice*>(data);
      Protocol::destroySource(source);
      self.source_ = nullptr;
      self.formats_.clear();
    }

    // The connection owns the data device and outlives it.
    // NOLINTNEXTLINE(cppcoreguidelines-avoid-const-or-ref-data-members)
    Connection& connection_;
    Manager* manager_ = nullptr;
    DeviceProxy* device_ = nullptr;
    Source* source_ = nullptr;
    QHash<Offer*, QList<QByteArray>> offers_;
    ClipboardFormats formats_;
  };

  void readOffer(const QByteArray& mime, const std::function<void(int)>& receive) {
    if (reads_ >= kReadConcurrency) {
      return;
    }
    std::array<int, 2> pipe_fds{};
    if (pipe2(pipe_fds.data(), O_CLOEXEC) < 0) {
      return;
    }
    // POSIX declares fcntl as variadic even for these fixed-argument operations.
    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-vararg)
    if (fcntl(pipe_fds[0], F_SETFL, O_NONBLOCK) < 0) {
      close(pipe_fds[0]);
      close(pipe_fds[1]);
      return;
    }
    const quint64 sequence = owner_.nextSequence();
    const qint64 accepted_at_ms = QDateTime::currentMSecsSinceEpoch();
    receive(pipe_fds[1]);
    close(pipe_fds[1]);
    ++reads_;
    const auto on_read = [this, mime, sequence, accepted_at_ms](const QByteArray& bytes) {
      --reads_;
      if (!bytes.isEmpty()) {
        Q_EMIT owner_.received(mime, bytes, sequence, accepted_at_ms);
      }
    };
    new Transfer(pipe_fds[0], QSocketNotifier::Read, {}, on_read, this);
  }

  void writeOffer(int descriptor, const QByteArray& bytes) {
    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-vararg)
    const int flags = fcntl(descriptor, F_GETFL);
    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-vararg)
    if (writes_ >= kWriteConcurrency || flags < 0 || fcntl(descriptor, F_SETFL, flags | O_NONBLOCK) < 0) {
      close(descriptor);
      return;
    }
    ++writes_;
    new Transfer(descriptor, QSocketNotifier::Write, bytes, [this](const QByteArray&) { --writes_; }, this);
  }

  bool flush() {
    if (wl_display_flush(display_) >= 0) {
      write_->setEnabled(false);
      return true;
    }
    if (errno == EAGAIN) {
      write_->setEnabled(true);
      return true;
    }
    disconnectDisplay();
    return false;
  }

  void disconnectDisplay() {
    if (display_ == nullptr) {
      return;
    }
    const bool was_available = available();
    read_->setEnabled(false);
    write_->setEnabled(false);
    read_->deleteLater();
    write_->deleteLater();
    device_.reset();
    if (sync_ != nullptr) {
      wl_callback_destroy(sync_);
    }
    if (seat_ != nullptr) {
      wl_seat_destroy(seat_);
    }
    wl_registry_destroy(registry_);
    wl_display_disconnect(display_);
    display_ = nullptr;
    if (was_available && !shutting_down_) {
      Q_EMIT owner_.availableChanged();
    }
  }

  void bindDevice() {
    if (device_ || seats_.isEmpty() || sync_ != nullptr) {
      return;
    }
    if (ext_name_ == 0 && wlr_name_ == 0) {
      return;
    }
    seat_name_ = seats_.front();
    seat_ = static_cast<wl_seat*>(wl_registry_bind(registry_, seat_name_, &wl_seat_interface, 1));
    if (ext_name_ != 0) {
      device_name_ = ext_name_;
      device_ = std::make_unique<DataDevice<ExtControl>>(*this, ext_name_);
    } else {
      device_name_ = wlr_name_;
      device_ = std::make_unique<DataDevice<WlrControl>>(*this, wlr_name_);
    }
    Q_EMIT owner_.availableChanged();
  }

  static void global(void* data, wl_registry* /*unused*/, uint32_t name, const char* interface, uint32_t /*unused*/) {
    auto& self = *static_cast<Connection*>(data);
    const QByteArrayView type(interface);
    if (type == wl_seat_interface.name) {
      self.seats_.append(name);
    } else if (type == ExtControl::interface->name) {
      self.ext_name_ = name;
    } else if (type == WlrControl::interface->name) {
      self.wlr_name_ = name;
    }
    self.bindDevice();
  }

  static void globalRemoved(void* data, wl_registry* /*unused*/, uint32_t name) {
    auto& self = *static_cast<Connection*>(data);
    self.seats_.removeAll(name);
    if (self.ext_name_ == name) {
      self.ext_name_ = 0;
    }
    if (self.wlr_name_ == name) {
      self.wlr_name_ = 0;
    }
    if (name == self.seat_name_ || name == self.device_name_) {
      self.device_.reset();
      wl_seat_destroy(self.seat_);
      self.seat_ = nullptr;
      self.seat_name_ = 0;
      self.device_name_ = 0;
      Q_EMIT self.owner_.availableChanged();
      self.bindDevice();
    }
  }

  static void registryReady(void* data, wl_callback* callback, uint32_t /*unused*/) {
    auto& self = *static_cast<Connection*>(data);
    wl_callback_destroy(callback);
    self.sync_ = nullptr;
    self.bindDevice();
  }

  ClipboardTransport& owner_;
  wl_display* display_ = nullptr;
  wl_registry* registry_ = nullptr;
  wl_callback* sync_ = nullptr;
  wl_seat* seat_ = nullptr;
  QSocketNotifier* read_ = nullptr;
  QSocketNotifier* write_ = nullptr;
  QList<uint32_t> seats_;
  uint32_t seat_name_ = 0;
  uint32_t device_name_ = 0;
  uint32_t ext_name_ = 0;
  uint32_t wlr_name_ = 0;
  bool shutting_down_ = false;
  int reads_ = 0;
  int writes_ = 0;
  std::unique_ptr<Device> device_;
  const QByteArray marker_ = "application/x-holonight-clipboard-" + QUuid::createUuid().toByteArray(QUuid::Id128);
};

ClipboardTransport::ClipboardTransport(QObject* parent) : QObject(parent) {}
ClipboardTransport::~ClipboardTransport() = default;

void ClipboardTransport::start() {
  if (!connection_ && QGuiApplication::platformName().startsWith(QStringLiteral("wayland"))) {
    connection_ = std::make_unique<Connection>(*this);
    connection_->start();
  }
}

bool ClipboardTransport::available() const { return connection_ && connection_->available(); }

bool ClipboardTransport::publish(const ClipboardFormats& formats) {
  return connection_ && connection_->publish(formats);
}

QByteArray ClipboardTransport::preferredMime(const QList<QByteArray>& offered) {
  if (offered.contains("x-kde-passwordManagerHint")) {
    return {};
  }
  for (const auto* mime : {"x-special/gnome-copied-files", "text/uri-list", "image/png", "image/jpeg", "image/webp",
                           "text/plain;charset=utf-8", "text/plain; charset=utf-8", "UTF8_STRING", "text/plain"}) {
    const auto found = std::ranges::find_if(
        offered, [mime](const auto& type) { return type.compare(mime, Qt::CaseInsensitive) == 0; });
    if (found != offered.end()) {
      return *found;
    }
  }
  return {};
}
