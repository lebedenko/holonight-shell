#include "LabwcLayoutProvider.h"

#include <QSignalSpy>
#include <QSocketNotifier>
#include <QTemporaryFile>
#include <QTest>

#include <array>
#include <cstdlib>
#include <cstring>
#include <gtest/gtest.h>
#include <sys/socket.h>
#include <unistd.h>
#include <wayland-server.h>
#include <xkbcommon/xkbcommon.h>

namespace {
class TestSeat {
 public:
  explicit TestSeat(wl_display* display) {
    wl_global_create(display, &wl_seat_interface, 7, this,
                     [](wl_client* client, void* data, uint32_t version, uint32_t resource_id) {
                       auto& seat = *static_cast<TestSeat*>(data);
                       seat.resource =
                           wl_resource_create(client, &wl_seat_interface, static_cast<int>(version), resource_id);
                       wl_resource_set_implementation(seat.resource, &seat_requests_, &seat, nullptr);
                       wl_seat_send_name(seat.resource, "seat0");
                       wl_seat_send_capabilities(seat.resource, WL_SEAT_CAPABILITY_KEYBOARD);
                     });
  }

  wl_resource* resource{nullptr};
  wl_resource* keyboard{nullptr};

 private:
  static const struct wl_seat_interface seat_requests_;
};

const struct wl_seat_interface TestSeat::seat_requests_{
    .get_pointer = nullptr,
    .get_keyboard =
        [](wl_client* client, wl_resource* resource, uint32_t resource_id) {
          auto& seat = *static_cast<TestSeat*>(wl_resource_get_user_data(resource));
          seat.keyboard =
              wl_resource_create(client, &wl_keyboard_interface, wl_resource_get_version(resource), resource_id);
          static const struct wl_keyboard_interface keyboard_requests{
              .release = [](wl_client*, wl_resource* resource) { wl_resource_destroy(resource); }};
          wl_resource_set_implementation(seat.keyboard, &keyboard_requests, &seat, [](wl_resource* keyboard) {
            static_cast<TestSeat*>(wl_resource_get_user_data(keyboard))->keyboard = nullptr;
          });
        },
    .get_touch = nullptr,
    .release = [](wl_client*, wl_resource* resource) { wl_resource_destroy(resource); },
};

void sendKeymap(wl_resource* keyboard, const char* layouts) {
  const std::unique_ptr<xkb_context, decltype(&xkb_context_unref)> context{xkb_context_new(XKB_CONTEXT_NO_FLAGS),
                                                                           xkb_context_unref};
  ASSERT_NE(context, nullptr);
  const xkb_rule_names rules{.layout = layouts};
  const std::unique_ptr<xkb_keymap, decltype(&xkb_keymap_unref)> keymap{
      xkb_keymap_new_from_names(context.get(), &rules, XKB_KEYMAP_COMPILE_NO_FLAGS), xkb_keymap_unref};
  ASSERT_NE(keymap, nullptr);
  const std::unique_ptr<char, decltype(&std::free)> text{
      xkb_keymap_get_as_string(keymap.get(), XKB_KEYMAP_FORMAT_TEXT_V1), std::free};
  ASSERT_NE(text, nullptr);
  const auto size = std::strlen(text.get()) + 1;
  QTemporaryFile file;
  ASSERT_TRUE(file.open());
  ASSERT_EQ(file.write(text.get(), static_cast<qint64>(size)), static_cast<qint64>(size));
  ASSERT_TRUE(file.flush());
  wl_keyboard_send_keymap(keyboard, WL_KEYBOARD_KEYMAP_FORMAT_XKB_V1, file.handle(), static_cast<uint32_t>(size));
}
}  // namespace

TEST(LabwcLayoutProviderTest, WaitsForGroupDeduplicatesClearsAndHandlesReplacement) {
  std::unique_ptr<wl_display, decltype(&wl_display_destroy)> server(wl_display_create(), wl_display_destroy);
  ASSERT_NE(server, nullptr);
  TestSeat seat(server.get());
  // Destroy server-side resources while the seat listener data is still alive.
  const auto destroy_clients = [&server](wl_display*) { wl_display_destroy_clients(server.get()); };
  const std::unique_ptr<wl_display, decltype(destroy_clients)> clients(server.get(), destroy_clients);
  std::array<int, 2> sockets{};
  ASSERT_EQ(socketpair(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0, sockets.data()), 0);
  ASSERT_NE(wl_client_create(server.get(), sockets[0]), nullptr);
  auto* loop = wl_display_get_event_loop(server.get());
  QSocketNotifier server_socket(wl_event_loop_get_fd(loop), QSocketNotifier::Read);
  QObject::connect(&server_socket, &QSocketNotifier::activated, &server_socket, [loop, &server] {
    wl_event_loop_dispatch(loop, 0);
    wl_display_flush_clients(server.get());
  });

  LabwcLayoutProvider provider;
  QSignalSpy changes(&provider, &KeyboardLayoutProvider::layoutNameChanged);
  const auto saved_socket = qgetenv("WAYLAND_SOCKET");
  qputenv("WAYLAND_SOCKET", QByteArray::number(sockets[1]));
  provider.start();
  if (saved_socket.isNull()) {
    qunsetenv("WAYLAND_SOCKET");
  } else {
    qputenv("WAYLAND_SOCKET", saved_socket);
  }

  ASSERT_TRUE(QTest::qWaitFor([&] { return seat.keyboard != nullptr; }));
  sendKeymap(seat.keyboard, "us,ua");
  wl_display_flush_clients(server.get());
  QTest::qWait(20);
  EXPECT_TRUE(provider.layoutName().isEmpty());
  EXPECT_EQ(changes.count(), 0);

  wl_keyboard_send_modifiers(seat.keyboard, 1, 0, 0, 0, 2);
  wl_keyboard_send_modifiers(seat.keyboard, 2, 0, 0, 0, 1);
  wl_keyboard_send_modifiers(seat.keyboard, 3, 1, 0, 0, 1);
  wl_display_flush_clients(server.get());
  ASSERT_TRUE(QTest::qWaitFor([&] { return provider.layoutName() == "Ukrainian"; }));
  EXPECT_EQ(changes.count(), 1);
  EXPECT_EQ(provider.layouts(), QStringList{"Ukrainian"});
  EXPECT_FALSE(provider.canSwitch());

  sendKeymap(seat.keyboard, "ua,us");
  wl_display_flush_clients(server.get());
  ASSERT_TRUE(QTest::qWaitFor([&] { return provider.layoutName().isEmpty(); }));
  wl_keyboard_send_modifiers(seat.keyboard, 4, 0, 0, 0, 1);
  wl_display_flush_clients(server.get());
  ASSERT_TRUE(QTest::qWaitFor([&] { return provider.layoutName() == "English (US)"; }));
  EXPECT_EQ(changes.count(), 3);

  static const wl_interface desktop{"holonight_keyboard_layout_v1", 1, 0, nullptr, 0, nullptr};
  auto* capability = wl_global_create(server.get(), &desktop, 1, nullptr, [](wl_client*, void*, uint32_t, uint32_t) {});
  ASSERT_NE(capability, nullptr);
  sendKeymap(seat.keyboard, "us,de");
  wl_keyboard_send_modifiers(seat.keyboard, 5, 0, 0, 0, 1);
  wl_display_flush_clients(server.get());
  ASSERT_TRUE(QTest::qWaitFor([&] { return provider.layoutName() == "German"; }));
  EXPECT_EQ(provider.layouts(), QStringList({"English (US)", "German"}));
  EXPECT_EQ(provider.activeIndex(), 1);
  EXPECT_FALSE(provider.canSwitch());  // Version 1 only supports configuration.
  sendKeymap(seat.keyboard, "ua,de");
  wl_keyboard_send_modifiers(seat.keyboard, 6, 0, 0, 0, 1);
  wl_display_flush_clients(server.get());
  ASSERT_TRUE(QTest::qWaitFor([&] { return provider.layouts() == QStringList({"Ukrainian", "German"}); }));
  // An intermediate empty label would reset the OSD's previous selection.
  EXPECT_EQ(changes.count(), 4);

  wl_global_destroy(capability);
  wl_display_flush_clients(server.get());
  ASSERT_TRUE(QTest::qWaitFor([&] { return provider.layouts() == QStringList{"German"}; }));
  EXPECT_EQ(provider.activeIndex(), 0);

  wl_seat_send_capabilities(seat.resource, 0);
  wl_display_flush_clients(server.get());
  ASSERT_TRUE(QTest::qWaitFor([&] { return seat.keyboard == nullptr; }));
  EXPECT_TRUE(provider.layoutName().isEmpty());
  EXPECT_EQ(changes.count(), 5);

  wl_seat_send_capabilities(seat.resource, WL_SEAT_CAPABILITY_KEYBOARD);
  wl_display_flush_clients(server.get());
  ASSERT_TRUE(QTest::qWaitFor([&] { return seat.keyboard != nullptr; }));
  sendKeymap(seat.keyboard, "us");
  wl_display_flush_clients(server.get());
  ASSERT_TRUE(QTest::qWaitFor([&] { return provider.layoutName() == "English (US)"; }));
  wl_display_destroy_clients(server.get());
  ASSERT_TRUE(QTest::qWaitFor([&] { return provider.layoutName().isEmpty(); }));
  EXPECT_EQ(changes.count(), 7);
}
