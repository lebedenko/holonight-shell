#include "HyprlandLayoutProvider.h"
#include "KeyboardLayoutService.h"
#include "ShellHyprlandIpcClient.h"

#include <QSignalSpy>

#include <gtest/gtest.h>

// Fake transport: records connectEventStream/runCommand calls and lets
// tests emit signals directly without a live Hyprland socket.
namespace {
class FakeShellHyprlandIpcTransport final : public ShellHyprlandIpcTransport {
 public:
  explicit FakeShellHyprlandIpcTransport(QObject* parent = nullptr) : ShellHyprlandIpcTransport(parent) {}

  void connectEventStream() override { connect_count++; }

  bool runCommand(const QByteArray& command, CommandCompletePredicate /*predicate*/ = {}) override {
    last_command = command;
    run_command_count++;
    return true;
  }

  [[nodiscard]] bool hasRunningCommand() const override { return simulate_running; }

  void fireEventLine(const QByteArray& line) { emit eventLineReceived(line); }
  void fireConnected() { emit eventStreamConnected(); }
  void fireCommandFinished(const QByteArray& response, bool success) { emit commandFinished(response, success); }

  int connect_count{0};
  int run_command_count{0};
  QByteArray last_command;
  bool simulate_running{false};
};
}  // namespace

TEST(KeyboardLayoutService, ProcessEventLineUpdatesLayoutCode) {
  auto transport = std::make_unique<FakeShellHyprlandIpcTransport>();
  FakeShellHyprlandIpcTransport* fake = transport.get();
  KeyboardLayoutService service(std::make_unique<HyprlandLayoutProvider>(std::move(transport)));
  service.start();

  fake->fireEventLine("activelayout>>at-translated-set-2-keyboard,English (US)");

  EXPECT_EQ(service.layoutCode(), QStringLiteral("EN"));
}

TEST(KeyboardLayoutService, ProcessEventLineIgnoresUnrelatedEvent) {
  auto transport = std::make_unique<FakeShellHyprlandIpcTransport>();
  FakeShellHyprlandIpcTransport* fake = transport.get();
  KeyboardLayoutService service(std::make_unique<HyprlandLayoutProvider>(std::move(transport)));
  service.start();

  fake->fireEventLine("activewindow>>kitty,build output");

  EXPECT_TRUE(service.layoutCode().isEmpty());
}

TEST(KeyboardLayoutService, OnCommandFinishedUpdatesLayoutCode) {
  auto transport = std::make_unique<FakeShellHyprlandIpcTransport>();
  FakeShellHyprlandIpcTransport* fake = transport.get();
  KeyboardLayoutService service(std::make_unique<HyprlandLayoutProvider>(std::move(transport)));
  service.start();

  const QByteArray json = R"json({"keyboards":[{"main":true,"active_keymap":"Ukrainian"}]})json";
  fake->fireCommandFinished(json, true);

  EXPECT_EQ(service.layoutCode(), QStringLiteral("UK"));
}

TEST(KeyboardLayoutService, OnCommandFinishedIgnoresFailedResponse) {
  auto transport = std::make_unique<FakeShellHyprlandIpcTransport>();
  FakeShellHyprlandIpcTransport* fake = transport.get();
  KeyboardLayoutService service(std::make_unique<HyprlandLayoutProvider>(std::move(transport)));
  service.start();

  const QByteArray json = R"json({"keyboards":[{"main":true,"active_keymap":"Ukrainian"}]})json";
  fake->fireCommandFinished(json, false);

  EXPECT_TRUE(service.layoutCode().isEmpty());
}

TEST(KeyboardLayoutService, SetLayoutCodeDeduplicatesIdenticalValues) {
  auto transport = std::make_unique<FakeShellHyprlandIpcTransport>();
  FakeShellHyprlandIpcTransport* fake = transport.get();
  KeyboardLayoutService service(std::make_unique<HyprlandLayoutProvider>(std::move(transport)));
  service.start();

  QSignalSpy spy(&service, &KeyboardLayoutService::layoutCodeChanged);

  fake->fireEventLine("activelayout>>kbd,English (US)");
  fake->fireEventLine("activelayout>>kbd,English (US)");

  EXPECT_EQ(spy.count(), 1);
  EXPECT_EQ(service.layoutCode(), QStringLiteral("EN"));
}

// REQ-C-014: the full layout name is retained alongside the derived code.
TEST(KeyboardLayoutService, EventLineRetainsBothTheNameAndTheCode) {
  auto transport = std::make_unique<FakeShellHyprlandIpcTransport>();
  FakeShellHyprlandIpcTransport* fake = transport.get();
  KeyboardLayoutService service(std::make_unique<HyprlandLayoutProvider>(std::move(transport)));
  service.start();

  fake->fireEventLine("activelayout>>at-translated-set-2-keyboard,English (US)");

  EXPECT_EQ(service.layoutCode(), QStringLiteral("EN"));
  EXPECT_EQ(service.layoutName(), QStringLiteral("English (US)"));
}

TEST(KeyboardLayoutService, DevicesQueryResponseRetainsBothTheNameAndTheCode) {
  auto transport = std::make_unique<FakeShellHyprlandIpcTransport>();
  FakeShellHyprlandIpcTransport* fake = transport.get();
  KeyboardLayoutService service(std::make_unique<HyprlandLayoutProvider>(std::move(transport)));
  service.start();

  const QByteArray json = R"json({"keyboards":[{"main":true,"active_keymap":"Ukrainian"}]})json";
  fake->fireCommandFinished(json, true);

  EXPECT_EQ(service.layoutCode(), QStringLiteral("UK"));
  EXPECT_EQ(service.layoutName(), QStringLiteral("Ukrainian"));
}

TEST(KeyboardLayoutService, SetLayoutNameDeduplicatesIdenticalValues) {
  auto transport = std::make_unique<FakeShellHyprlandIpcTransport>();
  FakeShellHyprlandIpcTransport* fake = transport.get();
  KeyboardLayoutService service(std::make_unique<HyprlandLayoutProvider>(std::move(transport)));
  service.start();

  QSignalSpy spy(&service, &KeyboardLayoutService::layoutNameChanged);

  fake->fireEventLine("activelayout>>kbd,English (US)");
  fake->fireEventLine("activelayout>>kbd,English (US)");

  EXPECT_EQ(spy.count(), 1);
}

// Two distinct names can share a code. The name must still update, and the code must stay put --
// this is the case that makes layoutName worth storing separately rather than deriving on demand.
TEST(KeyboardLayoutService, NameChangeWithAnUnchangedCodeUpdatesOnlyTheName) {
  auto transport = std::make_unique<FakeShellHyprlandIpcTransport>();
  FakeShellHyprlandIpcTransport* fake = transport.get();
  KeyboardLayoutService service(std::make_unique<HyprlandLayoutProvider>(std::move(transport)));
  service.start();

  fake->fireEventLine("activelayout>>kbd,English (US)");

  QSignalSpy name_spy(&service, &KeyboardLayoutService::layoutNameChanged);
  QSignalSpy code_spy(&service, &KeyboardLayoutService::layoutCodeChanged);

  fake->fireEventLine("activelayout>>kbd,English (UK)");

  EXPECT_EQ(name_spy.count(), 1);
  EXPECT_EQ(code_spy.count(), 0);
  EXPECT_EQ(service.layoutName(), QStringLiteral("English (UK)"));
  EXPECT_EQ(service.layoutCode(), QStringLiteral("EN"));
}

// Pins the commit order relied on by consumers that read both properties from either signal: when
// the code signal arrives, the name is already the matching one, never the previous layout's.
TEST(KeyboardLayoutService, NameIsAlreadyCommittedWhenTheCodeSignalFires) {
  auto transport = std::make_unique<FakeShellHyprlandIpcTransport>();
  FakeShellHyprlandIpcTransport* fake = transport.get();
  KeyboardLayoutService service(std::make_unique<HyprlandLayoutProvider>(std::move(transport)));
  service.start();

  fake->fireEventLine("activelayout>>kbd,English (US)");

  QString name_seen_with_code_change;
  QObject::connect(&service, &KeyboardLayoutService::layoutCodeChanged, &service,
                   [&service, &name_seen_with_code_change] { name_seen_with_code_change = service.layoutName(); });

  fake->fireEventLine("activelayout>>kbd,Ukrainian");

  EXPECT_EQ(name_seen_with_code_change, QStringLiteral("Ukrainian"));
}

TEST(KeyboardLayoutService, StartIsIdempotent) {
  auto transport = std::make_unique<FakeShellHyprlandIpcTransport>();
  FakeShellHyprlandIpcTransport* fake = transport.get();
  KeyboardLayoutService service(std::make_unique<HyprlandLayoutProvider>(std::move(transport)));

  service.start();
  service.start();

  EXPECT_EQ(fake->connect_count, 1);
}

TEST(KeyboardLayoutService, EventSocketConnectedTriggersDevicesQuery) {
  auto transport = std::make_unique<FakeShellHyprlandIpcTransport>();
  FakeShellHyprlandIpcTransport* fake = transport.get();
  KeyboardLayoutService service(std::make_unique<HyprlandLayoutProvider>(std::move(transport)));
  service.start();

  fake->fireConnected();

  EXPECT_EQ(fake->run_command_count, 1);
  EXPECT_EQ(fake->last_command, QByteArrayLiteral("j/devices"));
}

namespace {
QByteArray devices(int index, bool matching = true) {
  return QStringLiteral(R"json({"keyboards":[
    {"main":true,"name":"internal","layout":"us, us","variant":",dvorak",
     "active_layout_index":%1,"active_keymap":"%2"},
    {"name":"external","layout":"us,us","variant":",%3","active_layout_index":%1}
  ]})json")
      .arg(index)
      .arg(index ? "English (Dvorak)" : "English (US)", matching ? "dvorak" : "colemak")
      .toUtf8();
}
}  // namespace

TEST(KeyboardLayoutService, ConfirmsBothKeyboardsAndDistinguishesVariantsWithSameCode) {
  auto transport = std::make_unique<FakeShellHyprlandIpcTransport>();
  auto* fake = transport.get();
  KeyboardLayoutService service(std::make_unique<HyprlandLayoutProvider>(std::move(transport)));
  service.start();
  fake->fireConnected();
  fake->fireCommandFinished(devices(0), true);
  ASSERT_EQ(service.layouts().size(), 2);
  EXPECT_EQ(service.layouts()[1].toMap()["name"], "English (Dvorak)");
  EXPECT_EQ(service.layouts()[1].toMap()["code"], "EN");
  QSignalSpy success(&service, &KeyboardLayoutService::selectionSucceeded);
  service.selectLayout(1);
  EXPECT_TRUE(service.pending());
  EXPECT_EQ(fake->last_command, "/switchxkblayout internal 1");
  service.selectLayout(0);
  fake->fireCommandFinished("ok", true);
  EXPECT_EQ(fake->last_command, "/switchxkblayout external 1");
  fake->fireCommandFinished("ok", true);
  EXPECT_EQ(fake->last_command, "j/devices");
  EXPECT_TRUE(service.pending());
  fake->fireCommandFinished(devices(1), true);
  EXPECT_EQ(success.count(), 1);
  EXPECT_EQ(service.activeIndex(), 1);
  EXPECT_FALSE(service.pending());
  EXPECT_TRUE(service.error().isEmpty());
}

TEST(KeyboardLayoutService, ReportsPartialFailureAndRefreshesMainOnlyAfterReconnect) {
  auto transport = std::make_unique<FakeShellHyprlandIpcTransport>();
  auto* fake = transport.get();
  KeyboardLayoutService service(std::make_unique<HyprlandLayoutProvider>(std::move(transport)));
  service.start();
  fake->fireConnected();
  fake->fireCommandFinished(devices(0), true);
  service.selectLayout(1);
  fake->fireCommandFinished("ok", true);
  fake->fireCommandFinished("error", true);
  fake->fireCommandFinished(devices(1), true);
  EXPECT_FALSE(service.pending());
  EXPECT_FALSE(service.error().isEmpty());
  fake->eventStreamDisconnected();
  EXPECT_FALSE(service.available());
  fake->fireConnected();
  fake->fireCommandFinished(devices(1, false), true);
  service.selectLayout(0);
  EXPECT_EQ(fake->last_command, "/switchxkblayout internal 0");
  fake->fireCommandFinished("ok", true);
  EXPECT_EQ(fake->last_command, "j/devices");
  fake->fireCommandFinished(devices(1, false), true);
  EXPECT_FALSE(service.error().isEmpty());
  fake->fireEventLine("activelayout>>internal,English (US)");
  EXPECT_EQ(service.activeIndex(), 0);
  fake->fireCommandFinished(devices(0, false), true);
  EXPECT_TRUE(service.canSwitch());
}

TEST(KeyboardLayoutService, ConfigurationRefreshAndTimedOutConfirmationAllowRetry) {
  auto transport = std::make_unique<FakeShellHyprlandIpcTransport>();
  auto* fake = transport.get();
  KeyboardLayoutService service(std::make_unique<HyprlandLayoutProvider>(std::move(transport)));
  service.start();
  fake->fireConnected();
  fake->fireCommandFinished(devices(0), true);
  fake->fireEventLine("configreloaded>>");
  EXPECT_FALSE(service.canSwitch());
  fake->fireCommandFinished(devices(0, false), true);
  service.selectLayout(1);
  fake->fireCommandFinished("ok", true);
  fake->fireCommandFinished({}, false);
  EXPECT_FALSE(service.error().isEmpty());
  EXPECT_TRUE(service.canSwitch());
  service.selectLayout(1);
  fake->fireCommandFinished("ok", true);
  fake->fireCommandFinished(devices(1, false), true);
  EXPECT_TRUE(service.error().isEmpty());
  EXPECT_EQ(service.activeIndex(), 1);
}

TEST(KeyboardLayoutService, ObservationOnlyProviderExposesOneReadOnlyLayout) {
  class Observer : public NamedKeyboardLayoutProvider {
   public:
    void start() override { setLayoutName("German"); }
  };
  KeyboardLayoutService service(std::make_unique<Observer>());
  service.start();
  EXPECT_FALSE(service.canSwitch());
  EXPECT_EQ(service.activeIndex(), 0);
  ASSERT_EQ(service.layouts().size(), 1);
  EXPECT_EQ(service.layouts().first().toMap()["code"], "DE");
  service.selectLayout(0);
  EXPECT_FALSE(service.pending());
}
