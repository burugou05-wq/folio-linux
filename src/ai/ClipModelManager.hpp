#pragma once

#include <QString>
#include <QVector>

#include <atomic>
#include <functional>

namespace folio {

struct ModelFileSpec {
    QString fileName;
    QString downloadUrl;
    qint64 expectedBytes = 0;
    QString expectedSha256;
};

class ClipModelManager {
public:
    static constexpr const char* ModelId = "clip-japanese-base-v2-onnx";
    static constexpr const char* LicenseSummary =
        "Apache License 2.0 (Model: LY Corporation / ONNX: AUXOUT-TEAM) & MIT (Tokenizer: rinna)";

    static QVector<ModelFileSpec> requiredFiles();

    explicit ClipModelManager(QString explicitDirectory = {});

    QString modelsDirectory() const { return m_modelsDirectory; }
    QString visionModelPath() const;
    QString textModelPath() const;
    QString tokenizerModelPath() const;
    QString configPath() const;

    bool isReady() const;
    static bool hasAllFiles(const QString& directory);
    bool verifyChecksums(QString* errorOut = nullptr) const;

    bool ensureModelsDownloaded(
        const std::function<void(const QString& message, double progress)>& progressCb = nullptr,
        std::atomic<bool>* cancelFlag = nullptr,
        QString* errorOut = nullptr) const;

private:
    QString m_modelsDirectory;
    static QString computeFileSha256Hex(const QString& filePath);
};

} // namespace folio
