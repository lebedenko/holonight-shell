#pragma once

#include <QByteArray>
#include <QList>
#include <QObject>

#include <memory>

using ClipboardFormats = QList<QPair<QByteArray, QByteArray>>;

class ClipboardTransport : public QObject {
  Q_OBJECT

 public:
  static constexpr qsizetype kEntryLimit = 32 * 1024 * 1024;

  explicit ClipboardTransport(QObject* parent = nullptr);
  ~ClipboardTransport() override;

  void start();
  [[nodiscard]] bool available() const;
  quint64 nextSequence() { return ++sequence_; }
  bool publish(const ClipboardFormats& formats);
  static QByteArray preferredMime(const QList<QByteArray>& offered);

 Q_SIGNALS:
  void availableChanged();
  void received(const QByteArray& mime, const QByteArray& bytes, quint64 sequence, qint64 accepted_at_ms);

 private:
  Q_DISABLE_COPY_MOVE(ClipboardTransport)

  quint64 sequence_ = 0;
  class Connection;
  std::unique_ptr<Connection> connection_;
};
