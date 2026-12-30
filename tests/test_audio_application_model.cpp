#include "AudioApplicationModel.h"

#include <QAbstractItemModelTester>
#include <QSignalSpy>

#include <gtest/gtest.h>
#include <utility>

using namespace HoloNight::System;

namespace {
class Backend : public AudioBackend {
 public:
  QList<QPair<uint32_t, int>> volumes;
  QList<QPair<uint32_t, bool>> mutes;
  void start() override {}
  void stop() override {}
  void startInputLevelMonitor() override {}
  void stopInputLevelMonitor() override {}
  void setDeviceVolume(uint32_t /*idx*/, int /*percent*/) override {}
  void setDeviceMuted(uint32_t /*idx*/, bool /*muted*/) override {}
  void setSourceVolume(uint32_t /*idx*/, int /*percent*/) override {}
  void setSourceMuted(uint32_t /*idx*/, bool /*muted*/) override {}
  void setDefaultOutput(uint32_t /*idx*/) override {}
  void setDefaultInput(uint32_t /*idx*/) override {}
  void setDefaultOutputByName(const QString& /*name*/) override {}
  void setDefaultInputByName(const QString& /*name*/) override {}
  void setStreamVolume(uint32_t streamId, int value) override { volumes.append({streamId, value}); }
  void setStreamMuted(uint32_t streamId, bool value) override { mutes.append({streamId, value}); }
  void moveStreamToDevice(uint32_t /*stream_idx*/, uint32_t /*device_idx*/) override {}
};

AudioStream stream(uint32_t streamId, QString name = "Teams") {
  AudioStream result;
  result.id = streamId;
  result.application = std::move(name);
  result.name = "Media title";
  result.volume = 30;
  return result;
}

QVariant value(AudioApplicationModel& model, int row, int role) { return model.data(model.index(row), role); }

TEST(AudioApplicationModel, TeamsNotificationsKeepMpvDiscoverableAndRowsStable) {
  AudioController controller(AudioController::SkipInit);
  AudioApplicationModel model(&controller);
  QAbstractItemModelTester tester(&model, QAbstractItemModelTester::FailureReportingMode::Fatal);
  for (uint32_t streamId = 1; streamId <= 4; ++streamId) {
    controller.onStreamAdded(stream(streamId));
  }
  EXPECT_EQ(model.rowCount(), 1);
  EXPECT_EQ(value(model, 0, AudioApplicationModel::Subtitle), "4 streams");
  QPersistentModelIndex teams(model.index(0));
  controller.onStreamAdded(stream(5, "mpv"));
  QPersistentModelIndex mpv(model.index(1));
  QSignalSpy inserted(&model, &QAbstractItemModel::rowsInserted);
  for (uint32_t streamId = 1; streamId <= 4; ++streamId) {
    controller.onStreamAdded(stream(streamId));
  }
  EXPECT_EQ(model.rowCount(), 2);
  EXPECT_EQ(inserted.count(), 0);
  EXPECT_TRUE(teams.isValid());
  EXPECT_TRUE(mpv.isValid());
  controller.onStreamRemovedByType(AudioStreamType::SinkInput, 5);
  EXPECT_EQ(model.rowCount(), 1);
  EXPECT_TRUE(teams.isValid());
  EXPECT_FALSE(mpv.isValid());
}

TEST(AudioApplicationModel, CollidingStreamIdsAreRemovedOnlyFromTheirOwnModel) {
  auto backend = std::make_unique<Backend>();
  auto* sender = backend.get();
  AudioController controller(std::move(backend));
  controller.start();
  AudioApplicationModel model(&controller);
  auto* playback = controller.playbackStreams();
  auto* recording = controller.recordingStreams();
  QSignalSpy removed(&model, &QAbstractItemModel::rowsRemoved);

  const auto player = stream(7, "mpv");
  auto recorder = stream(7, "Recorder");
  recorder.type = AudioStreamType::SourceOutput;
  for (const auto first : {player.type, recorder.type}) {
    removed.clear();
    emit sender->streamAdded(player);
    emit sender->streamAdded(recorder);
    ASSERT_EQ(playback->rowCount(), 1);
    ASSERT_EQ(recording->rowCount(), 1);
    ASSERT_EQ(model.rowCount(), 1);
    const QPersistentModelIndex playing(playback->index(0));
    const QPersistentModelIndex recordingIndex(recording->index(0));
    const QPersistentModelIndex application(model.index(0));

    emit sender->streamRemovedByType(first, player.id);
    if (first == player.type) {
      EXPECT_EQ(playback->rowCount(), 0);
      EXPECT_EQ(recording->rowCount(), 1);
      EXPECT_TRUE(recordingIndex.isValid());
      EXPECT_EQ(model.rowCount(), 0);
      EXPECT_EQ(removed.count(), 1);
      emit sender->streamRemovedByType(recorder.type, recorder.id);
    } else {
      EXPECT_EQ(recording->rowCount(), 0);
      EXPECT_EQ(playback->rowCount(), 1);
      EXPECT_TRUE(playing.isValid());
      EXPECT_EQ(model.rowCount(), 1);
      EXPECT_TRUE(application.isValid());
      EXPECT_EQ(value(model, 0, AudioApplicationModel::Application), "mpv");
      EXPECT_EQ(removed.count(), 0);
      emit sender->streamRemovedByType(player.type, player.id);
    }
    EXPECT_EQ(playback->rowCount(), 0);
    EXPECT_EQ(recording->rowCount(), 0);
    EXPECT_EQ(model.rowCount(), 0);
    EXPECT_FALSE(application.isValid());
    EXPECT_EQ(removed.count(), 1);
  }
}

TEST(AudioApplicationModel, IdentityPriorityTrimmingAndUnknownStreams) {
  AudioController controller(AudioController::SkipInit);
  AudioApplicationModel model(&controller);
  auto firstStream = stream(1, "");
  firstStream.application_id = " org.browser ";
  firstStream.process_binary = " browser ";
  controller.onStreamAdded(firstStream);
  firstStream.id = 2;
  firstStream.application_id = "org.browser";
  firstStream.application = "Browser";
  firstStream.icon_name = "browser-icon";
  controller.onStreamAdded(firstStream);
  EXPECT_EQ(model.rowCount(), 1);
  EXPECT_EQ(value(model, 0, AudioApplicationModel::ApplicationKey), "id:org.browser");
  EXPECT_EQ(value(model, 0, AudioApplicationModel::Application), "Browser");
  EXPECT_EQ(value(model, 0, AudioApplicationModel::IconName), "browser-icon");
  firstStream.id = 3;
  firstStream.application_id.clear();
  firstStream.process_binary = "org.browser";
  controller.onStreamAdded(firstStream);
  EXPECT_EQ(model.rowCount(), 2);
  EXPECT_EQ(value(model, 1, AudioApplicationModel::ApplicationKey), "binary:org.browser");
  controller.onStreamAdded(stream(4, ""));
  controller.onStreamAdded(stream(5, ""));
  EXPECT_EQ(model.rowCount(), 4);
  EXPECT_EQ(value(model, 2, AudioApplicationModel::Application), "Unknown application");
  firstStream.id = 6;
  firstStream.application.clear();
  firstStream.process_binary = "different";
  controller.onStreamAdded(firstStream);
  EXPECT_EQ(value(model, 4, AudioApplicationModel::Application), "different");
}

TEST(AudioApplicationModel, AggregatesFanOutAndInheritsOnlyExplicitSettingsOnce) {
  auto backend = std::make_unique<Backend>();
  auto* calls = backend.get();
  AudioController controller(std::move(backend));
  AudioApplicationModel model(&controller);
  auto firstStream = stream(1);
  firstStream.muted = true;
  controller.onStreamAdded(firstStream);
  firstStream.id = 2;
  firstStream.volume = 80;
  firstStream.muted = false;
  controller.onStreamAdded(firstStream);
  const auto key = value(model, 0, AudioApplicationModel::ApplicationKey).toString();
  EXPECT_EQ(value(model, 0, AudioApplicationModel::Volume), 80);
  EXPECT_FALSE(value(model, 0, AudioApplicationModel::Muted).toBool());
  model.setVolume(key, 150);
  EXPECT_EQ(calls->volumes, (QList<QPair<uint32_t, int>>{{1, 100}, {2, 100}}));
  EXPECT_TRUE(calls->mutes.isEmpty());
  // Commands display server results rather than optimistic values.
  EXPECT_EQ(value(model, 0, AudioApplicationModel::Volume), 80);
  firstStream.id = 3;
  controller.onStreamAdded(firstStream);
  EXPECT_EQ(calls->volumes.size(), 3);
  EXPECT_TRUE(calls->mutes.isEmpty());
  model.setMuted(key, true);
  EXPECT_EQ(calls->mutes.size(), 3);
  firstStream.id = 4;
  controller.onStreamAdded(firstStream);
  EXPECT_EQ(calls->volumes.back(), qMakePair(4U, 100));
  EXPECT_EQ(calls->mutes.back(), qMakePair(4U, true));
  const auto volume_count = calls->volumes.size();
  const auto mute_count = calls->mutes.size();
  // External changes and duplicate upserts never reapply commands.
  firstStream.volume = 12;
  firstStream.muted = true;
  controller.onStreamChanged(firstStream);
  controller.onStreamAdded(firstStream);
  EXPECT_EQ(calls->volumes.size(), volume_count);
  EXPECT_EQ(calls->mutes.size(), mute_count);
  firstStream.id = 5;
  controller.onStreamAdded(firstStream);
  EXPECT_EQ(calls->volumes.back(), qMakePair(5U, 100));
  EXPECT_EQ(calls->mutes.back(), qMakePair(5U, true));
  // All-muted is an aggregate of server state, even after an explicit mute command.
  for (uint32_t streamId = 1; streamId <= 5; ++streamId) {
    firstStream.id = streamId;
    controller.onStreamChanged(firstStream);
  }
  EXPECT_TRUE(value(model, 0, AudioApplicationModel::Muted).toBool());
  EXPECT_EQ(value(model, 0, AudioApplicationModel::Volume), 12);
  model.setVolume(key, -10);
  EXPECT_EQ(calls->volumes.back().second, 0);
  model.setMuted(key, false);
  EXPECT_FALSE(calls->mutes.back().second);
  controller.setAvailable(false);
  EXPECT_EQ(model.rowCount(), 0);
  model.setVolume(key, 50);
  const auto cleared_count = calls->volumes.size();
  controller.onStreamAdded(firstStream);
  EXPECT_EQ(calls->volumes.size(), cleared_count);
  EXPECT_EQ(value(model, 0, AudioApplicationModel::Subtitle), "Media title");
}

TEST(AudioApplicationModel, FinalRemovalForgetsSettingsAndIdentityChangesMoveMembership) {
  auto backend = std::make_unique<Backend>();
  auto* calls = backend.get();
  AudioController controller(std::move(backend));
  AudioApplicationModel model(&controller);
  controller.onStreamAdded(stream(1));
  model.setVolume("name:Teams", 55);
  auto firstStream = stream(1, "mpv");
  controller.onStreamChanged(firstStream);
  EXPECT_EQ(model.rowCount(), 1);
  EXPECT_EQ(value(model, 0, AudioApplicationModel::Application), "mpv");
  controller.onStreamAdded(stream(2));
  EXPECT_EQ(calls->volumes.size(), 1);
  controller.onStreamRemovedByType(AudioStreamType::SinkInput, 2);
  controller.onStreamAdded(stream(3));
  EXPECT_EQ(calls->volumes.size(), 1);
}
}  // namespace
