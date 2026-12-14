#include "ClipboardHistory.h"

#include <QBuffer>
#include <QImage>

#include <gtest/gtest.h>

namespace {
constexpr auto kText = "text/plain;charset=utf-8";
constexpr auto kFiles = "x-special/gnome-copied-files";
constexpr auto kUris = "text/uri-list";

QString title(const ClipboardHistory& history, qsizetype row = 0) {
  return history.results().at(row).toMap().value(QStringLiteral("title")).toString();
}
}  // namespace

TEST(ClipboardTransport, RejectsMixedSensitiveOfferBeforeChoosingMime) {
  EXPECT_EQ(ClipboardTransport::preferredMime({kText, "x-kde-passwordManagerHint", "image/png"}), QByteArray());
  EXPECT_EQ(ClipboardTransport::preferredMime({kText, "image/png"}), QByteArray("image/png"));
  EXPECT_EQ(ClipboardTransport::preferredMime({kText, kUris, kFiles}), QByteArray(kFiles));
  EXPECT_EQ(ClipboardTransport::preferredMime({"text/html"}), QByteArray());
  EXPECT_EQ(ClipboardTransport::preferredMime({"text/plain; charset=UTF-8", "text/plain"}),
            QByteArray("text/plain; charset=UTF-8"));
}

TEST(ClipboardHistory, PreservesTextAndImageBytesInRecallFormats) {
  const QByteArray text("  UTF-8: café\n");
  const auto text_formats = ClipboardHistory::formats(ClipboardHistory::normalize("text/plain; charset=UTF-8", text));
  ASSERT_EQ(text_formats.size(), 3);
  for (const auto& [mime, bytes] : text_formats) {
    EXPECT_EQ(bytes, text);
  }
  for (const auto* mime : {"image/png", "image/jpeg", "image/webp"}) {
    const QByteArray image("original\0bytes", 14);
    const auto image_formats = ClipboardHistory::formats(ClipboardHistory::normalize(mime, image));
    EXPECT_EQ(image_formats, (ClipboardFormats{{mime, image}}));
  }
}

TEST(ClipboardHistory, RecallsLocalUnicodeFileReferencesAsCopies) {
  const QByteArray uri("file:///tmp/Caf%C3%A9%20Notes.txt");
  const auto file = ClipboardHistory::normalize(kFiles, "cut\n" + uri + "\nfile://remote/tmp/notes");
  EXPECT_EQ(file, ClipboardHistory::normalize(kUris, "#comment\r\n" + uri + "\r\n"));
  const auto formats = ClipboardHistory::formats(file);
  ASSERT_EQ(formats.size(), 2);
  EXPECT_EQ(formats.front(), (QPair<QByteArray, QByteArray>{kUris, uri + "\r\n"}));
  EXPECT_EQ(formats.back(), (QPair<QByteArray, QByteArray>{kFiles, "copy\n" + uri}));
}

TEST(ClipboardHistory, PromotesDuplicatesAndSearchesCompleteUnicodeTextAndFileNames) {
  ClipboardHistory history;
  history.capture(kText, QByteArray(500, 'a') + "Zürich", 1, 1700);
  history.capture(kUris, "file://localhost/tmp/Caf%C3%A9.txt/", 2, 1700);
  history.capture("UTF8_STRING", QByteArray(500, 'a') + "Zürich", 3, 1700);
  history.capture(kText, "Older slow offer", 0, 1700);
  ASSERT_EQ(history.count(), 3);
  EXPECT_EQ(title(history).front(), QChar('a'));
  EXPECT_EQ(title(history, 2), QStringLiteral("Older slow offer"));
  history.setQuery(QStringLiteral("ZÜRICH"));
  ASSERT_EQ(history.results().size(), 1);
  EXPECT_EQ(title(history).front(), QChar('a'));
  history.setQuery(QStringLiteral("CAFÉ"));
  ASSERT_EQ(history.results().size(), 1);
  EXPECT_EQ(title(history), QStringLiteral("Café.txt"));
  history.setQuery(QStringLiteral("/tmp/"));
  EXPECT_TRUE(history.results().isEmpty());
}

TEST(ClipboardHistory, EvictsOldEntriesAtCountLimit) {
  ClipboardHistory history;
  for (int number = 0; number <= 100; ++number) {
    history.capture(kText, QByteArray::number(number), number, 1700);
  }
  ASSERT_EQ(history.count(), 100);
  EXPECT_EQ(title(history), QStringLiteral("100"));
  EXPECT_EQ(title(history, 99), QStringLiteral("1"));
}

TEST(ClipboardHistory, EnforcesEntryAndTotalByteLimits) {
  ClipboardHistory history;
  constexpr auto limit = ClipboardTransport::kEntryLimit;
  history.capture("image/png", QByteArray(limit + 1, 'x'), 1, 1700);
  history.capture(kText, {}, 2, 1700);
  history.capture(kText, QByteArray(1, '\xff'), 3, 1700);
  EXPECT_EQ(history.count(), 0);
  for (const char fill : {'a', 'b', 'c', 'd'}) {
    history.capture("image/png", QByteArray(limit, fill), fill, 1700);
  }
  ASSERT_EQ(history.count(), 4);
  history.capture(kText, "new", 200, 1700);
  ASSERT_EQ(history.count(), 4);
  EXPECT_EQ(title(history), QStringLiteral("new"));
}

TEST(ClipboardHistory, ShowsOriginalImageDimensionsAndOfferTime) {
  ClipboardHistory history;
  QImage image(990, 339, QImage::Format_ARGB32);
  image.fill(Qt::transparent);
  QByteArray png;
  QBuffer buffer(&png);
  ASSERT_TRUE(buffer.open(QIODevice::WriteOnly));
  ASSERT_TRUE(image.save(&buffer, "PNG"));

  constexpr qint64 accepted_at_ms = 1'795'000'000'123;
  history.capture("image/png", png, 1, accepted_at_ms);
  ASSERT_EQ(history.count(), 1);
  EXPECT_EQ(title(history), QStringLiteral("Image"));
  const auto row = history.results().front().toMap();
  EXPECT_EQ(row.value(QStringLiteral("subtitle")).toString(), QStringLiteral("990 × 339 · PNG"));
  EXPECT_EQ(row.value(QStringLiteral("lastUsedAtMs")).toLongLong(), accepted_at_ms);
}

TEST(ClipboardHistory, ShowsClipboardFormatWhenDimensionsAreUnavailable) {
  ClipboardHistory history;
  history.capture("image/png", "unknown dimensions", 1, 1000);
  history.capture("image/jpeg", "unknown dimensions", 2, 1001);
  history.capture("image/webp", "unknown dimensions", 3, 1002);

  const auto rows = history.results();
  ASSERT_EQ(rows.size(), 3);
  EXPECT_EQ(rows.at(0).toMap().value(QStringLiteral("subtitle")).toString(), QStringLiteral("WebP"));
  EXPECT_EQ(rows.at(1).toMap().value(QStringLiteral("subtitle")).toString(), QStringLiteral("JPEG"));
  EXPECT_EQ(rows.at(2).toMap().value(QStringLiteral("subtitle")).toString(), QStringLiteral("PNG"));
}

TEST(ClipboardHistory, KeepsNewerDuplicateTimestampAndIdAcrossOutOfOrderTransfers) {
  ClipboardHistory history;
  constexpr qint64 accepted_at_ms = 1'795'000'000'123;
  history.capture(kText, "same text", 1, accepted_at_ms);
  const auto first = history.results().front().toMap();
  EXPECT_EQ(first.value(QStringLiteral("lastUsedAtMs")).toLongLong(), accepted_at_ms);

  history.capture(kText, "same text", 4, accepted_at_ms + 3);
  history.capture(kUris, "file:///tmp/notes.txt", 3, accepted_at_ms + 2);
  history.capture("UTF8_STRING", "same text", 2, accepted_at_ms + 1);

  const auto rows = history.results();
  ASSERT_EQ(rows.size(), 2);
  const auto text = rows.at(0).toMap();
  EXPECT_EQ(text.value(QStringLiteral("entryId")), first.value(QStringLiteral("entryId")));
  EXPECT_EQ(text.value(QStringLiteral("lastUsedAtMs")).toLongLong(), accepted_at_ms + 3);
  const auto files = rows.at(1).toMap();
  EXPECT_TRUE(files.value(QStringLiteral("files")).toBool());
  EXPECT_EQ(files.value(QStringLiteral("lastUsedAtMs")).toLongLong(), accepted_at_ms + 2);
}
