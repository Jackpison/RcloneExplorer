#pragma once

#include <QtCore>

// The app is in English only. Texts with a count are written once, as
// tr("%n file(s)", nullptr, n); this turns every "(s)" into "" for one and
// "s" otherwise, so it reads "1 file" and "2 files".
// On a Mac it also uses that system's words: "Finder", "this Mac", "⌘U".
class EnglishPlurals : public QTranslator {
public:
  using QTranslator::QTranslator;
  bool isEmpty() const override { return false; }
  QString translate(const char *context, const char *sourceText, const char *disambiguation,
                    int n) const override;
  static QString apply(QString text, int n);
  static QString forMac(QString text);
};
