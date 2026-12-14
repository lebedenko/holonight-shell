#pragma once

#include "ClipboardTransport.h"

#include <QQmlEngine>
#include <QVariantList>

class ClipboardHistory : public QObject {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON
  Q_PROPERTY(bool available READ available NOTIFY availableChanged)
  Q_PROPERTY(int count READ count NOTIFY historyChanged)
  Q_PROPERTY(QVariantList results READ results NOTIFY resultsChanged)
  Q_PROPERTY(QString query READ query WRITE setQuery NOTIFY resultsChanged)

 public:
  explicit ClipboardHistory(QObject* parent = nullptr);
  ~ClipboardHistory() override;

  void start();
  void decorateEngine(QQmlEngine& engine);
  [[nodiscard]] bool available() const;
  [[nodiscard]] int count() const { return static_cast<int>(entries_.size()); }
  [[nodiscard]] QVariantList results() const { return results_; }
  [[nodiscard]] QString query() const { return query_; }
  void setQuery(const QString& query);
  Q_INVOKABLE bool recall(const QString& entry_id);

  struct Payload {
    QByteArray mime;
    QByteArray bytes;
    bool operator==(const Payload&) const = default;
  };

  static Payload normalize(const QByteArray& mime, const QByteArray& bytes);
  static ClipboardFormats formats(const Payload& payload);
  void capture(const QByteArray& mime, const QByteArray& bytes, quint64 sequence, qint64 accepted_at_ms);

 Q_SIGNALS:
  void availableChanged();
  void historyChanged();
  void resultsChanged();

 private:
  Q_DISABLE_COPY_MOVE(ClipboardHistory)

  struct ThumbnailStore;
  class ThumbnailProvider;
  struct Entry {
    QString id;
    Payload payload;
    QString title;
    QString subtitle;
    quint64 sequence = 0;
    qint64 last_used_at_ms = 0;
  };

  void promote(Entry entry);
  void rebuildResults();

  ClipboardTransport transport_;
  std::shared_ptr<ThumbnailStore> thumbnails_;
  QList<Entry> entries_;
  qsizetype bytes_ = 0;
  QString query_;
  QVariantList results_;
};
