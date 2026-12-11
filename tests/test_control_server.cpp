#include "ControlCommandBuffer.h"
#include "ControlServer.h"

#include <gtest/gtest.h>

TEST(ControlServer, DecodesToggleLauncherCommand) {
  const ControlServer::DecodedCommand decoded = ControlServer::decodeCommand(QByteArrayLiteral(" toggle-launcher\n"));

  EXPECT_EQ(decoded.type, ControlServer::CommandType::ToggleLauncher);
  EXPECT_TRUE(decoded.argument.isEmpty());
}

TEST(ControlServer, DecodesToggleClipboardCommand) {
  const auto decoded = ControlServer::decodeCommand(QByteArrayLiteral(" toggle-clipboard\n"));

  EXPECT_EQ(decoded.type, ControlServer::CommandType::ToggleClipboard);
  EXPECT_TRUE(decoded.argument.isEmpty());
}

TEST(ControlServer, DecodesSidebarToggleCommand) {
  const ControlServer::DecodedCommand decoded = ControlServer::decodeCommand(QByteArrayLiteral("sidebar:toggle:DP-3"));

  EXPECT_EQ(decoded.type, ControlServer::CommandType::ToggleSidebar);
  EXPECT_EQ(decoded.argument, QStringLiteral("DP-3"));
}

TEST(ControlServer, DecodesChatToggleCommand) {
  const ControlServer::DecodedCommand decoded = ControlServer::decodeCommand(QByteArrayLiteral("chat:toggle:DP-5"));

  EXPECT_EQ(decoded.type, ControlServer::CommandType::ToggleChat);
  EXPECT_EQ(decoded.argument, QStringLiteral("DP-5"));
}

TEST(ControlServer, DecodesChatToggleWithDefaultMonitor) {
  const ControlServer::DecodedCommand decoded = ControlServer::decodeCommand(QByteArrayLiteral("chat:toggle:"));

  EXPECT_EQ(decoded.type, ControlServer::CommandType::ToggleChat);
  EXPECT_TRUE(decoded.argument.isEmpty());
}

TEST(ControlServer, DecodesSidebarOpenWithOptionalTab) {
  const auto overview = ControlServer::decodeCommand("sidebar:open:");
  EXPECT_EQ(overview.type, ControlServer::CommandType::OpenSidebar);
  EXPECT_TRUE(overview.argument.isEmpty());

  const auto schedule = ControlServer::decodeCommand("sidebar:open:outage-watch.schedule");
  EXPECT_EQ(schedule.type, ControlServer::CommandType::OpenSidebar);
  EXPECT_EQ(schedule.argument, QStringLiteral("outage-watch.schedule"));
}

TEST(ControlServer, IgnoresUnknownCommand) {
  const ControlServer::DecodedCommand decoded = ControlServer::decodeCommand(QByteArrayLiteral("sidebar:unknown:DP-3"));

  EXPECT_EQ(decoded.type, ControlServer::CommandType::Unknown);
  EXPECT_TRUE(decoded.argument.isEmpty());
}

TEST(ControlCommandBuffer, AccumulatesFragmentedCommand) {
  ControlCommandBuffer buffer;

  EXPECT_TRUE(buffer.append("toggle-"));
  EXPECT_TRUE(buffer.append("launcher"));

  const ControlServer::DecodedCommand decoded = ControlServer::decodeCommand(buffer.take());
  EXPECT_EQ(decoded.type, ControlServer::CommandType::ToggleLauncher);
}

TEST(ControlCommandBuffer, RejectsOversizedCommand) {
  ControlCommandBuffer buffer;

  EXPECT_FALSE(buffer.append(QByteArray(ControlCommandBuffer::kMaxBytes + 1, 'x')));
  EXPECT_TRUE(buffer.take().isEmpty());
}

TEST(ControlServer, DecodesWindowOverview) {
  EXPECT_EQ(ControlServer::decodeCommand("toggle-workspace-overview").type,
            ControlServer::CommandType::ToggleWorkspaceOverview);
  EXPECT_EQ(ControlServer::decodeCommand("toggle-window-overview").type,
            ControlServer::CommandType::ToggleWindowOverview);
}
