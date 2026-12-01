#include "LabwcLayoutProvider.h"

#include <QByteArrayView>
#include <QSocketNotifier>

#include <algorithm>
#include <cerrno>
#include <cstring>
#include <functional>
#include <sys/mman.h>
#include <unistd.h>
#include <vector>
#include <wayland-client.h>
#include <xkbcommon/xkbcommon.h>

namespace {
class LayoutState {
 public:
  void replaceKeymap(QByteArrayView text);
  [[nodiscard]] QString layoutName() const;
  void setGroup(xkb_layout_index_t group) { group_ = group; }

 private:
  using Keymap = std::unique_ptr<xkb_keymap, decltype(&xkb_keymap_unref)>;
  Keymap keymap_{nullptr, xkb_keymap_unref};
  xkb_layout_index_t group_{XKB_LAYOUT_INVALID};
};

void LayoutState::replaceKeymap(QByteArrayView text) {
  group_ = XKB_LAYOUT_INVALID;
  keymap_.reset();
  if (text.empty()) {
    return;
  }
  const std::unique_ptr<xkb_context, decltype(&xkb_context_unref)> context{xkb_context_new(XKB_CONTEXT_NO_FLAGS),
                                                                           xkb_context_unref};
  if (context) {
    keymap_.reset(xkb_keymap_new_from_buffer(context.get(), text.data(), static_cast<size_t>(text.size()),
                                             XKB_KEYMAP_FORMAT_TEXT_V1, XKB_KEYMAP_COMPILE_NO_FLAGS));
  }
  if (keymap_ && xkb_keymap_num_layouts(keymap_.get()) == 1) {
    group_ = 0;
  }
}

QString LayoutState::layoutName() const {
  if (!keymap_ || group_ >= xkb_keymap_num_layouts(keymap_.get())) {
    return {};
  }
  return QString::fromUtf8(xkb_keymap_layout_get_name(keymap_.get(), group_));
}
}  // namespace

class LabwcLayoutProvider::Connection {
 public:
  explicit Connection(LabwcLayoutProvider& provider) : provider_(provider), display_(wl_display_connect(nullptr)) {
    if (display_ == nullptr) {
      return;
    }
    registry_ = wl_display_get_registry(display_);
    wl_registry_add_listener(registry_, &registry_listener_, this);

    read_ = std::make_unique<QSocketNotifier>(wl_display_get_fd(display_), QSocketNotifier::Read);
    write_ = std::make_unique<QSocketNotifier>(wl_display_get_fd(display_), QSocketNotifier::Write);
    QObject::connect(read_.get(), &QSocketNotifier::activated, &provider_, [this] {
      if (wl_display_dispatch(display_) < 0) {
        disconnect();
        return;
      }
      flush();
    });
    QObject::connect(write_.get(), &QSocketNotifier::activated, &provider_, [this] { flush(); });
    flush();
  }

  Connection(const Connection&) = delete;
  Connection& operator=(const Connection&) = delete;
  Connection(Connection&&) = delete;
  Connection& operator=(Connection&&) = delete;
  ~Connection() { close(); }

 private:
  struct Seat {
    Seat(Connection& owner, uint32_t global_name, wl_seat* seat_proxy)
        : connection(owner), id(global_name), proxy(seat_proxy) {}

    Seat(const Seat&) = delete;
    Seat& operator=(const Seat&) = delete;
    Seat(Seat&&) = delete;
    Seat& operator=(Seat&&) = delete;

    std::reference_wrapper<Connection> connection;
    uint32_t id;
    wl_seat* proxy;
    QString name;
    bool keyboard_capable{false};

    ~Seat() {
      if (wl_seat_get_version(proxy) >= WL_SEAT_RELEASE_SINCE_VERSION) {
        wl_seat_release(proxy);
      } else {
        wl_seat_destroy(proxy);
      }
    }
  };

  void close() {
    read_.reset();
    write_.reset();
    releaseKeyboard();
    seats_.clear();
    if (display_ != nullptr) {
      wl_registry_destroy(registry_);
      wl_display_disconnect(display_);
      display_ = nullptr;
    }
  }

  void disconnect() {
    close();
    provider_.setLayoutName({});
  }

  void flush() {
    if (wl_display_flush(display_) >= 0) {
      write_->setEnabled(false);
    } else if (errno == EAGAIN) {
      write_->setEnabled(true);
    } else {
      disconnect();
    }
  }

  void releaseKeyboard() {
    if (keyboard_ == nullptr) {
      return;
    }
    if (wl_keyboard_get_version(keyboard_) >= WL_KEYBOARD_RELEASE_SINCE_VERSION) {
      wl_keyboard_release(keyboard_);
    } else {
      wl_keyboard_destroy(keyboard_);
    }
    keyboard_ = nullptr;
    selected_ = nullptr;
    layout_.replaceKeymap({});
  }

  void selectKeyboard() {
    Seat* selected = nullptr;
    for (const auto& seat : seats_) {
      if (seat->keyboard_capable && (selected == nullptr || (seat->name == "seat0" && selected->name != "seat0"))) {
        selected = seat.get();
      }
    }
    if (selected == selected_) {
      return;
    }

    releaseKeyboard();
    provider_.setLayoutName({});
    if (selected != nullptr) {
      selected_ = selected;
      keyboard_ = wl_seat_get_keyboard(selected->proxy);
      wl_keyboard_add_listener(keyboard_, &keyboard_listener_, this);
    }
  }

  static const wl_registry_listener registry_listener_;
  static const wl_keyboard_listener keyboard_listener_;

  LabwcLayoutProvider& provider_;
  wl_display* display_;
  wl_registry* registry_{nullptr};
  wl_keyboard* keyboard_{nullptr};
  Seat* selected_{nullptr};
  std::vector<std::unique_ptr<Seat>> seats_;
  LayoutState layout_;
  std::unique_ptr<QSocketNotifier> read_;
  std::unique_ptr<QSocketNotifier> write_;
};

const wl_registry_listener LabwcLayoutProvider::Connection::registry_listener_{
    .global =
        [](void* data, wl_registry* registry, uint32_t global_name, const char* interface, uint32_t version) {
          if (std::strcmp(interface, wl_seat_interface.name) == 0) {
            auto& connection = *static_cast<Connection*>(data);
            auto* proxy = static_cast<wl_seat*>(
                wl_registry_bind(registry, global_name, &wl_seat_interface, std::min(version, 7U)));
            auto seat = std::make_unique<Seat>(connection, global_name, proxy);
            static constexpr wl_seat_listener kSeatListener{
                .capabilities =
                    [](void* data, wl_seat*, uint32_t capabilities) {
                      auto& seat = *static_cast<Seat*>(data);
                      seat.keyboard_capable = (capabilities & WL_SEAT_CAPABILITY_KEYBOARD) != 0;
                      seat.connection.get().selectKeyboard();
                    },
                .name =
                    [](void* data, wl_seat*, const char* name) {
                      auto& seat = *static_cast<Seat*>(data);
                      seat.name = QString::fromUtf8(name);
                      seat.connection.get().selectKeyboard();
                    },
            };
            wl_seat_add_listener(proxy, &kSeatListener, seat.get());
            connection.seats_.push_back(std::move(seat));
          }
        },
    .global_remove =
        [](void* data, wl_registry*, uint32_t global_name) {
          auto& connection = *static_cast<Connection*>(data);
          for (const auto& seat : connection.seats_) {
            if (seat->id == global_name) {
              seat->keyboard_capable = false;
            }
          }
          connection.selectKeyboard();
          std::erase_if(connection.seats_, [global_name](const auto& seat) { return seat->id == global_name; });
        },
};

const wl_keyboard_listener LabwcLayoutProvider::Connection::keyboard_listener_{
    .keymap =
        [](void* data, wl_keyboard*, uint32_t format, int32_t descriptor, uint32_t size) {
          auto& connection = *static_cast<Connection*>(data);
          if (format == WL_KEYBOARD_KEYMAP_FORMAT_XKB_V1 && size > 0) {
            void* text = mmap(nullptr, size, PROT_READ, MAP_PRIVATE, descriptor, 0);
            if (text != MAP_FAILED) {
              auto bytes = QByteArrayView(static_cast<const char*>(text), size);
              if (bytes.back() == '\0') {
                bytes.chop(1);
              }
              connection.layout_.replaceKeymap(bytes);
              munmap(text, size);
            } else {
              connection.layout_.replaceKeymap({});
            }
          } else {
            connection.layout_.replaceKeymap({});
          }
          ::close(descriptor);
          connection.provider_.setLayoutName(connection.layout_.layoutName());
        },
    .enter = [](void*, wl_keyboard*, uint32_t, wl_surface*, wl_array*) {},
    .leave = [](void*, wl_keyboard*, uint32_t, wl_surface*) {},
    .key = [](void*, wl_keyboard*, uint32_t, uint32_t, uint32_t, uint32_t) {},
    .modifiers =
        [](void* data, wl_keyboard*, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t group) {
          auto& connection = *static_cast<Connection*>(data);
          connection.layout_.setGroup(group);
          connection.provider_.setLayoutName(connection.layout_.layoutName());
        },
    .repeat_info = [](void*, wl_keyboard*, int32_t, int32_t) {},
};

LabwcLayoutProvider::LabwcLayoutProvider() = default;
LabwcLayoutProvider::~LabwcLayoutProvider() = default;

void LabwcLayoutProvider::start() {
  if (!connection_) {
    connection_ = std::make_unique<Connection>(*this);
  }
}
