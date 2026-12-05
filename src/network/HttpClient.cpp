#include "network/HttpClient.hpp"

#include <QEventLoop>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QTimer>
#include <QUrlQuery>

namespace folio {

static bool isTransientQtNetworkError(QNetworkReply::NetworkError err) {
    switch (err) {
    case QNetworkReply::ConnectionRefusedError:
    case QNetworkReply::RemoteHostClosedError:
    case QNetworkReply::HostNotFoundError:
    case QNetworkReply::TimeoutError:
    case QNetworkReply::TemporaryNetworkFailureError:
    case QNetworkReply::NetworkSessionFailedError:
    case QNetworkReply::UnknownNetworkError:
        return true;
    default:
        return false;
    }
}

HttpResponse HttpClient::request(
    const QString& method,
    const QUrl& url,
    const QVector<QPair<QByteArray, QByteArray>>& headers,
    const QByteArray& body,
    int timeoutMs,
    std::atomic<bool>* cancelFlag,
    const std::function<void(qint64 received, qint64 total)>& progressCb) {
    HttpResponse resp;
    if (cancelFlag && cancelFlag->load()) {
        resp.aborted = true;
        return resp;
    }

    QNetworkAccessManager nam;
    QNetworkRequest req(url);
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    req.setTransferTimeout(timeoutMs);

    for (const auto& [key, val] : headers) {
        req.setRawHeader(key, val);
    }

    QNetworkReply* reply = nullptr;
    const QByteArray methodUpper = method.toUpper().toUtf8();
    if (methodUpper == "GET") {
        reply = nam.get(req);
    } else if (methodUpper == "POST") {
        reply = nam.post(req, body);
    } else if (methodUpper == "PATCH" || methodUpper == "PUT" || methodUpper == "DELETE") {
        reply = nam.sendCustomRequest(req, methodUpper, body);
    } else {
        reply = nam.sendCustomRequest(req, methodUpper, body);
    }

    QEventLoop loop;
    QTimer cancelPoller;
    cancelPoller.setInterval(80);

    if (cancelFlag) {
        QObject::connect(&cancelPoller, &QTimer::timeout, &loop, [&]() {
            if (cancelFlag->load()) {
                resp.aborted = true;
                reply->abort();
            }
        });
        cancelPoller.start();
    }

    if (progressCb) {
        QObject::connect(reply, &QNetworkReply::downloadProgress, &loop, progressCb);
    }

    QObject::connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
    loop.exec();
    cancelPoller.stop();

    resp.statusCode = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    resp.contentType = reply->header(QNetworkRequest::ContentTypeHeader).toString();
    resp.body = reply->readAll();

    const auto netErr = reply->error();
    if (netErr == QNetworkReply::OperationCanceledError && (resp.aborted || (cancelFlag && cancelFlag->load()))) {
        resp.aborted = true;
        resp.errorString = QStringLiteral("キャンセルされました");
    } else if (netErr != QNetworkReply::NoError && resp.statusCode == 0) {
        resp.networkError = true;
        resp.transientNetworkError = isTransientQtNetworkError(netErr);
        resp.errorString = reply->errorString();
    } else if (netErr != QNetworkReply::NoError) {
        resp.errorString = reply->errorString();
    }

    reply->deleteLater();
    return resp;
}

QByteArray HttpClient::formUrlEncode(const QVector<QPair<QString, QString>>& pairs) {
    QUrlQuery query;
    for (const auto& [k, v] : pairs) {
        query.addQueryItem(k, v);
    }
    return query.toString(QUrl::FullyEncoded).toUtf8();
}

} // namespace folio
