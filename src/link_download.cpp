#include "link_download.h"

#include <QRegularExpression>

namespace LinkDownload {

QUrl parse(const QString &text) {
  QString t = text.trimmed();
  static const QRegularExpression inside(QStringLiteral("[\\r\\n\\t]"));
  if (t.isEmpty() || t.size() > 8192 || t.contains(inside)) {
    return QUrl();
  }
  // "example.com/a.zip", as a browser's address bar takes it
  static const QRegularExpression bare(QStringLiteral("^[A-Za-z0-9-]+(\\.[A-Za-z0-9-]+)+(:\\d+)?/"));
  if (bare.match(t).hasMatch()) {
    t.prepend(QStringLiteral("https://"));
  }
  const QUrl url(t, QUrl::TolerantMode);
  const QString scheme = url.scheme().toLower();
  if (!url.isValid() || url.host().isEmpty() ||
      (scheme != QLatin1String("https") && scheme != QLatin1String("http"))) {
    return QUrl();
  }
  return url;
}

QString nameFrom(const QUrl &url) {
  // decoded after it is cut: a "%2F" in it is part of the name
  const QString last = url.path(QUrl::FullyEncoded).section('/', -1);
  const QString name = QUrl::fromPercentEncoding(last.toUtf8()).trimmed();
  static const QRegularExpression file(QStringLiteral("^[^/\\\\\\x00-\\x1f]+\\.[A-Za-z0-9]{1,8}$"));
  static const QRegularExpression page(QStringLiteral("\\.(php|aspx?|jsp|cgi)$"),
                                       QRegularExpression::CaseInsensitiveOption);
  if (name.size() > 200 || !file.match(name).hasMatch() || page.match(name).hasMatch()) {
    return QString();
  }
  return name;
}

QByteArray list(const QUrl &url, const QString &name) {
  auto field = [](QByteArray text) { return '"' + text.replace('"', "\"\"") + '"'; };
  QByteArray line = field(url.toEncoded());
  if (!name.isEmpty()) {
    line += ',' + field(name.toUtf8());
  }
  return line + '\n';
}

QStringList args(const QString &listFile, const QString &destFolder, bool named) {
  QStringList l{"copyurl", "--urls", "--no-clobber"};
  if (!named) {
    l << "--header-filename";
  }
  l << "--stats" << "1s" << "--stats-file-name-length" << "0";
  l << listFile << destFolder;
  return l;
}

bool hasNoName(const QString &outputLine) {
  return outputLine.contains(QLatin1String("filename not found in the Content-Disposition"));
}

} // namespace LinkDownload
