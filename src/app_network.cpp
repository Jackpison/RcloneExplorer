#include "app_network.h"
#include "utils.h"

QNetworkAccessManager *NewAppNetwork(QObject *parent) {
  auto *net = new QNetworkAccessManager(parent);
  auto settings = GetSettings();
  QString raw = settings->value("Settings/https_proxy").toString().trimmed();
  if (!raw.isEmpty() && !raw.contains("://")) {
    raw.prepend(QLatin1String("http://"));
  }
  const QUrl proxy(raw);
  if (settings->value("Settings/useProxy").toBool() && proxy.isValid() &&
      !proxy.host().isEmpty()) {
    const QString scheme = proxy.scheme().toLower();
    const auto type = (scheme == QLatin1String("socks5") || scheme == QLatin1String("socks5h"))
                          ? QNetworkProxy::Socks5Proxy
                          : QNetworkProxy::HttpProxy;
    net->setProxy(QNetworkProxy(type, proxy.host(), quint16(proxy.port(8080)), proxy.userName(),
                                proxy.password()));
  } else {
    QNetworkProxyFactory::setUseSystemConfiguration(true);
  }
  return net;
}

QNetworkRequest AppRequest(const QUrl &url) {
  QNetworkRequest req(url);
  req.setHeader(QNetworkRequest::UserAgentHeader, "RcloneExplorer/" RCLONE_BROWSER_VERSION);
  req.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                   QNetworkRequest::NoLessSafeRedirectPolicy);
  req.setTransferTimeout(30000);
  return req;
}
