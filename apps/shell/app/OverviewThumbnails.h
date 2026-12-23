#pragma once

#include <QObject>
#include <QStringList>
#include <QUrl>
#include <QVariantMap>
#include <QtQml/qqml.h>

#include <cstdint>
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
  enum class Backend : std::uint8_t { Unsupported, Hyprland, ForeignIdentifier };
  using ResolveIdentifier = std::function<QString(const QString&)>;

  explicit OverviewThumbnails(QObject* parent = nullptr);
  Q_DISABLE_COPY_MOVE(OverviewThumbnails)
  ~OverviewThumbnails() override;
  void reconcile(Backend backend, ResolveIdentifier resolve);
  void stop();
  void decorateEngine(QQmlEngine& engine);
  [[nodiscard]] bool active() const;
  [[nodiscard]] quint32 revision() const { return revision_; }
  Q_INVOKABLE void setPreviewSizes(const QVariantMap& edges, const QString& inspected);
  Q_INVOKABLE void setWindows(const QStringList& ids);
  Q_INVOKABLE [[nodiscard]] QUrl frameUrl(const QString& window_id, quint32 revision) const;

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
