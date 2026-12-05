#include "ai/ClipModelManager.hpp"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSaveFile>
#include <QStandardPaths>
#include <QTimer>

namespace folio {

QVector<ModelFileSpec> ClipModelManager::requiredFiles() {
    return {
        {
            QStringLiteral("vision_model_q4f16.onnx"),
            QStringLiteral("https://huggingface.co/AUXOUT-TEAM/clip-japanese-base-v2-onnx/resolve/main/onnx/vision_model_q4f16.onnx"),
            47651034LL,
            QStringLiteral("ef224e6127d6b66e79eab7ec2b4245acfa9ca070f0c66dbb27e93732bf09a76f")
        },
        {
            QStringLiteral("text_model_q4f16.onnx"),
            QStringLiteral("https://huggingface.co/AUXOUT-TEAM/clip-japanese-base-v2-onnx/resolve/main/onnx/text_model_q4f16.onnx"),
            94564770LL,
            QStringLiteral("653d6e3393d4c989cee268a5280fccd96dab1f6a93223e56bcb6cb9757503cb6")
        },
        {
            QStringLiteral("config.json"),
            QStringLiteral("https://huggingface.co/AUXOUT-TEAM/clip-japanese-base-v2-onnx/resolve/main/config.json"),
            704LL,
            QStringLiteral("7c07e5ca8f43d043a4d994806098387c53e6ae0b130ede9e57e6dc4c4ec62493")
        },
        {
            QStringLiteral("spiece.model"),
            QStringLiteral("https://huggingface.co/line-corporation/clip-japanese-base-v2/resolve/main/spiece.model"),
            805634LL,
            QStringLiteral("b5cbdfa8aa7c54c8c5af85b78c309c54a5f2749a20468bf6f60eee007fe6fec1")
        }
    };
}

ClipModelManager::ClipModelManager(QString explicitDirectory) {
    if (!explicitDirectory.trimmed().isEmpty()) {
        m_modelsDirectory = explicitDirectory.trimmed();
        return;
    }

    QStringList candidateDirs;
    if (!QCoreApplication::applicationDirPath().isEmpty()) {
        candidateDirs.append(QDir(QCoreApplication::applicationDirPath())
            .filePath(QStringLiteral("Models/%1").arg(QString::fromLatin1(ModelId))));
    }
    const QStringList sysDataDirs = QStandardPaths::standardLocations(QStandardPaths::GenericDataLocation);
    for (const QString& dir : sysDataDirs) {
        candidateDirs.append(QDir(dir).filePath(QStringLiteral("folio-linux/Models/%1").arg(QString::fromLatin1(ModelId))));
    }

    for (const QString& dir : candidateDirs) {
        if (hasAllFiles(dir)) {
            m_modelsDirectory = dir;
            return;
        }
    }

    const QString userData = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
    m_modelsDirectory = QDir(userData).filePath(QStringLiteral("Folio/Models/%1").arg(QString::fromLatin1(ModelId)));
}

QString ClipModelManager::visionModelPath() const {
    return QDir(m_modelsDirectory).filePath(QStringLiteral("vision_model_q4f16.onnx"));
}

QString ClipModelManager::textModelPath() const {
    return QDir(m_modelsDirectory).filePath(QStringLiteral("text_model_q4f16.onnx"));
}

QString ClipModelManager::tokenizerModelPath() const {
    return QDir(m_modelsDirectory).filePath(QStringLiteral("spiece.model"));
}

QString ClipModelManager::configPath() const {
    return QDir(m_modelsDirectory).filePath(QStringLiteral("config.json"));
}

bool ClipModelManager::hasAllFiles(const QString& directory) {
    if (!QDir(directory).exists()) return false;
    for (const ModelFileSpec& spec : requiredFiles()) {
        const QFileInfo fi(QDir(directory).filePath(spec.fileName));
        if (!fi.exists() || fi.size() != spec.expectedBytes) {
            return false;
        }
    }
    return true;
}

bool ClipModelManager::isReady() const {
    return hasAllFiles(m_modelsDirectory);
}

QString ClipModelManager::computeFileSha256Hex(const QString& filePath) {
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) return {};
    QCryptographicHash hash(QCryptographicHash::Sha256);
    if (!hash.addData(&file)) return {};
    return QString::fromLatin1(hash.result().toHex()).toLower();
}

bool ClipModelManager::verifyChecksums(QString* errorOut) const {
    if (!hasAllFiles(m_modelsDirectory)) {
        if (errorOut) *errorOut = QStringLiteral("必要なモデルファイルが不足しています。");
        return false;
    }
    for (const ModelFileSpec& spec : requiredFiles()) {
        const QString path = QDir(m_modelsDirectory).filePath(spec.fileName);
        const QString actual = computeFileSha256Hex(path);
        if (actual != spec.expectedSha256.toLower()) {
            if (errorOut) *errorOut = QStringLiteral("モデル %1 の SHA-256 検証に失敗しました。").arg(spec.fileName);
            return false;
        }
    }
    return true;
}

bool ClipModelManager::ensureModelsDownloaded(
    const std::function<void(const QString& message, double progress)>& progressCb,
    std::atomic<bool>* cancelFlag,
    QString* errorOut) const {
    if (isReady()) {
        if (progressCb) progressCb(QStringLiteral("AI検索モデルの準備が完了しています"), 1.0);
        return true;
    }

    if (!QDir().mkpath(m_modelsDirectory)) {
        if (errorOut) *errorOut = QStringLiteral("モデル保存フォルダを作成できませんでした。");
        return false;
    }

    const QVector<ModelFileSpec> specs = requiredFiles();
    qint64 totalBytes = 0;
    for (const auto& s : specs) totalBytes += s.expectedBytes;
    qint64 completedBytes = 0;

    QNetworkAccessManager nam;

    for (const ModelFileSpec& spec : specs) {
        if (cancelFlag && cancelFlag->load()) {
            if (errorOut) *errorOut = QStringLiteral("キャンセルされました。");
            return false;
        }

        const QString destPath = QDir(m_modelsDirectory).filePath(spec.fileName);
        if (QFileInfo::exists(destPath) && QFileInfo(destPath).size() == spec.expectedBytes) {
            if (computeFileSha256Hex(destPath) == spec.expectedSha256.toLower()) {
                completedBytes += spec.expectedBytes;
                continue;
            }
        }

        const QString tempPath = destPath + QStringLiteral(".download.tmp");
        QFile::remove(tempPath);
        QFile outFile(tempPath);
        if (!outFile.open(QIODevice::WriteOnly)) {
            if (errorOut) *errorOut = QStringLiteral("一時ファイルを開けませんでした: %1").arg(outFile.errorString());
            return false;
        }

        QNetworkRequest req{QUrl(spec.downloadUrl)};
        req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
        req.setTransferTimeout(180000);
        req.setRawHeader("User-Agent", "Folio-Linux/1.0.0");

        QNetworkReply* reply = nam.get(req);
        QCryptographicHash hasher(QCryptographicHash::Sha256);
        bool aborted = false;
        bool writeFailed = false;

        QEventLoop loop;
        QTimer cancelPoller;
        cancelPoller.setInterval(100);
        if (cancelFlag) {
            QObject::connect(&cancelPoller, &QTimer::timeout, &loop, [&]() {
                if (cancelFlag->load()) {
                    aborted = true;
                    reply->abort();
                }
            });
            cancelPoller.start();
        }

        QObject::connect(reply, &QNetworkReply::readyRead, &loop, [&]() {
            const QByteArray chunk = reply->readAll();
            if (!chunk.isEmpty()) {
                hasher.addData(chunk);
                if (outFile.write(chunk) != chunk.size()) {
                    writeFailed = true;
                    reply->abort();
                    return;
                }
                completedBytes += chunk.size();
                if (progressCb && totalBytes > 0) {
                    const double ratio = qBound(0.0, static_cast<double>(completedBytes) / totalBytes, 1.0);
                    progressCb(QStringLiteral("AI検索モデルを取得しています (%1)...").arg(spec.fileName), ratio);
                }
            }
        });

        QObject::connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
        loop.exec();
        cancelPoller.stop();

        const QByteArray tail = reply->readAll();
        if (!tail.isEmpty() && !writeFailed) {
            hasher.addData(tail);
            if (outFile.write(tail) != tail.size()) writeFailed = true;
        }
        outFile.close();

        const int httpCode = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const auto netErr = reply->error();
        const QString errStr = reply->errorString();
        reply->deleteLater();

        if (aborted || (cancelFlag && cancelFlag->load())) {
            QFile::remove(tempPath);
            if (errorOut) *errorOut = QStringLiteral("キャンセルされました。");
            return false;
        }
        if (writeFailed || netErr != QNetworkReply::NoError || httpCode < 200 || httpCode >= 300) {
            QFile::remove(tempPath);
            if (errorOut) {
                *errorOut = QStringLiteral("モデル %1 のダウンロードに失敗しました (%2)").arg(spec.fileName, errStr);
            }
            return false;
        }

        const QString actualSha = QString::fromLatin1(hasher.result().toHex()).toLower();
        if (actualSha != spec.expectedSha256.toLower()) {
            QFile::remove(tempPath);
            if (errorOut) {
                *errorOut = QStringLiteral("モデル %1 の SHA-256 検証に失敗しました。").arg(spec.fileName);
            }
            return false;
        }

        QFile::remove(destPath);
        if (!QFile::rename(tempPath, destPath)) {
            QFile::remove(tempPath);
            if (errorOut) *errorOut = QStringLiteral("モデルファイルの配置に失敗しました: %1").arg(destPath);
            return false;
        }
    }

    if (progressCb) {
        progressCb(QStringLiteral("AI検索モデルの準備が完了しました"), 1.0);
    }
    return true;
}

} // namespace folio
