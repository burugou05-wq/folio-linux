#pragma once

#include <QByteArray>
#include <QPair>
#include <QString>
#include <QUrl>
#include <QVector>

#include <atomic>
#include <functional>

namespace folio {

struct HttpResponse {
    int statusCode = 0;
    QByteArray body;
    QString contentType;
    QString errorString;
    bool networkError = false;
    bool transientNetworkError = false;
    bool aborted = false;
};

class HttpClient {
public:
    static HttpResponse request(
        const QString& method,
        const QUrl& url,
        const QVector<QPair<QByteArray, QByteArray>>& headers = {},
        const QByteArray& body = {},
        int timeoutMs = 30000,
        std::atomic<bool>* cancelFlag = nullptr,
        const std::function<void(qint64 received, qint64 total)>& progressCb = nullptr);

    static QByteArray formUrlEncode(const QVector<QPair<QString, QString>>& pairs);
};

} // namespace folio
