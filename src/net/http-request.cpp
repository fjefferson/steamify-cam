#include "http-request.hpp"
#ifdef _WIN32
#include <windows.h>
#include <winhttp.h>
#pragma comment(lib, "winhttp.lib")
#else
#include <QEventLoop>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QTimer>
#endif
#include <QCoreApplication>
#include <QMetaObject>
#include <QThread>

namespace SteamifyCam {

HttpResult HttpRequest::execute(const QString &verb, const QUrl &url,
                                const QMap<QString, QString> &headers,
                                const QByteArray &body) {
    HttpResult result;

    if (!url.isValid()) {
        result.error = "URL inválida";
        return result;
    }

#ifdef _WIN32

    HINTERNET hSession = WinHttpOpen(
        L"SteamifyCam/0.2.0",
        WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
        WINHTTP_NO_PROXY_NAME,
        WINHTTP_NO_PROXY_BYPASS,
        0
    );

    if (!hSession) {
        result.error = QString("Falha ao abrir sessão WinHTTP (código %1)").arg(GetLastError());
        return result;
    }

    WinHttpSetTimeouts(hSession, 10000, 10000, 30000, 30000);

    bool isHttps = (url.scheme().toLower() == "https");
    if (isHttps) {
        DWORD secureProtocols = WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2 | WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_3;
        WinHttpSetOption(hSession, WINHTTP_OPTION_SECURE_PROTOCOLS, &secureProtocols, sizeof(secureProtocols));
    }

    QString host = url.host();
    int port = url.port(isHttps ? INTERNET_DEFAULT_HTTPS_PORT : INTERNET_DEFAULT_HTTP_PORT);

    HINTERNET hConnect = WinHttpConnect(
        hSession,
        host.toStdWString().c_str(),
        static_cast<INTERNET_PORT>(port),
        0
    );

    if (!hConnect) {
        result.error = QString("Falha ao conectar em %1 (código %2)").arg(host).arg(GetLastError());
        WinHttpCloseHandle(hSession);
        return result;
    }

    QString pathAndQuery = url.path();
    if (pathAndQuery.isEmpty()) pathAndQuery = "/";
    if (url.hasQuery()) {
        pathAndQuery += "?" + url.query();
    }

    DWORD flags = isHttps ? WINHTTP_FLAG_SECURE : 0;
    HINTERNET hRequest = WinHttpOpenRequest(
        hConnect,
        verb.toUpper().toStdWString().c_str(),
        pathAndQuery.toStdWString().c_str(),
        nullptr,
        WINHTTP_NO_REFERER,
        WINHTTP_DEFAULT_ACCEPT_TYPES,
        flags
    );

    if (!hRequest) {
        result.error = QString("Falha ao criar requisição (código %1)").arg(GetLastError());
        WinHttpCloseHandle(hConnect);
        WinHttpCloseHandle(hSession);
        return result;
    }

    for (auto it = headers.begin(); it != headers.end(); ++it) {
        QString hStr = QString("%1: %2\r\n").arg(it.key(), it.value());
        WinHttpAddRequestHeaders(
            hRequest,
            hStr.toStdWString().c_str(),
            static_cast<ULONG>(-1L),
            WINHTTP_ADDREQ_FLAG_ADD | WINHTTP_ADDREQ_FLAG_REPLACE
        );
    }

    LPVOID pData = body.isEmpty() ? WINHTTP_NO_REQUEST_DATA : const_cast<char *>(body.constData());
    DWORD dwDataLen = static_cast<DWORD>(body.size());

    if (!WinHttpSendRequest(hRequest, WINHTTP_NO_ADDITIONAL_HEADERS, 0, pData, dwDataLen, dwDataLen, 0)) {
        result.error = QString("Falha ao enviar requisição para %1 (código %2)").arg(host).arg(GetLastError());
        WinHttpCloseHandle(hRequest);
        WinHttpCloseHandle(hConnect);
        WinHttpCloseHandle(hSession);
        return result;
    }

    if (!WinHttpReceiveResponse(hRequest, nullptr)) {
        result.error = QString("Falha ao receber resposta de %1 (código %2)").arg(host).arg(GetLastError());
        WinHttpCloseHandle(hRequest);
        WinHttpCloseHandle(hConnect);
        WinHttpCloseHandle(hSession);
        return result;
    }

    DWORD statusCode = 0;
    DWORD statusSize = sizeof(statusCode);
    WinHttpQueryHeaders(
        hRequest,
        WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
        WINHTTP_HEADER_NAME_BY_INDEX,
        &statusCode,
        &statusSize,
        WINHTTP_NO_HEADER_INDEX
    );
    result.statusCode = static_cast<int>(statusCode);

    DWORD dwSize = 0;
    while (WinHttpQueryDataAvailable(hRequest, &dwSize) && dwSize > 0) {
        QByteArray chunk;
        chunk.resize(static_cast<int>(dwSize));
        DWORD dwDownloaded = 0;
        if (WinHttpReadData(hRequest, chunk.data(), dwSize, &dwDownloaded)) {
            chunk.resize(static_cast<int>(dwDownloaded));
            result.body.append(chunk);
        } else {
            break;
        }
    }

    WinHttpCloseHandle(hRequest);
    WinHttpCloseHandle(hConnect);
    WinHttpCloseHandle(hSession);

    return result;
#else
    QNetworkAccessManager nam;
    QNetworkRequest req(url);
    req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("SteamifyCam/0.2.0"));
    for (auto it = headers.begin(); it != headers.end(); ++it) {
        req.setRawHeader(it.key().toUtf8(), it.value().toUtf8());
    }

    QNetworkReply *reply = nullptr;
    QString method = verb.toUpper();
    if (method == "GET") {
        reply = nam.get(req);
    } else if (method == "POST") {
        reply = nam.post(req, body);
    } else if (method == "PUT") {
        reply = nam.put(req, body);
    } else if (method == "DELETE") {
        reply = nam.deleteResource(req);
    } else {
        reply = nam.sendCustomRequest(req, method.toUtf8(), body);
    }

    QEventLoop loop;
    QTimer timer;
    timer.setSingleShot(true);
    bool timedOut = false;
    QObject::connect(&timer, &QTimer::timeout, &loop, [&]() {
        timedOut = true;
        reply->abort();
        loop.quit();
    });
    QObject::connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
    timer.start(30000);
    loop.exec();

    result.statusCode = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    result.body = reply->readAll();
    if (timedOut) {
        result.error = QStringLiteral("Timeout na requisição HTTP");
    } else if (reply->error() != QNetworkReply::NoError && result.statusCode == 0) {
        result.error = reply->errorString();
    }
    reply->deleteLater();
    return result;
#endif
}

void HttpRequest::executeAsync(const QString &verb, const QUrl &url,
                               const QMap<QString, QString> &headers,
                               const QByteArray &body,
                               std::function<void(const HttpResult &result)> callback) {
    auto *thread = QThread::create([verb, url, headers, body, callback]() {
        HttpResult res = execute(verb, url, headers, body);
        QMetaObject::invokeMethod(QCoreApplication::instance(), [callback, res]() {
            if (callback) callback(res);
        }, Qt::QueuedConnection);
    });

    QObject::connect(thread, &QThread::finished, thread, &QThread::deleteLater);
    thread->start();
}

} // namespace SteamifyCam
