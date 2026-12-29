#pragma once
#include <QAbstractListModel>
#include <QHash>
#include <QQmlEngine>
#include <QSet>
#include <QVariantMap>

#include <StorageController.h>
#include <cstdint>

class ApplicationLaunchService;

class StorageService : public QAbstractListModel {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON
  Q_PROPERTY(int count READ count NOTIFY changed)
  Q_PROPERTY(bool available READ available NOTIFY changed)
  Q_PROPERTY(int deviceCount READ deviceCount NOTIFY changed)
  Q_PROPERTY(QStringList driveIds READ driveIds NOTIFY changed)
  Q_PROPERTY(bool hasMounted READ hasMounted NOTIFY changed)
  Q_PROPERTY(QString errorMessage READ errorMessage NOTIFY changed)
 public:
  void setApplicationLaunchService(ApplicationLaunchService* service) { application_launch_service_ = service; }
  explicit StorageService(QObject* parent = nullptr);
  explicit StorageService(HoloNight::System::StorageController* controller, QObject* parent = nullptr);
  enum class Role : uint16_t {
    TargetId = Qt::UserRole + 1,
    DriveId,
    Name,
    DriveName,
    State,
    Mounted,
    Busy,
    CanMount,
    CanUnmount,
    CanEject,
    CanPowerOff,
    UsedBytes,
    TotalBytes,
    FreeBytes,
    OperationText,
    ErrorText,
  };
  [[nodiscard]] int rowCount(const QModelIndex& parent = {}) const override;
  [[nodiscard]] QVariant data(const QModelIndex& index, int role) const override;
  [[nodiscard]] QHash<int, QByteArray> roleNames() const override;
  [[nodiscard]] int count() const { return static_cast<int>(rows_.size()); }
  [[nodiscard]] bool available() const { return controller_->available(); }
  [[nodiscard]] int deviceCount() const { return static_cast<int>(driveIds().size()); }
  [[nodiscard]] QStringList driveIds() const;
  Q_INVOKABLE [[nodiscard]] QVariantList driveVolumes(const QString& driveId) const;
  [[nodiscard]] bool hasMounted() const;
  [[nodiscard]] QString errorMessage() const { return error_message_; }
  Q_INVOKABLE [[nodiscard]] QString driveLabel(const QString& targetId) const;
  Q_INVOKABLE [[nodiscard]] QStringList statusIconCandidates() const;
  Q_INVOKABLE [[nodiscard]] QStringList driveIconCandidates(const QString& driveId) const;
  Q_INVOKABLE [[nodiscard]] QString statusIconName() const;
  Q_INVOKABLE [[nodiscard]] QString driveIconName(const QString& driveId) const;
  Q_INVOKABLE [[nodiscard]] QString driveSubtitle(const QString& driveId) const;
  Q_INVOKABLE [[nodiscard]] QString driveCapacityText(const QString& driveId) const;
  Q_INVOKABLE [[nodiscard]] QString driveOperationText(const QString& driveId) const;
  Q_INVOKABLE [[nodiscard]] QString driveErrorText(const QString& driveId) const;
  Q_INVOKABLE [[nodiscard]] bool driveCanEject(const QString& driveId) const;
  Q_INVOKABLE [[nodiscard]] bool driveCanPowerOff(const QString& driveId) const;
  Q_INVOKABLE void mount(const QString& targetId);
  Q_INVOKABLE void unmount(const QString& targetId);
  Q_INVOKABLE void eject(const QString& targetId);
  Q_INVOKABLE void powerOff(const QString& targetId);
  Q_INVOKABLE void retry(const QString& targetId);
  Q_INVOKABLE void openVolume(const QString& targetId);
 signals:
  void changed();

 private:
  enum class DeviceKind : std::uint8_t {
    Optical,
    Thumb,
    Sd,
    Mmc,
    CompactFlash,
    MemoryStick,
    SmartMedia,
    Flash,
    Floppy,
    Zip,
    Jaz,
    HardDisk,
    SolidState,
    Unknown
  };
  static DeviceKind classifyDevice(const HoloNight::System::StorageDrive& drive);
  struct ErrorEntry {
    HoloNight::System::StorageOperation operation = HoloNight::System::StorageOperation::Mount;
    QString message;
    quint64 generation = 0;
    bool retry_open = false;
  };
  void refresh();
  void appendOpticalDrives(QList<QVariantMap>& rows) const;
  bool visibleTarget(const QString& targetId, const char* capability) const;
  void beginOperation(const QString& targetId, HoloNight::System::StorageOperation operation);
  [[nodiscard]] QString operationTextFor(const QString& targetId) const;
  [[nodiscard]] QString errorTextFor(const QString& targetId) const;
  struct DriveNotification {
    QString label;
    QString icon;
    bool safe_to_remove = false;
  };
  struct PendingRemoval {
    DriveNotification drive;
    QStringList scope;
    QList<DriveNotification> disconnected;
  };
  void updateDriveNotifications();
  void checkDisconnectedDrives();
  void finishRemoval(const HoloNight::System::StorageResult& result);
  static void sendStorageNotification(const QString& summary, const DriveNotification& drive);
  HoloNight::System::StorageController* controller_;
  QList<QVariantMap> rows_;
  void launchFiles(const QString& path, const QString& target);
  QSet<QString> launching_files_;
  QString error_message_;
  QHash<QString, HoloNight::System::StorageOperation> in_flight_ops_;
  QHash<QString, PendingRemoval> pending_removals_;
  QHash<QString, ErrorEntry> last_errors_;
  QSet<QString> pending_open_after_mount_;
  QHash<QString, DriveNotification> known_drives_;
  bool discovery_complete_ = false;
  bool disconnect_check_queued_ = false;
  quint64 next_error_generation_ = 0;
  ApplicationLaunchService* application_launch_service_{nullptr};
};
