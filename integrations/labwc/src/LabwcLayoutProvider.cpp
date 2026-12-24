#include "LabwcLayoutProvider.h"

#include <QByteArrayView>
#include <QSocketNotifier>

#include <algorithm>
#include <cerrno>
#include <cstring>
#include <functional>
#include <holonight_system/compositor/KeyboardLayout.h>
#include <sys/mman.h>
#include <unistd.h>
#include <vector>
#include <wayland-client.h>
#include <xkbcommon/xkbcommon.h>

namespace {
QStringList layoutNames(QByteArrayView text) {
  if (text.empty()) return {};
  const std::unique_ptr<xkb_context, decltype(&xkb_context_unref)> context{xkb_context_new(XKB_CONTEXT_NO_FLAGS),
                                                                           xkb_context_unref};
  if (!context) return {};
  const std::unique_ptr<xkb_keymap, decltype(&xkb_keymap_unref)> keymap{
      xkb_keymap_new_from_buffer(context.get(), text.data(), static_cast<size_t>(text.size()),
                                 XKB_KEYMAP_FORMAT_TEXT_V1, XKB_KEYMAP_COMPILE_NO_FLAGS),
      xkb_keymap_unref};
  if (!keymap) return {};
  QStringList names;
  for (xkb_layout_index_t i = 0; i < xkb_keymap_num_layouts(keymap.get()); ++i) {
    names.append(QString::fromUtf8(xkb_keymap_layout_get_name(keymap.get(), i)));
  }
  return names;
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
    provider_.publish({}, -1);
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
    names_.clear();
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
    provider_.publish({}, -1);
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
  void publish(uint32_t group) {
    if (group >= names_.size()) {
      provider_.publish({}, -1);
    } else if (keyboard_layout_global_) {
      provider_.publish(names_, static_cast<int>(group));
    } else {
      provider_.publish({names_.at(group)}, 0);
    }
  }

  QStringList names_;
  uint32_t keyboard_layout_global_{0};
  std::unique_ptr<QSocketNotifier> read_;
  std::unique_ptr<QSocketNotifier> write_;
};

const wl_registry_listener LabwcLayoutProvider::Connection::registry_listener_{
    .global =
        [](void* data, wl_registry* registry, uint32_t global_name, const char* interface, uint32_t version) {
          if (std::strcmp(interface, "holonight_keyboard_layout_v1") == 0) {
            static_cast<Connection*>(data)->keyboard_layout_global_ = global_name;
          } else if (std::strcmp(interface, wl_seat_interface.name) == 0) {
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
          if (connection.keyboard_layout_global_ == global_name) {
            connection.keyboard_layout_global_ = 0;
            const auto name = connection.provider_.layoutName();
            if (!name.isEmpty()) connection.provider_.publish({name}, 0);
          }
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
              connection.names_ = layoutNames(bytes);
              munmap(text, size);
            } else {
              connection.names_.clear();
            }
          } else {
            connection.names_.clear();
          }
          ::close(descriptor);
          // HoloNight WM follows keymap replacement with the active group.
          // Clearing availability between them would silently re-prime the OSD.
          if (connection.keyboard_layout_global_ && connection.names_.size() > 1) return;
          connection.publish(connection.names_.size() == 1 ? 0 : XKB_LAYOUT_INVALID);
        },
    .enter = [](void*, wl_keyboard*, uint32_t, wl_surface*, wl_array*) {},
    .leave = [](void*, wl_keyboard*, uint32_t, wl_surface*) {},
    .key = [](void*, wl_keyboard*, uint32_t, uint32_t, uint32_t, uint32_t) {},
    .modifiers =
        [](void* data, wl_keyboard*, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t group) {
          auto& connection = *static_cast<Connection*>(data);
          connection.publish(group);
        },
    .repeat_info = [](void*, wl_keyboard*, int32_t, int32_t) {},
};

LabwcLayoutProvider::LabwcLayoutProvider() = default;
LabwcLayoutProvider::~LabwcLayoutProvider() = default;

void LabwcLayoutProvider::start() {
  if (!connection_) {
    controls_ = KeyboardLayout::create(this);
    if (controls_) {
      connect(controls_, &KeyboardLayout::changed, this, &LabwcLayoutProvider::layoutsChanged);
      connect(controls_, &KeyboardLayout::result, this, [this](KeyboardLayout::Result result) {
        emit selectionFinished(result == KeyboardLayout::Result::Success ? QString{}
                                                                         : tr("Could not switch keyboard layout."));
      });
    }
    connection_ = std::make_unique<Connection>(*this);
  }
}

void LabwcLayoutProvider::publish(const QStringList& names, int active) {
  if (layouts_ == names && active_index_ == active) return;
  layouts_ = names;
  active_index_ = active;
  setLayoutName(names.value(active));
  emit layoutsChanged();
}

bool LabwcLayoutProvider::canSwitch() const {
  return controls_ && controls_->canSelect() && layouts_.size() > 1 &&
         controls_->snapshot().layouts.size() == layouts_.size();
}

void LabwcLayoutProvider::selectLayout(int index) {
  if (!canSwitch() || index < 0 || index >= layouts_.size()) {
    emit selectionFinished(tr("Keyboard layout is unavailable."));
    return;
  }
  controls_->selectLayout(controls_->snapshot().generation, index, layouts_.at(index));
}
