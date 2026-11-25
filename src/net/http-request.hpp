#pragma once

#include <QString>
#include <QByteArray>
#include <QMap>
#include <QUrl>
#include <functional>

namespace SteamifyCam {

struct HttpResult {
    int statusCode = 0;
    QByteArray body;
    QString error;

    bool isOk() const { return statusCode >= 200 && statusCode < 300; }
};

class HttpRequest {
public:
    static HttpResult execute(const QString &verb, const QUrl &url,
                              const QMap<QString, QString> &headers = {},
                              const QByteArray &body = QByteArray());

    static void executeAsync(const QString &verb, const QUrl &url,
                             const QMap<QString, QString> &headers,
                             const QByteArray &body,
                             std::function<void(const HttpResult &result)> callback);
};

} // namespace SteamifyCam
