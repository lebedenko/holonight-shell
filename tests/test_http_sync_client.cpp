#include "calendar/CalDavProvider.h"
#include "calendar/CalendarTypes.h"
#include "calendar/HttpSyncClient.h"

#include <QElapsedTimer>
#include <QHostAddress>
#include <QNetworkRequest>
#include <QTcpServer>
#include <QTcpSocket>
#include <QUrl>

#include <gtest/gtest.h>

namespace {

QNetworkRequest requestFor(const QTcpServer& server) {
  return QNetworkRequest{QUrl(QStringLiteral("http://127.0.0.1:%1/").arg(server.serverPort()))};
}

void keepAcceptedSocketOpen(QTcpServer& server) {
  QObject::connect(&server, &QTcpServer::newConnection, &server, [&server] {
    QTcpSocket* socket = server.nextPendingConnection();
    if (socket != nullptr) {
      socket->setParent(&server);
    }
  });
}

}  // namespace

TEST(HttpSyncClientTest, TimesOutOnHungServer) {
  QTcpServer server;
  ASSERT_TRUE(server.listen(QHostAddress::LocalHost));
  // Accept the connection but never write a response; keep the socket alive under the server
  // so it isn't closed (and thus doesn't count as a "remote closed" error) before the timeout fires.
  keepAcceptedSocketOpen(server);

  HttpSyncClient client(QStringLiteral("test-account"), 1000);
  const QNetworkRequest request = requestFor(server);

  QElapsedTimer timer;
  timer.start();
  const auto result = client.get(request);
  const qint64 elapsed_ms = timer.elapsed();

  ASSERT_FALSE(result.has_value());
  EXPECT_EQ(result.error().kind, SyncError::Kind::NetworkError);
  EXPECT_TRUE(result.error().message.contains(QStringLiteral("timed out")));
  EXPECT_GE(elapsed_ms, 900);
  EXPECT_LT(elapsed_ms, 3000);
}

TEST(HttpSyncClientTest, ReturnsErrorOnImmediateClose) {
  QTcpServer server;
  ASSERT_TRUE(server.listen(QHostAddress::LocalHost));
  QObject::connect(&server, &QTcpServer::newConnection, &server, [&server] {
    QTcpSocket* socket = server.nextPendingConnection();
    if (socket != nullptr) {
      socket->disconnectFromHost();
      socket->deleteLater();
    }
  });

  HttpSyncClient client(QStringLiteral("test-account"), 5000);
  const QNetworkRequest request = requestFor(server);

  const auto result = client.get(request);

  ASSERT_FALSE(result.has_value());
  EXPECT_EQ(result.error().kind, SyncError::Kind::NetworkError);
  EXPECT_FALSE(result.error().message.contains(QStringLiteral("timed out")));
}

TEST(HttpSyncClientTest, ReturnsConnectErrorOnHttpStatusFailure) {
  QTcpServer server;
  ASSERT_TRUE(server.listen(QHostAddress::LocalHost));
  QObject::connect(&server, &QTcpServer::newConnection, &server, [&server] {
    QTcpSocket* socket = server.nextPendingConnection();
    if (socket == nullptr) {
      return;
    }
    QObject::connect(socket, &QTcpSocket::readyRead, socket, [socket] {
      socket->readAll();
      const QByteArray response = "HTTP/1.1 404 Not Found\r\nContent-Length: 0\r\nConnection: close\r\n\r\n";
      socket->write(response);
      socket->flush();
      socket->disconnectFromHost();
    });
  });

  HttpSyncClient client(QStringLiteral("test-account"), 5000);
  const QNetworkRequest request = requestFor(server);

  const auto result = client.get(request);

  ASSERT_FALSE(result.has_value());
  EXPECT_EQ(result.error().kind, SyncError::Kind::ConnectError);
  EXPECT_TRUE(result.error().message.contains(QStringLiteral("404")));
}

TEST(HttpSyncClientTest, ReturnsBodyOnValidResponse) {
  QTcpServer server;
  ASSERT_TRUE(server.listen(QHostAddress::LocalHost));
  const QByteArray body = "hello from fake server";
  QObject::connect(&server, &QTcpServer::newConnection, &server, [&server, &body] {
    QTcpSocket* socket = server.nextPendingConnection();
    if (socket == nullptr) {
      return;
    }
    QObject::connect(socket, &QTcpSocket::readyRead, socket, [socket, &body] {
      socket->readAll();
      const QByteArray response = "HTTP/1.1 200 OK\r\nContent-Length: " + QByteArray::number(body.size()) +
                                  "\r\nConnection: close\r\n\r\n" + body;
      socket->write(response);
      socket->flush();
      socket->disconnectFromHost();
    });
  });

  HttpSyncClient client(QStringLiteral("test-account"), 5000);
  const QNetworkRequest request = requestFor(server);

  const auto result = client.get(request);

  ASSERT_TRUE(result.has_value());
  EXPECT_EQ(*result, body);
}

TEST(HttpSyncClientTest, CalDavResolvesPrincipalHomeAndRelativeCollections) {
  QTcpServer server;
  ASSERT_TRUE(server.listen(QHostAddress::LocalHost));
  QList<QByteArray> requests;
  const QList<QByteArray> props{
      "<d:current-user-principal><d:href>/users/me/</d:href></d:current-user-principal>",
      "<c:calendar-home-set><d:href>home/</d:href></c:calendar-home-set>",
      "<d:resourcetype><c:calendar/></d:resourcetype><d:displayname>Work</d:displayname><a:calendar-color "
      "xmlns:a=\"http://apple.com/ns/ical/\">#123456FF</a:calendar-color>"};
  QObject::connect(&server, &QTcpServer::newConnection, &server, [&] {
    auto* socket = server.nextPendingConnection();
    QObject::connect(socket, &QTcpSocket::readyRead, socket, [&, socket] {
      const auto request = socket->readAll();
      const auto prop = props.value(requests.size() % props.size());
      requests.append(request);
      auto xml = QByteArray(
                     "<d:multistatus xmlns:d='DAV:' "
                     "xmlns:c='urn:ietf:params:xml:ns:caldav'><d:response><d:href>work/</d:href><d:propstat><d:prop>") +
                 prop + "</d:prop><d:status>HTTP/1.1 200 OK</d:status></d:propstat></d:response></d:multistatus>";
      if (requests.size() % 3 == 0) {
        xml.replace("</d:multistatus>",
                    "<d:response><d:href>personal/</d:href><d:propstat><d:prop>"
                    "<d:resourcetype><c:calendar/></d:resourcetype><d:displayname>Personal</d:displayname>"
                    "</d:prop></d:propstat></d:response></d:multistatus>");
        if (requests.size() == 6) xml.replace("Work", "Renamed").replace("work/", "./work");
      }
      socket->write("HTTP/1.1 207 Multi-Status\r\nConnection: close\r\nContent-Length: " +
                    QByteArray::number(xml.size()) + "\r\n\r\n" + xml);
      socket->disconnectFromHost();
    });
  });
  const auto url = requestFor(server).url().toString();
  CalDavProvider provider({.account_name = "test",
                           .url = url,
                           .username = "user",
                           .password_keyring_key = {},
                           .include = {},
                           .exclude = {}},
                          nullptr);
  const auto result = provider.discover("fixture");
  ASSERT_TRUE(result);
  ASSERT_EQ(result->size(), 2);
  EXPECT_EQ(result->last().name, "Personal");
  EXPECT_NE(result->last().id, result->first().id);
  EXPECT_TRUE(result->last().remote_color.isEmpty());
  EXPECT_EQ(result->first().name, "Work");
  EXPECT_EQ(result->first().remote_color, "#123456");
  EXPECT_EQ(result->first().id.size(), 64);
  EXPECT_TRUE(requests.last().contains("calendar-color"));
  EXPECT_EQ(result->first().url, url + "users/me/home/work/");
  ASSERT_EQ(requests.size(), 3);
  EXPECT_TRUE(requests[1].startsWith("PROPFIND /users/me/ "));
  EXPECT_TRUE(requests[2].startsWith("PROPFIND /users/me/home/ "));
  const auto renamed = provider.discover("fixture");
  ASSERT_TRUE(renamed);
  ASSERT_EQ(renamed->size(), 2);
  EXPECT_EQ(renamed->first().name, "Renamed");
  EXPECT_EQ(renamed->first().id, result->first().id);
}

TEST(HttpSyncClientTest, RetiringProviderAbortsAndStopsFurtherRequests) {
  QTcpServer server;
  ASSERT_TRUE(server.listen(QHostAddress::LocalHost));
  HttpSyncClient client("retired");
  QObject::connect(&server, &QTcpServer::newConnection, &server, [&] { client.cancel(); });
  QElapsedTimer timer;
  timer.start();
  EXPECT_FALSE(client.get(requestFor(server)));
  EXPECT_FALSE(client.get(requestFor(server)));
  EXPECT_LT(timer.elapsed(), 2000);
}
