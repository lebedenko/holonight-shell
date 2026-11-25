#pragma once

#include <QObject>
#include <QStringList>
#include <QUrl>
#include <QtQml/qqml.h>

#include <functional>
#include <memory>

class QQmlEngine;

class OverviewThumbnails final : public QObject {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON
  Q_PROPERTY(bool active READ active NOTIFY activeChanged)
  Q_PROPERTY(quint32 revision READ revision NOTIFY framesChanged)

 public:
  enum class Backend { Unsupported, Hyprland, Sway };
  using ResolveIdentifier = std::function<QString(const QString&)>;

  explicit OverviewThumbnails(QObject* parent = nullptr);
  ~OverviewThumbnails() override;
  void start(Backend backend, ResolveIdentifier resolve);
  void stop();
  void decorateEngine(QQmlEngine& engine);
  [[nodiscard]] bool active() const;
  [[nodiscard]] quint32 revision() const { return revision_; }
  Q_INVOKABLE void setWindows(const QStringList& ids);
  Q_INVOKABLE QUrl frameUrl(const QString& id, quint32 revision) const;

 signals:
  void activeChanged();
  void framesChanged();

 private:
  class Frames;
  class Connection;
  std::shared_ptr<Frames> frames_;
  std::unique_ptr<Connection> connection_;
  quint32 revision_{0};
  void notifyFrames();
};
