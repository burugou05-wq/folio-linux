#include "ai/OnnxVisualAnalyzer.hpp"
#include "ai/ColorProfileExtractor.hpp"
#include "storage/ThumbnailCache.hpp"

#include <QLibrary>
#include <QMutexLocker>
#include <QThread>

#include <algorithm>
#include <cmath>
#include <cstring>

#include <onnxruntime_c_api.h>

#ifdef FOLIO_HAS_SYSTEM_SENTENCEPIECE
#include <sentencepiece_processor.h>
#endif

namespace folio {

namespace {

constexpr float kClipMean[3] = {0.48145466f, 0.4578275f, 0.40821073f};
constexpr float kClipStd[3] = {0.26862954f, 0.26130258f, 0.27577711f};

struct ZeroShotConcept {
    const char* label;
    const char* prompt;
};

constexpr ZeroShotConcept kZeroShotConcepts[] = {
    {"夜空", "青い夜空や星空のイラスト"},
    {"青空", "青空と白い雲のイラスト"},
    {"夕焼け", "夕焼けや夕暮れの空"},
    {"海", "海や水辺のイラスト"},
    {"森", "森や自然や木の風景"},
    {"花", "花や桜のイラスト"},
    {"街並み", "都市や街並みや建物の背景"},
    {"室内", "部屋や室内のイラスト"},
    {"人物", "キャラクターや人物のイラスト"},
    {"少女", "女の子のイラスト"},
    {"少年", "男の子のイラスト"},
    {"猫", "猫のイラスト"},
    {"動物", "動物や鳥のイラスト"},
    {"スイーツ", "食べ物やスイーツやカフェ"},
    {"モノクロ", "モノクロ白黒のイラストや線画"},
    {"透明感", "透明感のある爽やかなイラスト"},
    {"淡い雰囲気", "淡いパステルカラーの優しいイラスト"},
    {"暗い雰囲気", "暗く落ち着いたダークな雰囲気のイラスト"},
    {"ファンタジー", "魔法や剣のあるファンタジーイラスト"},
    {"サイバー", "サイバーやメカやSFのイラスト"}
};

QVector<float> makeLetterboxClipTensor(const QImage& source) {
    constexpr int S = 224;
    const QImage rgba = source.convertToFormat(QImage::Format_RGBA8888);
    const int srcW = rgba.width();
    const int srcH = rgba.height();

    const double scale = std::min(static_cast<double>(S) / srcW, static_cast<double>(S) / srcH);
    const int drawW = std::max(1, static_cast<int>(std::llround(srcW * scale)));
    const int drawH = std::max(1, static_cast<int>(std::llround(srcH * scale)));
    const int padX = (S - drawW) / 2;
    const int padY = (S - drawH) / 2;

    const float padR = (0.5f - kClipMean[0]) / kClipStd[0];
    const float padG = (0.5f - kClipMean[1]) / kClipStd[1];
    const float padB = (0.5f - kClipMean[2]) / kClipStd[2];

    QVector<float> tensor(3 * S * S);
    float* chR = tensor.data();
    float* chG = tensor.data() + S * S;
    float* chB = tensor.data() + 2 * S * S;

    for (int y = 0; y < S; ++y) {
        for (int x = 0; x < S; ++x) {
            const int idx = y * S + x;
            if (x < padX || x >= padX + drawW || y < padY || y >= padY + drawH) {
                chR[idx] = padR;
                chG[idx] = padG;
                chB[idx] = padB;
                continue;
            }
            const int sx = std::clamp(static_cast<int>((x - padX + 0.5) * srcW / drawW), 0, srcW - 1);
            const int sy = std::clamp(static_cast<int>((y - padY + 0.5) * srcH / drawH), 0, srcH - 1);
            const uchar* px = rgba.constScanLine(sy) + sx * 4;

            const float a = px[3] / 255.0f;
            float r = px[0] / 255.0f;
            float g = px[1] / 255.0f;
            float b = px[2] / 255.0f;

            if (a < 1.0f) {
                // Composite over white for clean illustration edges
                r = std::clamp(r * a + (1.0f - a), 0.0f, 1.0f);
                g = std::clamp(g * a + (1.0f - a), 0.0f, 1.0f);
                b = std::clamp(b * a + (1.0f - a), 0.0f, 1.0f);
            }

            chR[idx] = (r - kClipMean[0]) / kClipStd[0];
            chG[idx] = (g - kClipMean[1]) / kClipStd[1];
            chB[idx] = (b - kClipMean[2]) / kClipStd[2];
        }
    }
    return tensor;
}

} // namespace

struct OnnxVisualAnalyzer::Impl {
    QLibrary ortLib;
    const OrtApi* ort = nullptr;
    OrtEnv* env = nullptr;
    OrtSessionOptions* sessionOpts = nullptr;
    OrtSession* visionSession = nullptr;
    OrtSession* textSession = nullptr;
    OrtMemoryInfo* cpuMemInfo = nullptr;
    OrtAllocator* defaultAllocator = nullptr;

    QString visionInputName;
    QString visionOutputName;
    QStringList textInputNames;
    QString textOutputName;
    QString providerName = QStringLiteral("未初期化");

#ifdef FOLIO_HAS_SYSTEM_SENTENCEPIECE
    sentencepiece::SentencePieceProcessor spProcessor;
    bool spLoaded = false;
#else
    SentencePieceFallback spFallback;
#endif

    bool loadLibrary() {
        if (ort) return true;
        using GetApiBaseFn = const OrtApiBase* (*)();
        GetApiBaseFn getBase = nullptr;

#ifdef FOLIO_LINKED_ONNXRUNTIME
        getBase = &OrtGetApiBase;
#else
        const QStringList candidates = {
            QStringLiteral("onnxruntime"),
            QStringLiteral("libonnxruntime.so"),
            QStringLiteral("libonnxruntime.so.1")
        };
        for (const QString& name : candidates) {
            ortLib.setFileName(name);
            if (ortLib.load()) {
                getBase = reinterpret_cast<GetApiBaseFn>(ortLib.resolve("OrtGetApiBase"));
                if (getBase) break;
                ortLib.unload();
            }
        }
#endif
        if (!getBase) {
            providerName = QStringLiteral("ONNX Runtime 未導入（色調検索のみ有効）");
            return false;
        }

        const OrtApiBase* base = getBase();
        if (!base) return false;

        // Request an API version <= compiled ORT_API_VERSION that every runtime >= 1.14 supports
        for (uint32_t ver : {17u, 14u, 12u}) {
            ort = base->GetApi(ver);
            if (ort) break;
        }
        if (!ort) {
            providerName = QStringLiteral("ONNX Runtime ABI 非互換");
            return false;
        }
        return true;
    }

    void releaseAll() {
        if (!ort) return;
        if (visionSession) { ort->ReleaseSession(visionSession); visionSession = nullptr; }
        if (textSession) { ort->ReleaseSession(textSession); textSession = nullptr; }
        if (sessionOpts) { ort->ReleaseSessionOptions(sessionOpts); sessionOpts = nullptr; }
        if (cpuMemInfo) { ort->ReleaseMemoryInfo(cpuMemInfo); cpuMemInfo = nullptr; }
        if (env) { ort->ReleaseEnv(env); env = nullptr; }
    }
};

OnnxVisualAnalyzer::OnnxVisualAnalyzer(ClipModelManager modelManager)
    : m_impl(std::make_unique<Impl>())
    , m_modelManager(std::move(modelManager)) {}

OnnxVisualAnalyzer::~OnnxVisualAnalyzer() {
    m_impl->releaseAll();
}

bool OnnxVisualAnalyzer::isOnnxRuntimeAvailable() const {
    return m_impl->loadLibrary();
}

bool OnnxVisualAnalyzer::isSemanticModelReady() const {
    return m_modelManager.isReady() && const_cast<OnnxVisualAnalyzer*>(this)->isOnnxRuntimeAvailable();
}

QString OnnxVisualAnalyzer::activeExecutionProvider() const {
    return m_impl->providerName;
}

bool OnnxVisualAnalyzer::ensureSessionsLoaded() {
    if (!m_modelManager.isReady()) return false;
    QMutexLocker locker(&m_initMutex);
    if (m_impl->visionSession && m_impl->textSession) {
        return true;
    }
    if (!m_impl->loadLibrary()) {
        return false;
    }

    const OrtApi* ort = m_impl->ort;

#ifdef FOLIO_HAS_SYSTEM_SENTENCEPIECE
    if (!m_impl->spLoaded) {
        const auto status = m_impl->spProcessor.Load(m_modelManager.tokenizerModelPath().toStdString());
        if (!status.ok()) {
            return false;
        }
        m_impl->spLoaded = true;
    }
#else
    if (!m_impl->spFallback.isLoaded()) {
        if (!m_impl->spFallback.load(m_modelManager.tokenizerModelPath())) {
            return false;
        }
    }
#endif

    auto check = [ort](OrtStatus* st) -> bool {
        if (!st) return true;
        ort->ReleaseStatus(st);
        return false;
    };

    if (!m_impl->env) {
        if (!check(ort->CreateEnv(ORT_LOGGING_LEVEL_WARNING, "FolioLinux", &m_impl->env))) {
            return false;
        }
    }
    if (!m_impl->cpuMemInfo) {
        if (!check(ort->CreateCpuMemoryInfo(OrtArenaAllocator, OrtMemTypeDefault, &m_impl->cpuMemInfo))) {
            return false;
        }
    }
    if (!m_impl->defaultAllocator) {
        if (!check(ort->GetAllocatorWithDefaultOptions(&m_impl->defaultAllocator))) {
            return false;
        }
    }
    if (!m_impl->sessionOpts) {
        if (!check(ort->CreateSessionOptions(&m_impl->sessionOpts))) {
            return false;
        }
        const int threads = qBound(1, QThread::idealThreadCount() / 2, 8);
        ort->SetIntraOpNumThreads(m_impl->sessionOpts, threads);
        ort->SetSessionGraphOptimizationLevel(m_impl->sessionOpts, ORT_ENABLE_ALL);
    }

    const QByteArray visionPath = m_modelManager.visionModelPath().toUtf8();
    const QByteArray textPath = m_modelManager.textModelPath().toUtf8();

    if (!m_impl->visionSession) {
        if (!check(ort->CreateSession(m_impl->env, visionPath.constData(), m_impl->sessionOpts, &m_impl->visionSession))) {
            return false;
        }
        char* inName = nullptr;
        char* outName = nullptr;
        if (check(ort->SessionGetInputName(m_impl->visionSession, 0, m_impl->defaultAllocator, &inName)) && inName) {
            m_impl->visionInputName = QString::fromUtf8(inName);
            ort->AllocatorFree(m_impl->defaultAllocator, inName);
        }
        if (check(ort->SessionGetOutputName(m_impl->visionSession, 0, m_impl->defaultAllocator, &outName)) && outName) {
            m_impl->visionOutputName = QString::fromUtf8(outName);
            ort->AllocatorFree(m_impl->defaultAllocator, outName);
        }
    }

    if (!m_impl->textSession) {
        if (!check(ort->CreateSession(m_impl->env, textPath.constData(), m_impl->sessionOpts, &m_impl->textSession))) {
            return false;
        }
        size_t inCount = 0;
        ort->SessionGetInputCount(m_impl->textSession, &inCount);
        m_impl->textInputNames.clear();
        for (size_t i = 0; i < inCount; ++i) {
            char* name = nullptr;
            if (check(ort->SessionGetInputName(m_impl->textSession, i, m_impl->defaultAllocator, &name)) && name) {
                m_impl->textInputNames.append(QString::fromUtf8(name));
                ort->AllocatorFree(m_impl->defaultAllocator, name);
            }
        }
        char* outName = nullptr;
        if (check(ort->SessionGetOutputName(m_impl->textSession, 0, m_impl->defaultAllocator, &outName)) && outName) {
            m_impl->textOutputName = QString::fromUtf8(outName);
            ort->AllocatorFree(m_impl->defaultAllocator, outName);
        }
    }

    m_impl->providerName = QStringLiteral("CPU (ONNX Runtime)");
    return true;
}

QVector<float> OnnxVisualAnalyzer::runVisionInference(const QImage& image) {
    if (!m_impl->visionSession || m_impl->visionInputName.isEmpty() || m_impl->visionOutputName.isEmpty()) {
        return {};
    }
    const OrtApi* ort = m_impl->ort;
    QVector<float> tensorData = makeLetterboxClipTensor(image);
    const int64_t dims[4] = {1, 3, ImageSize, ImageSize};

    OrtValue* inputTensor = nullptr;
    OrtStatus* st = ort->CreateTensorWithDataAsOrtValue(
        m_impl->cpuMemInfo,
        tensorData.data(),
        static_cast<size_t>(tensorData.size()) * sizeof(float),
        dims,
        4,
        ONNX_TENSOR_ELEMENT_DATA_TYPE_FLOAT,
        &inputTensor);
    if (st || !inputTensor) {
        if (st) ort->ReleaseStatus(st);
        return {};
    }

    const QByteArray inNameUtf8 = m_impl->visionInputName.toUtf8();
    const QByteArray outNameUtf8 = m_impl->visionOutputName.toUtf8();
    const char* inputNames[1] = {inNameUtf8.constData()};
    const char* outputNames[1] = {outNameUtf8.constData()};
    OrtValue* outputTensor = nullptr;

    st = ort->Run(
        m_impl->visionSession,
        nullptr,
        inputNames,
        &inputTensor,
        1,
        outputNames,
        1,
        &outputTensor);
    ort->ReleaseValue(inputTensor);

    if (st || !outputTensor) {
        if (st) ort->ReleaseStatus(st);
        return {};
    }

    float* outData = nullptr;
    QVector<float> result;
    if (!ort->GetTensorMutableData(outputTensor, reinterpret_cast<void**>(&outData)) && outData) {
        OrtTensorTypeAndShapeInfo* shapeInfo = nullptr;
        if (!ort->GetTensorTypeAndShape(outputTensor, &shapeInfo) && shapeInfo) {
            size_t elemCount = 0;
            ort->GetTensorShapeElementCount(shapeInfo, &elemCount);
            ort->ReleaseTensorTypeAndShapeInfo(shapeInfo);
            if (elemCount > 0 && elemCount <= 4096) {
                result.resize(static_cast<int>(elemCount));
                std::memcpy(result.data(), outData, elemCount * sizeof(float));
            }
        }
    }
    ort->ReleaseValue(outputTensor);
    return l2Normalize(result);
}

QVector<float> OnnxVisualAnalyzer::runTextInference(const QString& lowerText) {
    if (!m_impl->textSession || m_impl->textInputNames.isEmpty() || m_impl->textOutputName.isEmpty()) {
        return {};
    }
    const OrtApi* ort = m_impl->ort;

    QVector<int> tokenIds;
#ifdef FOLIO_HAS_SYSTEM_SENTENCEPIECE
    std::vector<int> spIds;
    m_impl->spProcessor.Encode(lowerText.toStdString(), &spIds);
    for (int id : spIds) tokenIds.append(id);
#else
    tokenIds = m_impl->spFallback.encode(lowerText);
#endif

    QVector<int64_t> seq;
    seq.reserve(MaxTextLength);
    seq.append(ClsTokenId);
    for (int i = 0; i < tokenIds.size() && seq.size() < MaxTextLength; ++i) {
        seq.append(static_cast<int64_t>(tokenIds.at(i)));
    }

    const int len = static_cast<int>(seq.size());
    QVector<int64_t> inputIds = seq;
    QVector<int64_t> attentionMask(len, 1);
    QVector<int64_t> positionIds(len);
    for (int i = 0; i < len; ++i) {
        positionIds[i] = i;
    }

    const int64_t dims[2] = {1, len};
    QVector<OrtValue*> inputValues;
    QVector<QByteArray> inputNamesStorage;
    QVector<const char*> inputNamePtrs;

    auto releaseInputs = [&]() {
        for (OrtValue* v : inputValues) {
            if (v) ort->ReleaseValue(v);
        }
    };

    for (const QString& key : m_impl->textInputNames) {
        QVector<int64_t>* srcVec = nullptr;
        if (key.contains(QStringLiteral("input"), Qt::CaseInsensitive)) {
            srcVec = &inputIds;
        } else if (key.contains(QStringLiteral("attention"), Qt::CaseInsensitive)) {
            srcVec = &attentionMask;
        } else if (key.contains(QStringLiteral("position"), Qt::CaseInsensitive)) {
            srcVec = &positionIds;
        }
        if (!srcVec) continue;

        OrtValue* val = nullptr;
        OrtStatus* st = ort->CreateTensorWithDataAsOrtValue(
            m_impl->cpuMemInfo,
            srcVec->data(),
            static_cast<size_t>(srcVec->size()) * sizeof(int64_t),
            dims,
            2,
            ONNX_TENSOR_ELEMENT_DATA_TYPE_INT64,
            &val);
        if (st || !val) {
            if (st) ort->ReleaseStatus(st);
            releaseInputs();
            return {};
        }
        inputValues.append(val);
        inputNamesStorage.append(key.toUtf8());
    }

    for (const QByteArray& b : inputNamesStorage) {
        inputNamePtrs.append(b.constData());
    }

    const QByteArray outNameUtf8 = m_impl->textOutputName.toUtf8();
    const char* outputNames[1] = {outNameUtf8.constData()};
    OrtValue* outputTensor = nullptr;

    OrtStatus* st = ort->Run(
        m_impl->textSession,
        nullptr,
        inputNamePtrs.constData(),
        inputValues.constData(),
        static_cast<size_t>(inputValues.size()),
        outputNames,
        1,
        &outputTensor);
    releaseInputs();

    if (st || !outputTensor) {
        if (st) ort->ReleaseStatus(st);
        return {};
    }

    float* outData = nullptr;
    QVector<float> result;
    if (!ort->GetTensorMutableData(outputTensor, reinterpret_cast<void**>(&outData)) && outData) {
        OrtTensorTypeAndShapeInfo* shapeInfo = nullptr;
        if (!ort->GetTensorTypeAndShape(outputTensor, &shapeInfo) && shapeInfo) {
            size_t elemCount = 0;
            ort->GetTensorShapeElementCount(shapeInfo, &elemCount);
            ort->ReleaseTensorTypeAndShapeInfo(shapeInfo);
            if (elemCount > 0 && elemCount <= 4096) {
                result.resize(static_cast<int>(elemCount));
                std::memcpy(result.data(), outData, elemCount * sizeof(float));
            }
        }
    }
    ort->ReleaseValue(outputTensor);
    return l2Normalize(result);
}

QVector<float> OnnxVisualAnalyzer::encodeTextQuery(const QString& query) {
    const QString normalized = query.trimmed().toLower();
    if (normalized.isEmpty()) return {};

    QMutexLocker locker(&m_textMutex);
    auto it = m_queryCache.constFind(normalized);
    if (it != m_queryCache.constEnd()) {
        return it.value();
    }
    if (!ensureSessionsLoaded()) {
        return {};
    }

    const QVector<float> vec = runTextInference(normalized);
    if (!vec.isEmpty()) {
        if (m_queryCache.size() > 256) {
            m_queryCache.clear();
        }
        m_queryCache.insert(normalized, vec);
    }
    return vec;
}

void OnnxVisualAnalyzer::ensureConceptEmbeddingsLocked() {
    if (m_conceptsComputed) return;
    m_conceptEmbeddings.clear();
    for (const auto& c : kZeroShotConcepts) {
        const QString prompt = QString::fromUtf8(c.prompt).toLower();
        QVector<float> emb;
        {
            QMutexLocker textLock(&m_textMutex);
            auto it = m_queryCache.constFind(prompt);
            if (it != m_queryCache.constEnd()) {
                emb = it.value();
            } else {
                emb = runTextInference(prompt);
                if (!emb.isEmpty()) {
                    m_queryCache.insert(prompt, emb);
                }
            }
        }
        if (!emb.isEmpty()) {
            m_conceptEmbeddings.append({QString::fromUtf8(c.label), emb});
        }
    }
    m_conceptsComputed = true;
}

std::optional<VisualAnalysis> OnnxVisualAnalyzer::analyzeImageFile(const QString& filePath) {
    if (filePath.isEmpty()) return std::nullopt;
    const QImage img = ThumbnailCache::shared().getThumbnailSync(filePath, 512);
    if (img.isNull()) return std::nullopt;
    return analyzeImage(img);
}

std::optional<VisualAnalysis> OnnxVisualAnalyzer::analyzeImage(const QImage& image) {
    if (image.isNull()) return std::nullopt;

    const ColorProfile colorProfile = ColorProfileExtractor::extract(image);
    QVector<float> featureVec;
    QStringList labels;
    QString modelId;

    if (ensureSessionsLoaded()) {
        QMutexLocker vLock(&m_visionMutex);
        featureVec = runVisionInference(image);
        if (!featureVec.isEmpty()) {
            modelId = QString::fromLatin1(ClipModelManager::ModelId);
            ensureConceptEmbeddingsLocked();

            QVector<QPair<QString, float>> scored;
            for (const auto& [label, emb] : m_conceptEmbeddings) {
                const float sim = cosineSimilarity(featureVec, emb);
                if (sim >= 0.21f) {
                    scored.append({label, sim});
                }
            }
            std::sort(scored.begin(), scored.end(), [](const auto& a, const auto& b) {
                return a.second > b.second;
            });
            for (int i = 0; i < std::min<int>(6, scored.size()); ++i) {
                labels.append(scored[i].first);
            }
        }
    }

    VisualAnalysis analysis;
    analysis.labels = labels;
    analysis.colorTags = colorProfile.tags;
    analysis.averageBrightness = colorProfile.brightness;
    analysis.averageSaturation = colorProfile.saturation;
    analysis.featureVector = featureVec;
    analysis.modelId = modelId;
    analysis.analyzedAt = QDateTime::currentDateTimeUtc();
    return analysis;
}

float OnnxVisualAnalyzer::cosineSimilarity(const QVector<float>& lhs, const QVector<float>& rhs) {
    if (lhs.isEmpty() || lhs.size() != rhs.size()) return 0.0f;
    double dot = 0.0;
    double normA = 0.0;
    double normB = 0.0;
    for (int i = 0; i < lhs.size(); ++i) {
        const double a = lhs[i];
        const double b = rhs[i];
        dot += a * b;
        normA += a * a;
        normB += b * b;
    }
    const double denom = std::sqrt(normA) * std::sqrt(normB);
    if (denom <= 1e-8) return 0.0f;
    return static_cast<float>(std::clamp(dot / denom, -1.0, 1.0));
}

QVector<float> OnnxVisualAnalyzer::l2Normalize(const QVector<float>& vec) {
    double sumSq = 0.0;
    for (float v : vec) {
        sumSq += static_cast<double>(v) * v;
    }
    const float norm = static_cast<float>(std::sqrt(sumSq));
    if (norm < 1e-8f) return vec;
    QVector<float> out(vec.size());
    for (int i = 0; i < vec.size(); ++i) {
        out[i] = vec[i] / norm;
    }
    return out;
}

} // namespace folio
