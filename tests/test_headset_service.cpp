#include "HeadsetService.h"

#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include <gtest/gtest.h>

namespace {
// Relevant fields from HeadsetControl 4.3.0 discovery.
const QByteArray logitech = R"({"device":"Logitech G PRO X 2 LIGHTSPEED","id_vendor":"0x046d","id_product":"0x0af7",
"capabilities":["CAP_SIDETONE","CAP_BATTERY_STATUS","CAP_INACTIVE_TIME","CAP_EQUALIZER_PRESET","CAP_EQUALIZER"],
"battery":{"status":"BATTERY_AVAILABLE","level":94,"time_to_empty_min":2820},
"equalizer_presets_count":5,"equalizer_presets":{"flat":[],"bass boost":[],"team chat":[],"shooter":[],"moba":[]}})";
const QByteArray simulated = R"({"device":"HeadsetControl Test device","id_vendor":"0xf00b","id_product":"0xa00c",
"capabilities":["CAP_SIDETONE","CAP_BATTERY_STATUS","CAP_EQUALIZER"],"sidetone":{"level":85},
"battery":{"status":"BATTERY_AVAILABLE","level":42,"time_to_empty_min":302},
"equalizer":{"bands":10,"baseline":0,"step":0.5,"min":-12,"max":12}})";

class HeadsetTest : public testing::Test {
 protected:
  QTemporaryDir dir;
  QString program = dir.filePath("cli");
  void put(const QString& name, const QByteArray& data) {
    QFile file(dir.filePath(name));
    ASSERT_TRUE(file.open(QIODevice::WriteOnly));
    ASSERT_EQ(file.write(data), data.size());
  }
  void snapshot(const QByteArray& records) { put("status", "{\"devices\":[" + records + "]}"); }
  QByteArray calls() {
    QFile file(dir.filePath("calls"));
    if (!file.open(QIODevice::ReadOnly)) return {};
    return file.readAll();
  }
  void SetUp() override {
    put("cli", R"(#!/bin/sh
cd "${0%/*}"
echo "$@" >> calls
if [ "$#" = 4 ]; then
  if [ -f timeout ]; then exec sleep 5; fi
  if [ -f transient ]; then
    mv transient consumed
    echo '{"devices":[{"errors":{"battery":"Device is offline or not responding"}}]}'
    exit 0
  fi
  cat status
else
  cat action
fi
)");
    ASSERT_TRUE(QFile::setPermissions(program, QFile::ReadOwner | QFile::ExeOwner));
    snapshot(logitech);
  }
  static bool idle(HeadsetService& service) {
    return QTest::qWaitFor([&] { return !service.busy(); }, 2000);
  }
};

TEST_F(HeadsetTest, DiscoverySelectionAndCapabilities) {
  snapshot(logitech + "," + simulated);
  HeadsetService service(program);
  service.refresh();
  ASSERT_TRUE(idle(service));
  EXPECT_EQ(calls(), "--timeout 1500 -o json\n");
  ASSERT_EQ(service.devices().size(), 2);
  auto device = service.selected();
  EXPECT_EQ(device["time"], "47 h");
  EXPECT_EQ(device["level"], 94);
  EXPECT_EQ(device["eq"].toMap()["bands"], 5);
  EXPECT_EQ(device["presets"].toStringList(), QStringList({"Flat", "Bass Boost", "Team Chat", "Shooter", "MOBA"}));
  service.selectDevice("f00b:a00c");
  device = service.selected();
  EXPECT_EQ(device["reported"].toMap()["CAP_SIDETONE"], 85);
  EXPECT_EQ(device["eq"].toMap()["step"], 0.5);
  service.setAutoOff(1);
  service.setPreset(0);
  service.setEqualizer({0, 0, 0, 0, 0, 0, 0, 0, 0, 0.25});
  EXPECT_FALSE(service.busy());
  snapshot(QByteArray(logitech).replace("046d", "1234").replace("BATTERY_AVAILABLE", "BATTERY_CHARGING"));
  service.refresh();
  ASSERT_TRUE(idle(service));
  EXPECT_TRUE(service.selected()["charging"].toBool());
  EXPECT_TRUE(service.selected()["eq"].toMap().isEmpty());
  EXPECT_EQ(calls().count("-d "), 0);
}

TEST_F(HeadsetTest, ValidatedWritesRetainLastSuccessUntilDisconnect) {
  HeadsetService service(program);
  ASSERT_TRUE(idle(service));
  service.setSidetone(129);
  service.setAutoOff(-1);
  service.setPreset(5);
  service.setEqualizer({13, 0, 0, 0, 0});
  EXPECT_FALSE(service.busy());
  put("action",
      R"({"actions":[{"capability":"CAP_SIDETONE","device":"Logitech G PRO X 2 LIGHTSPEED","status":"success"}]})");
  service.setSidetone(64);
  service.setAutoOff(90);
  ASSERT_TRUE(idle(service));
  EXPECT_TRUE(service.error().isEmpty());
  EXPECT_EQ(calls().count("-d "), 1);
  EXPECT_TRUE(calls().contains("-d 046d:0af7 -s 64\n"));
  put("action",
      R"({"actions":[{"capability":"CAP_SIDETONE","device":"Logitech G PRO X 2 LIGHTSPEED","status":"error"}]})");
  service.setSidetone(0);
  ASSERT_TRUE(idle(service));
  EXPECT_FALSE(service.error().isEmpty());
  EXPECT_EQ(service.selected()["sent"].toMap()["CAP_SIDETONE"], 64);
  service.setAutoOff(0);
  ASSERT_TRUE(idle(service));
  service.setPreset(3);
  ASSERT_TRUE(idle(service));
  service.setEqualizer({-12, 0, 1, 2, 12});
  ASSERT_TRUE(idle(service));
  EXPECT_TRUE(calls().contains("-d 046d:0af7 -i 0\n"));
  EXPECT_TRUE(calls().contains("-d 046d:0af7 -p 3\n"));
  EXPECT_TRUE(calls().contains("-d 046d:0af7 -e -12,0,1,2,12\n"));
  for (const auto& data : {QByteArray(logitech).replace("BATTERY_AVAILABLE", "BATTERY_UNAVAILABLE"),
                           QByteArray(logitech).replace("CAP_BATTERY_STATUS", "CAP_LIGHTS"), QByteArray{}}) {
    snapshot(data);
    service.refresh();
    ASSERT_TRUE(idle(service));
    EXPECT_TRUE(service.devices().isEmpty());
    snapshot(logitech);
    service.refresh();
    ASSERT_TRUE(idle(service));
    EXPECT_TRUE(service.selected()["sent"].toMap().isEmpty());
  }
}

TEST_F(HeadsetTest, TransientBatteryFailureKeepsSelectionAndNeverWrites) {
  HeadsetService service(program);
  ASSERT_TRUE(idle(service));
  QSignalSpy changes(&service, &HeadsetService::devicesChanged);
  put("transient", "");
  service.refresh();
  ASSERT_TRUE(idle(service));
  EXPECT_EQ(changes.count(), 0);
  EXPECT_EQ(service.selected()["id"], "046d:0af7");
  EXPECT_EQ(calls().count('\n'), 3);
  EXPECT_FALSE(calls().contains("-d "));
}

TEST_F(HeadsetTest, UserChoiceDuringPollWaitsForDiscoveryAndStaysWithOriginalDevice) {
  HeadsetService service(program);
  ASSERT_TRUE(idle(service));
  QSignalSpy writes(&service, &HeadsetService::writingChanged);
  snapshot(QByteArray(logitech).replace("94", "93"));
  service.refresh();
  EXPECT_FALSE(service.writing());
  service.setPreset(2);
  EXPECT_TRUE(service.writing());
  EXPECT_EQ(writes.count(), 1);
  ASSERT_TRUE(idle(service));
  EXPECT_FALSE(service.writing());
  EXPECT_EQ(writes.count(), 2);
  EXPECT_EQ(calls().count("-d 046d:0af7 -p 2"), 1);

  snapshot(simulated);
  service.refresh();
  service.setSidetone(60);
  ASSERT_TRUE(idle(service));
  EXPECT_FALSE(service.writing());
  EXPECT_EQ(calls().count("-d "), 1);
  EXPECT_EQ(service.selected()["id"], "f00b:a00c");
}

TEST_F(HeadsetTest, MalformedAndTimedOutQueriesRetryOnce) {
  HeadsetService service(program, 250);
  ASSERT_TRUE(idle(service));
  put("status", "{");
  service.refresh();
  ASSERT_TRUE(idle(service));
  EXPECT_TRUE(service.devices().isEmpty());
  EXPECT_EQ(calls().count('\n'), 3);
  put("timeout", "");
  service.refresh();
  ASSERT_TRUE(idle(service));
  EXPECT_EQ(calls().count('\n'), 5);
  EXPECT_TRUE(service.devices().isEmpty());
}
}  // namespace
