#pragma once

#include <QString>

#include <optional>

namespace folio {

class SecretStore {
public:
    explicit SecretStore(QString fallbackDir);

    bool saveSecret(const QString& key, const QString& fallbackFileName, const QByteArray& payload);
    std::optional<QByteArray> loadSecret(const QString& key, const QString& fallbackFileName) const;
    void clearSecret(const QString& key, const QString& fallbackFileName);

private:
    QString m_fallbackDir;
    static constexpr const char* ServiceName = "io.github.burugou05.folio";

    QString fallbackPath(const QString& fileName) const;
    bool writeFallbackFile(const QString& fileName, const QByteArray& payload) const;
    std::optional<QByteArray> readFallbackFile(const QString& fileName) const;
    void removeFallbackFile(const QString& fileName) const;
};

} // namespace folio
