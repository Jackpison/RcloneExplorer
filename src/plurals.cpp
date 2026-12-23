#include "plurals.h"

QString EnglishPlurals::apply(QString text, int n) {
  return text.replace(QStringLiteral("(s)"), n == 1 ? QString() : QStringLiteral("s"));
}

QString EnglishPlurals::forMac(QString text) {
  // a shortcut on its own is read by QKeySequence, which knows "Ctrl" as the
  // Command key: only keys mentioned in a sentence are rewritten
  static const QRegularExpression alone(QStringLiteral(R"(^((Ctrl|Shift|Alt)\+)+\w+$)"));
  if (alone.match(text).hasMatch()) {
    return text;
  }
  static const QList<std::pair<QString, QString>> words = {
      {"this PC", "this Mac"},
      {"This PC", "This Mac"},
      {"File Explorer", "Finder"},
      {"as a drive letter", "as a folder"},
      {"system tray", "menu bar"},
      {"in the tray", "in the menu bar"},
      {"Alt+Left", QStringLiteral("⌥←")},
      {"Alt+Right", QStringLiteral("⌥→")},
      {"Alt+Up", QStringLiteral("⌥↑")},
      {"Ctrl+wheel", QStringLiteral("⌘ and the wheel")},
      {"Ctrl+Shift+", QStringLiteral("⇧⌘")},
      {"Ctrl+", QStringLiteral("⌘")},
      {"Alt+", QStringLiteral("⌥")}};
  for (const auto &[from, to] : words) {
    text.replace(from, to);
  }
  return text;
}

QString EnglishPlurals::translate(const char *, const char *sourceText, const char *,
                                  int n) const {
  if (!sourceText) {
    return QString();
  }
  const bool count = n >= 0 && strstr(sourceText, "(s)");
#ifdef Q_OS_MACOS
  const QString text = forMac(QString::fromUtf8(sourceText));
  return count ? apply(text, n) : text;
#else
  // not a count: the text as written
  return count ? apply(QString::fromUtf8(sourceText), n) : QString();
#endif
}
