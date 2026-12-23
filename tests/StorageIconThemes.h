#pragma once

#include <QDir>
#include <QFile>
#include <QIcon>
#include <QTemporaryDir>

#include <gtest/gtest.h>

class StorageIconThemes {
 public:
  StorageIconThemes() {
    QIcon::setThemeSearchPaths({directory_.path()});
    QIcon::setFallbackSearchPaths({});
    QIcon::setFallbackThemeName("hicolor");
  }
  ~StorageIconThemes() {
    QIcon::setThemeSearchPaths(paths_);
    QIcon::setFallbackSearchPaths(fallback_paths_);
    QIcon::setFallbackThemeName(fallback_);
    QIcon::setThemeName(theme_);
  }

  void select(const QString& theme, const QStringList& names) {
    ASSERT_TRUE(directory_.isValid());
    const QDir root(directory_.filePath(theme));
    ASSERT_TRUE(root.mkpath("devices"));
    QFile index(root.filePath("index.theme"));
    ASSERT_TRUE(index.open(QIODevice::WriteOnly));
    index.write(
        "[Icon Theme]\nName=Storage\nDirectories=devices\n[devices]\nSize=24\nType=Scalable\nContext=Devices\n");
    index.close();
    for (const auto& name : names) {
      QFile icon(root.filePath("devices/" + name + ".svg"));
      ASSERT_TRUE(icon.open(QIODevice::WriteOnly));
      icon.write(
          R"(<svg xmlns="http://www.w3.org/2000/svg" width="24" height="24"><rect width="20" height="20"/></svg>)");
    }
    QIcon::setThemeName(theme);
  }

 private:
  QTemporaryDir directory_;
  const QStringList paths_ = QIcon::themeSearchPaths();
  const QStringList fallback_paths_ = QIcon::fallbackSearchPaths();
  const QString theme_ = QIcon::themeName();
  const QString fallback_ = QIcon::fallbackThemeName();
};
