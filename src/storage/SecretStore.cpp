#include "storage/SecretStore.hpp"

#include <QDir>
#include <QEventLoop>
#include <QFile>
#include <QSaveFile>
#include <QTimer>

#ifdef FOLIO_HAS_QTKEYCHAIN
#include <qt6keychain/keychain.h>
#endif

namespace folio {

SecretStore::SecretStore(QString fallbackDir)
    : m_fallbackDir(std::move(fallbackDir)) {}

QString SecretStore::fallbackPath(const QString& fileName) const {
    return QDir(m_fallbackDir).filePath(fileName);
}

bool SecretStore::writeFallbackFile(const QString& fileName, const QByteArray& payload) const {
    QDir().mkpath(m_fallbackDir);
    const QString path = fallbackPath(fileName);
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        return false;
    }
    if (file.write(payload) != payload.size()) {
        file.cancelWriting();
        return false;
    }
    if (!file.commit()) {
        return false;
    }
    QFile::setPermissions(path, QFileDevice::ReadOwner | QFileDevice::WriteOwner);
    return true;
}

std::optional<QByteArray> SecretStore::readFallbackFile(const QString& fileName) const {
    QFile file(fallbackPath(fileName));
    if (!file.exists() || !file.open(QIODevice::ReadOnly)) {
        return std::nullopt;
    }
    return file.readAll();
}

void SecretStore::removeFallbackFile(const QString& fileName) const {
    QFile::remove(fallbackPath(fileName));
}

bool SecretStore::saveSecret(const QString& key, const QString& fallbackFileName, const QByteArray& payload) {
#ifdef FOLIO_HAS_QTKEYCHAIN
    QKeychain::WritePasswordJob job(QString::fromLatin1(ServiceName));
    job.setAutoDelete(false);
    job.setKey(key);
    job.setBinaryData(payload);

    QEventLoop loop;
    QTimer timer;
    timer.setSingleShot(true);
    bool completed = false;
    QObject::connect(&job, &QKeychain::Job::finished, &loop, [&completed, &loop]() {
        completed = true;
        loop.quit();
    });
    QObject::connect(&timer, &QTimer::timeout, &loop, &QEventLoop::quit);
    timer.start(2500);
    job.start();
    if (!completed) {
        loop.exec();
    }
    if (completed && job.error() == QKeychain::NoError) {
        removeFallbackFile(fallbackFileName);
        return true;
    }
#else
    Q_UNUSED(key)
#endif
    return writeFallbackFile(fallbackFileName, payload);
}

std::optional<QByteArray> SecretStore::loadSecret(const QString& key, const QString& fallbackFileName) const {
    if (auto local = readFallbackFile(fallbackFileName)) {
        return local;
    }
#ifdef FOLIO_HAS_QTKEYCHAIN
    QKeychain::ReadPasswordJob job(QString::fromLatin1(ServiceName));
    job.setAutoDelete(false);
    job.setKey(key);

    QEventLoop loop;
    QTimer timer;
    timer.setSingleShot(true);
    bool completed = false;
    QObject::connect(&job, &QKeychain::Job::finished, &loop, [&completed, &loop]() {
        completed = true;
        loop.quit();
    });
    QObject::connect(&timer, &QTimer::timeout, &loop, &QEventLoop::quit);
    timer.start(2500);
    job.start();
    if (!completed) {
        loop.exec();
    }
    if (completed && job.error() == QKeychain::NoError) {
        const QByteArray data = job.binaryData();
        if (!data.isEmpty()) {
            return data;
        }
    }
#else
    Q_UNUSED(key)
#endif
    return std::nullopt;
}

void SecretStore::clearSecret(const QString& key, const QString& fallbackFileName) {
    removeFallbackFile(fallbackFileName);
#ifdef FOLIO_HAS_QTKEYCHAIN
    QKeychain::DeletePasswordJob job(QString::fromLatin1(ServiceName));
    job.setAutoDelete(false);
    job.setKey(key);

    QEventLoop loop;
    QTimer timer;
    timer.setSingleShot(true);
    bool completed = false;
    QObject::connect(&job, &QKeychain::Job::finished, &loop, [&completed, &loop]() {
        completed = true;
        loop.quit();
    });
    QObject::connect(&timer, &QTimer::timeout, &loop, &QEventLoop::quit);
    timer.start(2000);
    job.start();
    if (!completed) {
        loop.exec();
    }
#else
    Q_UNUSED(key)
#endif
}

} // namespace folio
