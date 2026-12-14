#include "ClipboardHistory.h"

#include <QBuffer>
#include <QDateTime>
#include <QImageReader>
#include <QMutex>
#include <QQuickImageProvider>
#include <QUrl>
#include <QUuid>

#include <algorithm>
#include <ranges>

namespace {
constexpr qsizetype kHistoryLimit = 128 * 1024 * 1024;
constexpr qsizetype kEntryCount = 100;
constexpr qsizetype kTitleLength = 160;
constexpr int kThumbnailSize = 96;
constexpr qint64 kImagePixelLimit = 32 * 1024 * 1024;
constexpr auto kGnomeFiles = "x-special/gnome-copied-files";
constexpr auto kUriList = "text/uri-list";
constexpr auto kText = "text/plain;charset=utf-8";

bool isText(const QByteArray& mime) {
  return mime == kText || mime == "text/plain; charset=utf-8" || mime == "utf8_string" || mime == "text/plain";
}

bool isImage(const QByteArray& mime) { return mime == "image/png" || mime == "image/jpeg" || mime == "image/webp"; }

auto uriLines(const QByteArray& bytes) {
  return QByteArrayView(bytes) | std::views::split('\n') | std::views::transform([](auto line) {
           return QByteArrayView(line.data(), static_cast<qsizetype>(line.size())).trimmed();
         });
}

QByteArray localUris(const QByteArray& bytes, bool gnome) {
  QByteArray uris;
  for (const auto line : uriLines(bytes)) {
    if (gnome) {
      if (line != "copy" && line != "cut") {
        return {};
      }
      gnome = false;
      continue;
    }
    if (line.empty() || line.startsWith('#')) {
      continue;
    }
    QUrl url = QUrl::fromEncoded(line, QUrl::StrictMode);
    const QString path = url.path();
    if (!url.isValid() || !url.isLocalFile() || (!url.host().isEmpty() && url.host() != QStringLiteral("localhost")) ||
        !url.userInfo().isEmpty() || url.port() != -1 || !path.startsWith('/') ||
        path.startsWith(QStringLiteral("//")) || url.hasQuery() || url.hasFragment() || path.contains(QChar::Null)) {
      continue;
    }
    url.setHost(QStringLiteral(""));
    uris += url.toEncoded() + "\r\n";
    if (uris.size() > ClipboardTransport::kEntryLimit) {
      return {};
    }
  }
  return uris;
}

QString fileName(QByteArrayView uri) {
  QString path = QUrl::fromEncoded(uri).path();
  while (path.size() > 1 && path.endsWith('/')) {
    path.chop(1);
  }
  return path == QStringLiteral("/") ? path : path.mid(path.lastIndexOf('/') + 1);
}

QString filePreview(const QByteArray& uris) {
  QString names;
  for (const auto line : uriLines(uris)) {
    if (!line.empty()) {
      if (!names.isEmpty()) {
        names += QStringLiteral(", ");
      }
      names += fileName(line);
      if (names.size() >= kTitleLength) {
        break;
      }
    }
  }
  return names.left(kTitleLength);
}

bool matchesFiles(const QByteArray& uris, const QString& query) {
  return std::ranges::any_of(uriLines(uris), [&query](QByteArrayView line) {
    return !line.empty() && fileName(line).contains(query, Qt::CaseInsensitive);
  });
}
}  // namespace

struct ClipboardHistory::ThumbnailStore {
  QMutex mutex;
  QHash<QString, Payload> images;
};

class ClipboardHistory::ThumbnailProvider : public QQuickImageProvider {
 public:
  explicit ThumbnailProvider(std::shared_ptr<ThumbnailStore> store)
      : QQuickImageProvider(QQuickImageProvider::Image, QQmlImageProviderBase::ForceAsynchronousImageLoading),
        store_(std::move(store)) {}

  QImage requestImage(const QString& entry_id, QSize* size, const QSize& /*requestedSize*/) override {
    Payload payload;
    {
      const QMutexLocker lock(&store_->mutex);
      payload = store_->images.value(entry_id);
    }
    QBuffer buffer(&payload.bytes);
    buffer.open(QIODevice::ReadOnly);
    QImageReader reader(&buffer, payload.mime.mid(6));
    const QSize original = reader.size();
    if (!original.isValid() || static_cast<qint64>(original.width()) * original.height() > kImagePixelLimit) {
      return {};
    }
    reader.setScaledSize(original.scaled(kThumbnailSize, kThumbnailSize, Qt::KeepAspectRatio));
    const QImage image = reader.read();
    if (size != nullptr) {
      *size = image.size();
    }
    return image;
  }

 private:
  const std::shared_ptr<ThumbnailStore> store_;
};

ClipboardHistory::ClipboardHistory(QObject* parent) : QObject(parent), thumbnails_(std::make_shared<ThumbnailStore>()) {
  connect(&transport_, &ClipboardTransport::availableChanged, this, &ClipboardHistory::availableChanged);
  connect(&transport_, &ClipboardTransport::received, this, &ClipboardHistory::capture);
}

ClipboardHistory::~ClipboardHistory() {
  const QMutexLocker lock(&thumbnails_->mutex);
  thumbnails_->images.clear();
}

void ClipboardHistory::start() { transport_.start(); }

void ClipboardHistory::decorateEngine(QQmlEngine& engine) {
  engine.addImageProvider(QStringLiteral("clipboard"), new ThumbnailProvider(thumbnails_));
}

bool ClipboardHistory::available() const { return transport_.available(); }

ClipboardHistory::Payload ClipboardHistory::normalize(const QByteArray& offered_mime, const QByteArray& bytes) {
  if (bytes.isEmpty() || bytes.size() > ClipboardTransport::kEntryLimit) {
    return {};
  }
  const QByteArray mime = offered_mime.toLower();
  if (mime == kGnomeFiles || mime == kUriList) {
    const QByteArray uris = localUris(bytes, mime == kGnomeFiles);
    return uris.isEmpty() ? Payload{} : Payload{.mime = kUriList, .bytes = uris};
  }
  if (isText(mime)) {
    return bytes.isValidUtf8() ? Payload{.mime = kText, .bytes = bytes} : Payload{};
  }
  return isImage(mime) ? Payload{.mime = mime, .bytes = bytes} : Payload{};
}

ClipboardFormats ClipboardHistory::formats(const Payload& payload) {
  if (payload.mime == kUriList) {
    QByteArray lines = payload.bytes;
    lines.replace("\r\n", "\n");
    lines.chop(1);
    return {{kUriList, payload.bytes}, {kGnomeFiles, "copy\n" + lines}};
  }
  if (payload.mime == kText) {
    return {{kText, payload.bytes}, {"UTF8_STRING", payload.bytes}, {"text/plain", payload.bytes}};
  }
  return {{payload.mime, payload.bytes}};
}

void ClipboardHistory::capture(const QByteArray& mime, const QByteArray& bytes, quint64 sequence,
                               qint64 accepted_at_ms) {
  auto payload = normalize(mime, bytes);
  if (payload.bytes.isEmpty()) {
    return;
  }
  auto duplicate = std::ranges::find(entries_, payload, &Entry::payload);
  if (duplicate != entries_.end()) {
    if (sequence > duplicate->sequence) {
      Entry entry = *duplicate;
      entry.sequence = sequence;
      entry.last_used_at_ms = accepted_at_ms;
      promote(std::move(entry));
    }
    return;
  }

  Entry entry{.id = QUuid::createUuid().toString(QUuid::Id128),
              .payload = std::move(payload),
              .sequence = sequence,
              .last_used_at_ms = accepted_at_ms};
  if (isImage(entry.payload.mime)) {
    entry.title = tr("Image");
    const QByteArray format = entry.payload.mime.mid(6);
    const QString format_name = format == "webp" ? QStringLiteral("WebP") : QString::fromLatin1(format.toUpper());
    QBuffer buffer(&entry.payload.bytes);
    buffer.open(QIODevice::ReadOnly);
    const QSize size = QImageReader(&buffer, format).size();
    entry.subtitle =
        size.isEmpty() ? format_name : tr("%1 × %2 · %3").arg(size.width()).arg(size.height()).arg(format_name);
  } else if (entry.payload.mime == kUriList) {
    entry.title = filePreview(entry.payload.bytes);
    entry.subtitle = tr("Files");
  } else {
    entry.title = QString::fromUtf8(
                      QByteArrayView(entry.payload.bytes).first(std::min(entry.payload.bytes.size(), kTitleLength * 4)))
                      .simplified()
                      .left(kTitleLength);
    if (entry.title.isEmpty()) {
      entry.title = tr("Whitespace");
    }
    entry.subtitle = tr("Text");
  }
  promote(std::move(entry));
}

bool ClipboardHistory::recall(const QString& entry_id) {
  const auto found = std::ranges::find(entries_, entry_id, &Entry::id);
  if (found == entries_.end() || !transport_.publish(formats(found->payload))) {
    return false;
  }
  Entry entry = *found;
  entry.sequence = transport_.nextSequence();
  entry.last_used_at_ms = QDateTime::currentMSecsSinceEpoch();
  promote(std::move(entry));
  return true;
}

void ClipboardHistory::promote(Entry entry) {
  const auto existing = std::ranges::find(entries_, entry.id, &Entry::id);
  if (existing != entries_.end()) {
    bytes_ -= existing->payload.bytes.size();
    entries_.erase(existing);
  }

  const auto position = std::ranges::lower_bound(entries_, entry.sequence, std::greater{}, &Entry::sequence);
  bytes_ += entry.payload.bytes.size();
  {
    const QMutexLocker lock(&thumbnails_->mutex);
    if (isImage(entry.payload.mime)) {
      thumbnails_->images.insert(entry.id, entry.payload);
    }
    entries_.insert(position, std::move(entry));
    while (bytes_ > kHistoryLimit || entries_.size() > kEntryCount) {
      bytes_ -= entries_.back().payload.bytes.size();
      thumbnails_->images.remove(entries_.back().id);
      entries_.removeLast();
    }
  }
  rebuildResults();
  Q_EMIT historyChanged();
}

void ClipboardHistory::setQuery(const QString& query) {
  if (query_ != query) {
    query_ = query;
    rebuildResults();
  }
}

void ClipboardHistory::rebuildResults() {
  results_.clear();
  for (const auto& entry : entries_) {
    const auto& [mime, bytes] = entry.payload;
    const bool matches = query_.isEmpty() || (mime == kUriList && matchesFiles(bytes, query_)) ||
                         (mime == kText && QString::fromUtf8(bytes).contains(query_, Qt::CaseInsensitive));
    if (matches) {
      results_.append(QVariantMap{{QStringLiteral("entryId"), entry.id},
                                  {QStringLiteral("title"), entry.title},
                                  {QStringLiteral("subtitle"), entry.subtitle},
                                  {QStringLiteral("lastUsedAtMs"), entry.last_used_at_ms},
                                  {QStringLiteral("image"), isImage(mime)},
                                  {QStringLiteral("files"), mime == kUriList}});
    }
  }
  Q_EMIT resultsChanged();
}
