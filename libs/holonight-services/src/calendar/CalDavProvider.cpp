#include "CalDavProvider.h"

#include "ICalParser.h"

#include <QCryptographicHash>
#include <QDomDocument>
#include <QLoggingCategory>
#include <QNetworkRequest>
#include <QUrl>
#include <QXmlStreamReader>

Q_LOGGING_CATEGORY(lcCalDav, "holonight.calendar.caldav")

namespace {

const QString kDavNs = QStringLiteral("DAV:");
const QString kCalDavNs = QStringLiteral("urn:ietf:params:xml:ns:caldav");

QDomElement child(const QDomElement& parent, const QString& name, const QString& ns = kDavNs) {
  for (auto item = parent.firstChildElement(); !item.isNull(); item = item.nextSiblingElement()) {
    if (item.localName() == name && item.namespaceURI() == ns) return item;
  }
  return {};
}

QDomElement property(const QDomElement& response, const QString& name, const QString& ns = kDavNs) {
  for (auto item = response.firstChildElement(); !item.isNull(); item = item.nextSiblingElement()) {
    if (item.localName() != "propstat" || item.namespaceURI() != kDavNs) continue;
    const auto status = child(item, "status").text();
    if (!status.isEmpty() && !status.contains(" 200 ")) continue;
    const auto prop = child(child(item, "prop"), name, ns);
    if (!prop.isNull()) return prop;
  }
  return {};
}

bool sameOrigin(const QUrl& server, const QUrl& target) {
  return target.isValid() && target.userInfo().isEmpty() && target.host() == server.host() &&
         target.scheme() == server.scheme() &&
         target.port(server.scheme() == "https" ? 443 : 80) == server.port(server.scheme() == "https" ? 443 : 80);
}

// Extracts VCALENDAR text blocks from a REPORT multistatus response.
std::optional<QStringList> parseCalendarData(const QByteArray& xml) {
  QXmlStreamReader reader(xml);
  QStringList result;
  if (!reader.readNextStartElement() || reader.name() != u"multistatus" || reader.namespaceUri() != kDavNs)
    return std::nullopt;

  while (!reader.atEnd()) {
    reader.readNext();
    if (reader.isStartElement() && reader.namespaceUri() == kCalDavNs &&
        reader.name() == QLatin1String("calendar-data")) {
      result << reader.readElementText();
    } else if (reader.isStartElement() && reader.namespaceUri() == kDavNs && reader.name() == u"status" &&
               !reader.readElementText().contains(" 200 ")) {
      return std::nullopt;
    }
  }
  if (reader.hasError()) return std::nullopt;
  return result;
}

QString buildPropfindBody() {
  return QStringLiteral(
      "<?xml version=\"1.0\" encoding=\"UTF-8\"?>"
      "<D:propfind xmlns:D=\"DAV:\" xmlns:C=\"urn:ietf:params:xml:ns:caldav\">"
      "  <D:prop><D:current-user-principal/><C:calendar-home-set/><D:resourcetype/><D:displayname/><A:calendar-color "
      "xmlns:A=\"http://apple.com/ns/ical/\"/></D:prop>"
      "</D:propfind>");
}

QString buildReportBody(const QDateTime& start, const QDateTime& end) {
  const QString start_str = start.toUTC().toString(QStringLiteral("yyyyMMddTHHmmssZ"));
  const QString end_str = end.toUTC().toString(QStringLiteral("yyyyMMddTHHmmssZ"));
  return QStringLiteral(
             "<?xml version=\"1.0\" encoding=\"UTF-8\"?>"
             "<C:calendar-query xmlns:D=\"DAV:\" xmlns:C=\"urn:ietf:params:xml:ns:caldav\">"
             "  <D:prop><D:getetag/><C:calendar-data/></D:prop>"
             "  <C:filter>"
             "    <C:comp-filter name=\"VCALENDAR\">"
             "      <C:comp-filter name=\"VEVENT\">"
             "        <C:time-range start=\"%1\" end=\"%2\"/>"
             "      </C:comp-filter>"
             "    </C:comp-filter>"
             "  </C:filter>"
             "</C:calendar-query>")
      .arg(start_str, end_str);
}

SyncError makeConnectError(const QString& account, const QString& detail) {
  return {.kind = SyncError::Kind::CredentialError, .message = QStringLiteral("CalDAV %1: %2").arg(account, detail)};
}

}  // namespace

CalDavProvider::CalDavProvider(HoloNight::ShellConfig::CalendarCaldavAccountConfig config,
                               const LibsecretCredentialStorage* credentials)
    : config_(std::move(config)), credentials_(credentials), http_client_(config_.account_name) {}

QString CalDavProvider::basicAuthHeader(const QString& username, const QString& password) {
  const QByteArray credentials = (username + QLatin1Char(':') + password).toUtf8().toBase64();
  return QStringLiteral("Basic ") + QString::fromLatin1(credentials);
}

std::expected<QList<CalDavProvider::Collection>, SyncError> CalDavProvider::discover(const QString& password) const {
  const QUrl server(config_.url);
  const auto invalid = std::unexpected(SyncError{SyncError::Kind::ParseError, "Invalid calendar discovery response"});
  if ((server.scheme() != "https" && server.scheme() != "http") || server.host().isEmpty()) return invalid;
  auto propfind = [&](QUrl& url, const QByteArray& depth) -> std::expected<QDomDocument, SyncError> {
    if (!sameOrigin(server, url)) return invalid;
    QNetworkRequest req(url);
    req.setRawHeader("Authorization", basicAuthHeader(config_.username, password).toUtf8());
    req.setRawHeader("Depth", depth);
    req.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/xml"));
    auto result = http_client_.sendCustomRequest(req, "PROPFIND", buildPropfindBody().toUtf8(), &url);
    if (!result) return std::unexpected(result.error());
    QDomDocument doc;
    if (!doc.setContent(*result, QDomDocument::ParseOption::UseNamespaceProcessing) ||
        doc.documentElement().localName() != "multistatus" || doc.documentElement().namespaceURI() != kDavNs)
      return invalid;
    return doc;
  };

  QUrl base = server;
  auto doc = propfind(base, "0");
  auto response = [&] { return child(doc->documentElement(), "response"); };
  auto href = [&](const QString& key, const QString& ns) {
    return child(property(response(), key, ns), "href").text().trimmed();
  };
  if ((!doc && doc.error().kind != SyncError::Kind::AuthenticationError) ||
      (doc && href("calendar-home-set", kCalDavNs).isEmpty() && href("current-user-principal", kDavNs).isEmpty())) {
    QUrl well = server.resolved(QUrl("/.well-known/caldav"));
    auto fallback = propfind(well, "0");
    if (fallback || !doc) {
      base = well;
      doc = std::move(fallback);
    }
  }
  if (!doc) return std::unexpected(doc.error());
  auto home = href("calendar-home-set", kCalDavNs);
  const auto principal = href("current-user-principal", kDavNs);
  if (home.isEmpty() && !principal.isEmpty()) {
    base = base.resolved(QUrl(principal));
    doc = propfind(base, "0");
    if (!doc) return std::unexpected(doc.error());
    home = href("calendar-home-set", kCalDavNs);
    if (home.isEmpty()) return invalid;
  }
  base = home.isEmpty() ? server : base.resolved(QUrl(home));
  doc = propfind(base, "1");
  if (!doc) return std::unexpected(doc.error());
  QList<Collection> collections;
  const auto responses = doc->elementsByTagNameNS(kDavNs, "response");
  for (int i = 0; i < responses.size(); ++i) {
    const auto item = responses.item(i).toElement();
    if (child(property(item, "resourcetype"), "calendar", kCalDavNs).isNull()) continue;
    const auto path = child(item, "href").text().trimmed();
    const auto target = base.resolved(QUrl(path));
    if (path.isEmpty() || !sameOrigin(server, target)) return invalid;
    auto name = property(item, "displayname").text().trimmed();
    if (name.isEmpty()) name = target.adjusted(QUrl::StripTrailingSlash).fileName();
    if (name.contains("://") || name.startsWith('/')) name = QStringLiteral("Calendar %1").arg(i + 1);
    auto normalized = target.adjusted(QUrl::NormalizePathSegments | QUrl::StripTrailingSlash | QUrl::RemoveFragment);
    if (normalized.port() == (normalized.scheme() == "https" ? 443 : 80)) normalized.setPort(-1);
    const auto id =
        QString::fromLatin1(QCryptographicHash::hash(normalized.toEncoded(), QCryptographicHash::Sha256).toHex());
    auto color = CalendarColors::normalize(property(item, "calendar-color", "http://apple.com/ns/ical/").text());
    if (!name.isEmpty()) collections.append({target.toString(), name, id, color});
  }
  if (collections.isEmpty()) return invalid;
  return collections;
}

std::expected<QList<CalendarEvent>, SyncError> CalDavProvider::fetchCalendarEvents(const QString& calendar_url,
                                                                                   const QString& password,
                                                                                   const DateRange& range) const {
  const QUrl cal_qurl(calendar_url);
  QNetworkRequest req{cal_qurl};
  req.setRawHeader("Authorization", basicAuthHeader(config_.username, password).toUtf8());
  req.setRawHeader("Depth", "1");
  req.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/xml"));

  const QString report_body = buildReportBody(range.start_utc, range.end_utc);
  const auto result = http_client_.sendCustomRequest(req, "REPORT", report_body.toUtf8());
  if (!result) {
    return std::unexpected(result.error());
  }

  const auto ical_blocks = parseCalendarData(*result);
  QList<CalendarEvent> events;
  if (!ical_blocks) return std::unexpected(SyncError{SyncError::Kind::ParseError, "Invalid calendar report"});
  for (const QString& ical : *ical_blocks) {
    if (!ical.trimmed().endsWith("END:VCALENDAR", Qt::CaseInsensitive))
      return std::unexpected(SyncError{SyncError::Kind::ParseError, "Invalid calendar data"});
    const auto parsed = ICalParser::parseEvents(ical, config_.account_name, QStringLiteral("caldav"));
    events << parsed;
  }
  return events;
}

std::expected<void, SyncError> CalDavProvider::testConnection() {
  const auto password_opt = credentials_ ? credentials_->lookupPassword(config_.password_keyring_key) : std::nullopt;
  if (!password_opt) {
    return std::unexpected(makeConnectError(config_.account_name, QStringLiteral("keyring lookup failed")));
  }

  auto result = discover(*password_opt);
  if (!result) return std::unexpected(result.error());
  return {};
}

std::expected<QList<CalendarEvent>, SyncError> CalDavProvider::fetchEvents(const DateRange& range) {
  const auto password_opt = credentials_ ? credentials_->lookupPassword(config_.password_keyring_key) : std::nullopt;
  if (!password_opt) {
    return std::unexpected(makeConnectError(config_.account_name, QStringLiteral("keyring lookup failed")));
  }
  const QString& password = *password_opt;

  const auto calendars_result = discover(password);
  if (!calendars_result) {
    return std::unexpected(calendars_result.error());
  }

  QList<CalendarEvent> all_events;

  collections_.clear();
  for (const auto& collection : *calendars_result) {
    collections_.append({collection.id, collection.name, collection.remote_color});
    if ((!config_.include.isEmpty() && !config_.include.contains(collection.name)) ||
        config_.exclude.contains(collection.name))
      continue;
    const auto& cal_url = collection.url;
    const auto events_result = fetchCalendarEvents(cal_url, password, range);
    if (!events_result) {
      return std::unexpected(events_result.error());
    }
    for (const auto& evt : *events_result) {
      all_events << evt;
      all_events.last().collection_id = collection.id;
    }
  }

  return all_events;
}
