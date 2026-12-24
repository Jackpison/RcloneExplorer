#pragma once

#include "pch.h"

// For the app's own downloads: uses the proxy from Settings, or else the
// system's.
QNetworkAccessManager *NewAppNetwork(QObject *parent);

// A GET over HTTPS (never redirected to HTTP) that gives up when nothing
// arrives for half a minute.
QNetworkRequest AppRequest(const QUrl &url);
