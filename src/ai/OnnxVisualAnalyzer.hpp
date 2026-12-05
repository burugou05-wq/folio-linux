#pragma once

#include "ai/ClipModelManager.hpp"
#include "ai/SentencePieceFallback.hpp"
#include "core/ArtworkModels.hpp"

#include <QImage>
#include <QMutex>
#include <QPair>
#include <QString>
#include <QVector>

#include <memory>
#include <optional>

namespace folio {

class OnnxVisualAnalyzer {
public:
    explicit OnnxVisualAnalyzer(ClipModelManager modelManager = ClipModelManager());
    ~OnnxVisualAnalyzer();

    OnnxVisualAnalyzer(const OnnxVisualAnalyzer&) = delete;
    OnnxVisualAnalyzer& operator=(const OnnxVisualAnalyzer&) = delete;

    const ClipModelManager& modelManager() const { return m_modelManager; }
    bool isSemanticModelReady() const;
    bool isOnnxRuntimeAvailable() const;
    QString activeExecutionProvider() const;

    std::optional<VisualAnalysis> analyzeImageFile(const QString& filePath);
    std::optional<VisualAnalysis> analyzeImage(const QImage& image);
    QVector<float> encodeTextQuery(const QString& query);

    static float cosineSimilarity(const QVector<float>& lhs, const QVector<float>& rhs);

private:
    static constexpr int ImageSize = 224;
    static constexpr int MaxTextLength = 77;
    static constexpr int64_t ClsTokenId = 4;

    struct Impl;
    std::unique_ptr<Impl> m_impl;
    ClipModelManager m_modelManager;
    QMutex m_initMutex;
    QMutex m_visionMutex;
    QMutex m_textMutex;
    QHash<QString, QVector<float>> m_queryCache;
    QVector<QPair<QString, QVector<float>>> m_conceptEmbeddings;
    bool m_conceptsComputed = false;

    bool ensureSessionsLoaded();
    void ensureConceptEmbeddingsLocked();
    QVector<float> runVisionInference(const QImage& image);
    QVector<float> runTextInference(const QString& lowerText);
    static QVector<float> l2Normalize(const QVector<float>& vec);
};

} // namespace folio
