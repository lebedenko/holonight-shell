#pragma once

#include <QProcess>
#include <QQmlEngine>
#include <QTimer>
#include <QVariantMap>

class HeadsetService : public QObject {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON
  Q_PROPERTY(QVariantList devices READ devices NOTIFY devicesChanged)
  Q_PROPERTY(QVariantMap selected READ selected NOTIFY devicesChanged)
  Q_PROPERTY(bool writing READ writing NOTIFY writingChanged)
  Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
  Q_PROPERTY(QString error READ error NOTIFY devicesChanged)

 public:
  explicit HeadsetService(QObject* parent = nullptr);
  explicit HeadsetService(QString executable, int timeout_ms = 5000, QObject* parent = nullptr);
  ~HeadsetService() override;

  QVariantList devices() const { return devices_; }
  QVariantMap selected() const;
  bool writing() const { return !pending_capability_.isEmpty(); }
  bool busy() const { return busy_; }
  QString error() const { return error_; }
  Q_INVOKABLE void refresh();
  Q_INVOKABLE void selectDevice(const QString& id);
  Q_INVOKABLE void setSidetone(int level);
  Q_INVOKABLE void setAutoOff(int minutes);
  Q_INVOKABLE void setPreset(int index);
  Q_INVOKABLE void setEqualizer(const QVariantList& bands);

 Q_SIGNALS:
  void devicesChanged();
  void busyChanged();
  void writingChanged();

 private:
  void write(const QString& capability, const QString& option, const QVariant& value, const QString& argument);
  void run(QStringList arguments);
  void finish(bool success);
  void updateDevices(const QVariantList& records);

  QString executable_;
  QProcess process_;
  QTimer poll_;
  QTimer deadline_;
  QVariantList devices_;
  QString selected_id_;
  QHash<QString, QVariantMap> sent_;
  QString pending_capability_;
  QVariant pending_value_;
  QStringList queued_arguments_;
  QString error_;
  bool busy_ = false;
  bool retry_ = false;
};
