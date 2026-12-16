#include "plurals.h"

QString EnglishPlurals::apply(QString text, int n) {
  return text.replace(QStringLiteral("(s)"), n == 1 ? QString() : QStringLiteral("s"));
}

QString EnglishPlurals::translate(const char *, const char *sourceText, const char *,
                                  int n) const {
  if (n < 0 || !sourceText || !strstr(sourceText, "(s)")) {
    return QString(); // not a count: the text as written
  }
  return apply(QString::fromUtf8(sourceText), n);
}
