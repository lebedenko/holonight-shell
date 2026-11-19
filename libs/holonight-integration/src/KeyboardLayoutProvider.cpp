#include "KeyboardLayoutProvider.h"

#include <QHash>
#include <QRegularExpression>

QString keyboardLayoutCode(const QString& layout_name) {
  const QString normalized = layout_name.trimmed().toLower();
  if (normalized.isEmpty()) {
    return {};
  }

  static const QHash<QString, QString> kKnownCodes = {
      {QStringLiteral("arabic"), QStringLiteral("AR")},     {QStringLiteral("armenian"), QStringLiteral("HY")},
      {QStringLiteral("belarusian"), QStringLiteral("BE")}, {QStringLiteral("bulgarian"), QStringLiteral("BG")},
      {QStringLiteral("chinese"), QStringLiteral("ZH")},    {QStringLiteral("croatian"), QStringLiteral("HR")},
      {QStringLiteral("czech"), QStringLiteral("CS")},      {QStringLiteral("danish"), QStringLiteral("DA")},
      {QStringLiteral("dutch"), QStringLiteral("NL")},      {QStringLiteral("english"), QStringLiteral("EN")},
      {QStringLiteral("estonian"), QStringLiteral("ET")},   {QStringLiteral("finnish"), QStringLiteral("FI")},
      {QStringLiteral("french"), QStringLiteral("FR")},     {QStringLiteral("georgian"), QStringLiteral("KA")},
      {QStringLiteral("german"), QStringLiteral("DE")},     {QStringLiteral("greek"), QStringLiteral("EL")},
      {QStringLiteral("hebrew"), QStringLiteral("HE")},     {QStringLiteral("hungarian"), QStringLiteral("HU")},
      {QStringLiteral("italian"), QStringLiteral("IT")},    {QStringLiteral("japanese"), QStringLiteral("JA")},
      {QStringLiteral("kazakh"), QStringLiteral("KK")},     {QStringLiteral("korean"), QStringLiteral("KO")},
      {QStringLiteral("latvian"), QStringLiteral("LV")},    {QStringLiteral("lithuanian"), QStringLiteral("LT")},
      {QStringLiteral("norwegian"), QStringLiteral("NO")},  {QStringLiteral("polish"), QStringLiteral("PL")},
      {QStringLiteral("portuguese"), QStringLiteral("PT")}, {QStringLiteral("romanian"), QStringLiteral("RO")},
      {QStringLiteral("russian"), QStringLiteral("RU")},    {QStringLiteral("serbian"), QStringLiteral("SR")},
      {QStringLiteral("slovak"), QStringLiteral("SK")},     {QStringLiteral("spanish"), QStringLiteral("ES")},
      {QStringLiteral("swedish"), QStringLiteral("SV")},    {QStringLiteral("turkish"), QStringLiteral("TR")},
      {QStringLiteral("ukrainian"), QStringLiteral("UK")},
  };

  static const QRegularExpression kWordBoundary(QStringLiteral("[\\s(]"));
  const QString first_word = normalized.section(kWordBoundary, 0, 0);
  const auto known = kKnownCodes.constFind(first_word);
  if (known != kKnownCodes.constEnd()) {
    return *known;
  }

  QString letters;
  for (const QChar chr : normalized) {
    if (chr.isLetter()) {
      letters.append(chr);
      if (letters.size() == 2) {
        return letters.toUpper();
      }
    }
  }
  return normalized.left(2).toUpper();
}

void NamedKeyboardLayoutProvider::setLayoutName(const QString& name) {
  if (layout_name_ == name) {
    return;
  }

  const QString previous_code = layoutCode();
  layout_name_ = name;
  emit layoutNameChanged();
  if (layoutCode() != previous_code) {
    emit layoutCodeChanged();
  }
}
