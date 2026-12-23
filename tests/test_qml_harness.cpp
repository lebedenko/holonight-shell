#include "AuthenticationUiFixture.h"
#include "FakeQmlServices.h"
#include "IconImageProvider.h"
#include "QuickControlsRuntime.h"

#include <QDir>
#include <QFile>
#include <QIcon>
#include <QJsonDocument>
#include <QQmlAbstractUrlInterceptor>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQuickImageProvider>
#include <QQuickItem>
#include <QQuickStyle>
#include <QTemporaryDir>
#include <QThread>
#include <QtMath>
#include <QtQuickTest/quicktest.h>

#include <algorithm>

namespace {
[[nodiscard]] QString diagnosticIdentity(const void* pointer) {
  // Opaque trace identity only; no pointer aliasing or dereference uses the integer.
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
  return QString::number(reinterpret_cast<quintptr>(pointer), 16);
}

#ifdef HOLONIGHT_COMPILED_ACCEPTANCE
// Icon lookup is an external desktop boundary; geometry tests need deterministic images.
class TestIconProvider : public QQuickImageProvider {
 public:
  TestIconProvider() : QQuickImageProvider(QQuickImageProvider::Image) {}
  QImage requestImage(const QString& identifier, QSize* size, const QSize& requested) override {
    const QSize dimensions = requested.isValid() ? requested : QSize(32, 32);
    if (size != nullptr) {
      *size = dimensions;
    }
    if (identifier.startsWith("strict/")) {
      return QImage(identifier.mid(7));
    }
    QImage image(dimensions, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    return image;
  }
};
#endif

#ifndef HOLONIGHT_COMPILED_ACCEPTANCE
class ShellSourceInterceptor : public QQmlAbstractUrlInterceptor {
 public:
  QUrl intercept(const QUrl& url, DataType /*type*/) override {
    const QString presentation_prefix = QStringLiteral("qrc:/HolonightShell/Presentation/");
    if (url.toString().startsWith(presentation_prefix) && url.path().endsWith(".qml")) {
      return QUrl::fromLocalFile(QStringLiteral(TEST_SOURCE_DIR) + "/qml/Presentation/" +
                                 url.toString().mid(presentation_prefix.size()));
    }
    const QString prefix = QStringLiteral("qrc:/HolonightShell/");
    if (url.toString().startsWith(prefix) && url.path().endsWith(".qml")) {
      return QUrl::fromLocalFile(QStringLiteral(TEST_SOURCE_DIR) + "/apps/shell/qml/" +
                                 url.toString().mid(prefix.size()));
    }
    return url;
  }
};
#endif

class Setup : public QObject {
  Q_OBJECT
 public:
  Setup() {
    QImage icon(15, 15, QImage::Format_ARGB32);
    icon.fill(QColor("#c14287"));
    if (!icon.save(modules_dir_.filePath("window-icon.png"))) {
      qFatal("Cannot create test icon");
    }
#ifndef HOLONIGHT_COMPILED_ACCEPTANCE
    // 1. Create a temporary directory for our mock QML modules.
    if (!modules_dir_.isValid() || !QDir(modules_dir_.path()).mkpath(QStringLiteral("HolonightShell"))) {
      qFatal("Failed to create temporary directory for QML modules");
    }

    const QString source_root = QStringLiteral(TEST_SOURCE_DIR);
    const QString qmldir_path = modules_dir_.filePath(QStringLiteral("HolonightShell/qmldir"));
    if (!writeFile(qmldir_path, shellQmldir(source_root))) {
      qFatal("Failed to write mock qmldir to %s", qPrintable(qmldir_path));
    }

#endif
  }

  // These methods are exposed through the QObject metaobject to QML.
  // NOLINTBEGIN(readability-convert-member-functions-to-static)
  [[nodiscard]] Q_INVOKABLE QString expectedStyle() const { return qEnvironmentVariable("UQC_EXPECTED_STYLE"); }
  [[nodiscard]] Q_INVOKABLE QString selectedStyle() const { return QQuickStyle::name(); }
  [[nodiscard]] Q_INVOKABLE QString capturePath(const QString& filename) const {
    return QDir(QCoreApplication::applicationDirPath()).filePath(filename);
  }
  Q_INVOKABLE bool hasOrigin(QObject* object, const QString& suffix) const {
    auto objects = object->findChildren<QObject*>();
    objects.prepend(object);
    return std::ranges::any_of(objects, [&](QObject* child) {
      const auto* context = qmlContext(child);
      if (context != nullptr && context->baseUrl().toString().endsWith(suffix)) {
        qInfo().noquote() << "ORIGIN" << object->objectName() << context->baseUrl().toString();
        return true;
      }
      return false;
    });
  }
  Q_INVOKABLE [[nodiscard]] QString coloredIconPath() const { return modules_dir_.filePath("window-icon.png"); }
  Q_INVOKABLE QObject* captureItem(QQuickItem* item) {
    if (item == nullptr || item->window() == nullptr) {
      return nullptr;
    }
    const auto bounds = item->mapRectToScene(QRectF(0, 0, item->width(), item->height()));
    const qreal ratio = item->window()->devicePixelRatio();
    const QRect pixels(qFloor(bounds.x() * ratio), qFloor(bounds.y() * ratio), qCeil(bounds.width() * ratio),
                       qCeil(bounds.height() * ratio));
    // Reuse the image wrapper used by authentication rendering tests. QtTest's
    // grabImage crops in logical coordinates, which truncates fractional-DPR captures.
    return new AuthenticationImage(item->window()->grabWindow().copy(pixels), this);
  }
  Q_INVOKABLE bool beginPopupFrames(QQuickItem* root) {
    disconnect(popup_frames_connection_);
    popup_frames_.clear();
    if (qEnvironmentVariable("QSG_RENDER_LOOP") != "basic" || root == nullptr || root->window() == nullptr) {
      return false;
    }
    popup_frames_connection_ = connect(
        root->window(), &QQuickWindow::beforeSynchronizing, root,
        [this, root] {
          Q_ASSERT(QThread::currentThread() == thread());
          QVariantMap frame{
              {
                  "allocation",
                  QVariantMap{
                      {"width", root->width()},
                      {"height", root->height()},
                      {"requestedHeight", root->implicitHeight()},
                  },
              },
          };
          auto items = root->findChildren<QQuickItem*>();
          items.prepend(root);
          for (auto* item : items) {
            const auto name = item->objectName();
            if (name == "audioMasterPanel" || name == "outputDeviceSection" || name == "inputDeviceSection" ||
                name == "audioCurrentDeviceRow" || name == "audioPopupPinnedHeader" || name == "popupTraceFooter" ||
                name == "audioPopupViewport" || name == "masterVolumeBadge" || name == "masterVolumeSlider" ||
                name == "masterVolumePercentageText" || name == "statusPopupContentLoader" ||
                name == "statusPopupFrame") {
              const auto position = item->mapToItem(root, QPointF{});
              const auto key = name + (name == "audioCurrentDeviceRow" ? item->parentItem()->objectName() : QString{});
              frame.insert(key, QVariantMap{
                                    {"y", position.y()},
                                    {"height", item->height()},
                                    {"width", item->width()},
                                    {"x", position.x()},
                                    {"contentY", item->property("contentY")},
                                    {"expanded", item->property("expanded")},
                                    {"instance", diagnosticIdentity(item)},
                                    // opaque diagnostic identity only.
                                    {"parent", diagnosticIdentity(item->parentItem())},
                                    // opaque diagnostic identity only.
                                });
            }
          }
          popup_frames_.append(frame);
        },
        Qt::DirectConnection);
    return true;
  }
  Q_INVOKABLE QVariantList endPopupFrames() {
    disconnect(popup_frames_connection_);
    if (!popup_frames_.isEmpty() && qEnvironmentVariable("HOLONIGHT_STATUS_POPUP_TRACE") == "1") {
      QDir().mkpath("build/popup-resize-trace");
      QFile output(
          QStringLiteral("build/popup-resize-trace/test-frames-%1.jsonl").arg(QCoreApplication::applicationPid()));
      if (output.open(QIODevice::WriteOnly | QIODevice::Append)) {
        output.write(QJsonDocument::fromVariant(popup_frames_).toJson(QJsonDocument::Compact) + '\n');
      }
    }
    const auto frames = popup_frames_;
    popup_frames_.clear();
    return frames;
  }
  // NOLINTEND(readability-convert-member-functions-to-static)

 public slots:
  void applicationAvailable() {
    holonight::configureQuickControls();
    installProfileIcons();
    qmlRegisterType<AuthenticationUiFixture>("Holonight.Authentication.Test", 1, 0, "AuthenticationUiFixture");
    services_ = std::make_unique<FakeQmlServices>();
    const QString config = config_dir_.filePath("holonight");
    if (!QDir().mkpath(config) ||
        !writeFile(config + "/Schedule.qml",
                   "import QtQuick\nItem { objectName: \"sidebarExtensionFixture\"; property int preferredWidth: 900; "
                   "property int preferredHeight: 1500 }") ||
        !writeFile(
            config + "/sidebar-extensions.json",
            R"([{"id":"sidebar-test","label":"Extension","icon":"system","component":"Schedule.qml","enabled":true}])")) {
      qFatal("Failed to create sidebar extension fixture");
    }
    qputenv("XDG_CONFIG_HOME", QFile::encodeName(config_dir_.path()));
    if (!services_->registerSingletons()) {
      qFatal("Failed to register FakeQmlServices singletons");
    }
  }
  void qmlEngineAvailable(QQmlEngine* engine) {
    engine->addImportPath(QStringLiteral("qrc:/"));
#ifdef HOLONIGHT_COMPILED_ACCEPTANCE
    engine->addImageProvider(QStringLiteral("icon"), new TestIconProvider());
#else
    engine->addImageProvider(QStringLiteral("icon"), new IconImageProvider());
#endif
    engine->rootContext()->setContextProperty(QStringLiteral("controlsEvidence"), this);
    // 3. Make sure each test QML engine can find the HolonightShell module.
#ifndef HOLONIGHT_COMPILED_ACCEPTANCE
    engine->addImportPath(modules_dir_.path());
    engine->addUrlInterceptor(&source_interceptor_);
#endif
  }

 private:
  void installProfileIcons() const {
    const QString theme = QStringLiteral("ProfileTest");
    const QDir root(modules_dir_.filePath(theme));
    const QByteArray index = "[Icon Theme]\nName=ProfileTest\nInherits=" + QIcon::themeName().toUtf8() +
                             "\nDirectories=status\n[status]\nSize=24\nType=Scalable\nContext=Status\n";
    if (!modules_dir_.isValid() || !root.mkpath("status") || !writeFile(root.filePath("index.theme"), index)) {
      qFatal("Failed to create power profile icon theme");
    }
    for (const auto* profile : {"power-saver", "balanced", "performance"}) {
      const QString path = root.filePath(QStringLiteral("status/power-profile-%1-symbolic.svg").arg(profile));
      if (!writeFile(path, "<svg xmlns='http://www.w3.org/2000/svg' width='24' height='24'>"
                           "<rect width='20' height='20'/></svg>")) {
        qFatal("Failed to create %s", qPrintable(path));
      }
    }
    QIcon::setThemeSearchPaths(QStringList{modules_dir_.path()} + QIcon::themeSearchPaths());
    QIcon::setThemeName(theme);
  }

#ifndef HOLONIGHT_COMPILED_ACCEPTANCE
  ShellSourceInterceptor source_interceptor_;
#endif
  QMetaObject::Connection popup_frames_connection_;
  QVariantList popup_frames_;
  QTemporaryDir modules_dir_;
  QTemporaryDir config_dir_;
  std::unique_ptr<FakeQmlServices> services_;
};

}  // namespace

QUICK_TEST_MAIN_WITH_SETUP(qml_harness, Setup)

#include "test_qml_harness.moc"
