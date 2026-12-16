#include "ResourceMonitorService.h"

#include <QSemaphore>
#include <QSignalSpy>
#include <QTest>

#include <atomic>
#include <gtest/gtest.h>

TEST(ResourceMonitorService, CpuDeltasExcludeGuestAndHandleResets) {
  const auto baseline = ResourceMonitorService::parseCpu("cpu 10 0 5 80 5 0 0 0 10 0\n");
  const auto current = ResourceMonitorService::parseCpu("cpu 30 0 15 130 25 0 0 0 25 0\n");
  EXPECT_DOUBLE_EQ(ResourceMonitorService::cpuUsage(baseline[-1], current[-1]), 30);
  EXPECT_LT(ResourceMonitorService::cpuUsage(current[-1], baseline[-1]), 0);
  EXPECT_LT(ResourceMonitorService::cpuUsage(current[-1], current[-1]), 0);
  EXPECT_TRUE(ResourceMonitorService::parseCpu("cpu 10 0 bad 80\n").isEmpty());
}

TEST(ResourceMonitorService, MemoryAndSwapAreIndependent) {
  const auto metrics = ResourceMonitorService::parseMemory(
      "MemTotal: 4096 kB\nMemAvailable: 2048 kB\nSwapTotal: 512 kB\nSwapFree: invalid kB\n");
  EXPECT_EQ(metrics.value("memoryUsed").toLongLong(), 2048 * 1024);
  EXPECT_EQ(metrics.value("swapTotal").toLongLong(), 512 * 1024);
  EXPECT_EQ(metrics.value("swapUsed").toLongLong(), -1);
  const auto swap = ResourceMonitorService::parseMemory("SwapTotal: 512 kB\nSwapFree: 128 kB\n");
  EXPECT_EQ(swap.value("swapUsed").toLongLong(), 384 * 1024);
  EXPECT_EQ(swap.value("memoryUsed").toLongLong(), -1);
}

TEST(ResourceMonitorService, MountSelectionUsesLocalMountPointsInPreferenceOrder) {
  const auto rows = ResourceMonitorService::selectMounts(
      "1 0 8:1 / / rw - ext4 /dev/sda1 rw\n"
      "2 1 8:2 / /home rw - xfs /dev/sda2 rw\n"
      "3 1 8:3 / /mnt/media\\040disk rw - btrfs /dev/sda3 rw\n"
      "4 1 0:4 / /mnt/net rw - nfs remote rw\n"
      "5 1 8:4 / /home/test/Data rw - ext4 /dev/sda4 rw\n"
      "6 1 0:5 / /mnt/auto rw - autofs systemd rw\n"
      "7 1 0:6 / /mnt/fuse rw - fuse.sshfs remote rw\n"
      "8 1 0:7 / /proc rw - proc proc rw\n",
      "/home/test",
      {"~/Data", "/mnt/net", "/mnt/media disk", "/mnt/auto", "/mnt/fuse", "/proc", "/home", "/mnt/media disk",
       "/mnt/media disk/subdir", "relative"});
  ASSERT_EQ(rows.size(), 4);
  EXPECT_EQ(rows[0].toMap().value("path").toString(), QStringLiteral("/"));
  EXPECT_EQ(rows[1].toMap().value("label").toString(), QStringLiteral("Home"));
  EXPECT_EQ(rows[2].toMap().value("path").toString(), QStringLiteral("/home/test/Data"));
  EXPECT_EQ(rows[3].toMap().value("label").toString(), QStringLiteral("media disk"));
}

TEST(ResourceMonitorService, ConsumersShareSamplesAndReopenWithGapAndFreshBaseline) {
  QByteArray cpu = "cpu 10 0 0 90\ncpu10 10 0 0 90\ncpu2 10 0 0 90\n";
  ResourceMonitorService service([&](const QString& path) { return path == "/proc/stat" ? cpu : QByteArray{}; },
                                 [] { return QVariantList{}; });
  QSignalSpy samples(&service, &ResourceMonitorService::sampled);
  QObject first;
  auto second = std::make_unique<QObject>();
  service.setConsumerActive(&first, true);
  service.setConsumerActive(second.get(), true);
  ASSERT_EQ(samples.count(), 1);
  service.setConsumerActive(&first, false);
  cpu = "cpu 30 0 0 170\ncpu2 30 0 0 170\ncpu4 10 0 0 90\n";
  ASSERT_TRUE(samples.wait(2000));
  const auto cores = service.current().value("cores").toList();
  ASSERT_EQ(cores.size(), 2);
  EXPECT_EQ(cores[0].toMap().value("id").toInt(), 2);
  EXPECT_DOUBLE_EQ(cores[0].toMap().value("usage").toDouble(), 20);
  EXPECT_EQ(cores[1].toMap().value("id").toInt(), 4);
  EXPECT_LT(cores[1].toMap().value("usage").toDouble(), 0);
  second.reset();
  EXPECT_FALSE(samples.wait(1100));
  service.setConsumerActive(&first, true);
  EXPECT_EQ(samples.count(), 3);
  EXPECT_TRUE(service.history().back().toMap().value("gap").toBool());
  EXPECT_LT(service.current().value("cpu").toDouble(), 0);
}

TEST(ResourceMonitorService, ReopenQueuesFreshStorageAfterStaleWorker) {
  QSemaphore started;
  QSemaphore release;
  std::atomic<int> calls{0};
  ResourceMonitorService service([](const QString&) { return QByteArray{}; },
                                 [&] {
                                   const int call = ++calls;
                                   started.release();
                                   if (call == 1) {
                                     release.tryAcquire(1, 3000);
                                   }
                                   return QVariantList{call};
                                 });
  QSignalSpy storage(&service, &ResourceMonitorService::storageChanged);
  QObject drawer;
  service.setConsumerActive(&drawer, true);
  EXPECT_TRUE(started.tryAcquire(1, 2000));
  service.setConsumerActive(&drawer, false);
  service.setConsumerActive(&drawer, true);
  EXPECT_EQ(calls.load(), 1);
  release.release();
  ASSERT_TRUE(storage.wait(3000));
  EXPECT_EQ(storage.count(), 1);
  EXPECT_EQ(service.storage(), QVariantList{2});
}
