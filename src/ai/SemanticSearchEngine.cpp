#include "ai/SemanticSearchEngine.hpp"
#include "ai/OnnxVisualAnalyzer.hpp"

#include <QHash>
#include <QRegularExpression>
#include <QSet>

#include <algorithm>
#include <cmath>

namespace folio {

namespace {

struct ConceptBridgeEntry {
    QStringList ja;
    QStringList en;
};

const QVector<ConceptBridgeEntry>& conceptBridge() {
    static const QVector<ConceptBridgeEntry> entries = {
        {{QStringLiteral("夜"), QStringLiteral("夜空"), QStringLiteral("夜景"), QStringLiteral("深夜"), QStringLiteral("星空"), QStringLiteral("月夜")},
         {QStringLiteral("night"), QStringLiteral("nightsky"), QStringLiteral("starry"), QStringLiteral("moon"), QStringLiteral("dark"), QStringLiteral("sky"), QStringLiteral("outdoor"), QStringLiteral("夜"), QStringLiteral("暗い")}},
        {{QStringLiteral("空"), QStringLiteral("青空"), QStringLiteral("雲"), QStringLiteral("夕焼け"), QStringLiteral("夕暮れ")},
         {QStringLiteral("sky"), QStringLiteral("cloud"), QStringLiteral("clouds"), QStringLiteral("sunset"), QStringLiteral("sunrise"), QStringLiteral("outdoor"), QStringLiteral("blue"), QStringLiteral("青"), QStringLiteral("水色")}},
        {{QStringLiteral("海"), QStringLiteral("水"), QStringLiteral("水中"), QStringLiteral("水面"), QStringLiteral("浜辺"), QStringLiteral("夏")},
         {QStringLiteral("sea"), QStringLiteral("ocean"), QStringLiteral("water"), QStringLiteral("beach"), QStringLiteral("wave"), QStringLiteral("coast"), QStringLiteral("blue"), QStringLiteral("水色"), QStringLiteral("青")}},
        {{QStringLiteral("森"), QStringLiteral("木"), QStringLiteral("自然"), QStringLiteral("森林"), QStringLiteral("植物"), QStringLiteral("花"), QStringLiteral("桜")},
         {QStringLiteral("forest"), QStringLiteral("tree"), QStringLiteral("trees"), QStringLiteral("plant"), QStringLiteral("flower"), QStringLiteral("blossom"), QStringLiteral("leaf"), QStringLiteral("nature"), QStringLiteral("green"), QStringLiteral("緑")}},
        {{QStringLiteral("街"), QStringLiteral("都市"), QStringLiteral("建物"), QStringLiteral("背景"), QStringLiteral("室内"), QStringLiteral("部屋")},
         {QStringLiteral("city"), QStringLiteral("building"), QStringLiteral("architecture"), QStringLiteral("street"), QStringLiteral("room"), QStringLiteral("interior"), QStringLiteral("urban")}},
        {{QStringLiteral("人物"), QStringLiteral("女の子"), QStringLiteral("男の子"), QStringLiteral("キャラクター"), QStringLiteral("顔"), QStringLiteral("ポートレート"), QStringLiteral("立ち絵")},
         {QStringLiteral("person"), QStringLiteral("portrait"), QStringLiteral("face"), QStringLiteral("human"), QStringLiteral("girl"), QStringLiteral("boy"), QStringLiteral("character"), QStringLiteral("people")}},
        {{QStringLiteral("猫"), QStringLiteral("ねこ"), QStringLiteral("動物"), QStringLiteral("犬"), QStringLiteral("鳥")},
         {QStringLiteral("cat"), QStringLiteral("feline"), QStringLiteral("animal"), QStringLiteral("dog"), QStringLiteral("bird"), QStringLiteral("pet"), QStringLiteral("wildlife")}},
        {{QStringLiteral("食べ物"), QStringLiteral("料理"), QStringLiteral("スイーツ"), QStringLiteral("お菓子"), QStringLiteral("カフェ")},
         {QStringLiteral("food"), QStringLiteral("dish"), QStringLiteral("dessert"), QStringLiteral("cake"), QStringLiteral("drink"), QStringLiteral("coffee"), QStringLiteral("fruit")}},
        {{QStringLiteral("モノクロ"), QStringLiteral("白黒"), QStringLiteral("線画"), QStringLiteral("ラフ"), QStringLiteral("スケッチ")},
         {QStringLiteral("monochrome"), QStringLiteral("sketch"), QStringLiteral("drawing"), QStringLiteral("illustration"), QStringLiteral("art"), QStringLiteral("black"), QStringLiteral("white"), QStringLiteral("モノクロ")}},
        {{QStringLiteral("イラスト"), QStringLiteral("絵"), QStringLiteral("アート"), QStringLiteral("絵画")},
         {QStringLiteral("illustration"), QStringLiteral("art"), QStringLiteral("painting"), QStringLiteral("drawing"), QStringLiteral("anime"), QStringLiteral("cartoon")}},
        {{QStringLiteral("赤"), QStringLiteral("紅"), QStringLiteral("炎"), QStringLiteral("朱")},
         {QStringLiteral("red"), QStringLiteral("crimson"), QStringLiteral("fire"), QStringLiteral("flame"), QStringLiteral("赤"), QStringLiteral("暖色")}},
        {{QStringLiteral("青"), QStringLiteral("蒼"), QStringLiteral("藍"), QStringLiteral("紺"), QStringLiteral("青い")},
         {QStringLiteral("blue"), QStringLiteral("azure"), QStringLiteral("indigo"), QStringLiteral("cyan"), QStringLiteral("青"), QStringLiteral("水色"), QStringLiteral("寒色")}},
        {{QStringLiteral("緑"), QStringLiteral("翠"), QStringLiteral("みどり")},
         {QStringLiteral("green"), QStringLiteral("emerald"), QStringLiteral("forest"), QStringLiteral("緑")}},
        {{QStringLiteral("黄"), QStringLiteral("金"), QStringLiteral("光")},
         {QStringLiteral("yellow"), QStringLiteral("gold"), QStringLiteral("bright"), QStringLiteral("light"), QStringLiteral("黄"), QStringLiteral("明るい")}},
        {{QStringLiteral("紫"), QStringLiteral("バイオレット")},
         {QStringLiteral("purple"), QStringLiteral("violet"), QStringLiteral("lavender"), QStringLiteral("紫")}},
        {{QStringLiteral("ピンク"), QStringLiteral("桃"), QStringLiteral("桜色"), QStringLiteral("淡いピンク")},
         {QStringLiteral("pink"), QStringLiteral("rose"), QStringLiteral("sakura"), QStringLiteral("桃"), QStringLiteral("淡い")}},
        {{QStringLiteral("暗い"), QStringLiteral("ダーク"), QStringLiteral("闇"), QStringLiteral("影"), QStringLiteral("暗い雰囲気")},
         {QStringLiteral("dark"), QStringLiteral("shadow"), QStringLiteral("night"), QStringLiteral("暗い"), QStringLiteral("夜")}},
        {{QStringLiteral("明るい"), QStringLiteral("爽やか"), QStringLiteral("透明感")},
         {QStringLiteral("bright"), QStringLiteral("light"), QStringLiteral("clear"), QStringLiteral("vivid"), QStringLiteral("明るい"), QStringLiteral("鮮やか"), QStringLiteral("水色"), QStringLiteral("淡い")}},
        {{QStringLiteral("淡い"), QStringLiteral("パステル"), QStringLiteral("優しい"), QStringLiteral("柔らか")},
         {QStringLiteral("pastel"), QStringLiteral("soft"), QStringLiteral("pale"), QStringLiteral("淡い")}},
        {{QStringLiteral("ファンタジー"), QStringLiteral("魔法"), QStringLiteral("剣"), QStringLiteral("ファンタジー風")},
         {QStringLiteral("fantasy"), QStringLiteral("magic"), QStringLiteral("sword"), QStringLiteral("costume"), QStringLiteral("castle"), QStringLiteral("dragon")}},
        {{QStringLiteral("sf"), QStringLiteral("メカ"), QStringLiteral("ロボット"), QStringLiteral("サイバー"), QStringLiteral("未来")},
         {QStringLiteral("robot"), QStringLiteral("machine"), QStringLiteral("cyber"), QStringLiteral("futuristic"), QStringLiteral("technology"), QStringLiteral("vehicle")}}
    };
    return entries;
}

} // namespace

QVector<ArtworkSearchResult> SemanticSearchEngine::search(
    const QString& query,
    const QVector<Artwork>& artworks,
    SearchMode mode,
    const QVector<float>& queryEmbedding) const {
    const QString trimmed = query.trimmed();
    if (trimmed.isEmpty()) {
        QVector<ArtworkSearchResult> all;
        all.reserve(artworks.size());
        for (const Artwork& a : artworks) {
            all.append({a, 1.0, {}});
        }
        return all;
    }

    const ParsedQuery parsed = parseQuery(trimmed);
    if (!parsed.fieldFilters.isEmpty()) {
        QStringList labels;
        const QVector<Artwork> prefiltered = filterByFieldFilters(artworks, parsed.fieldFilters, &labels);
        if (parsed.freeText.isEmpty()) {
            QVector<ArtworkSearchResult> out;
            out.reserve(prefiltered.size());
            for (const Artwork& a : prefiltered) {
                out.append({a, 10.0, labels});
            }
            return out;
        }
        QVector<ArtworkSearchResult> sub;
        switch (mode) {
        case SearchMode::Text: sub = textSearch(parsed.freeText, prefiltered); break;
        case SearchMode::Ai: sub = aiSearch(parsed.freeText, prefiltered, queryEmbedding); break;
        case SearchMode::Unified: sub = unifiedSearch(parsed.freeText, prefiltered, queryEmbedding); break;
        }
        for (auto& r : sub) {
            for (const QString& l : labels) {
                if (!r.matchReasons.contains(l)) r.matchReasons.prepend(l);
            }
        }
        return sub;
    }

    switch (mode) {
    case SearchMode::Text:
        return textSearch(trimmed, artworks);
    case SearchMode::Ai:
        return aiSearch(trimmed, artworks, queryEmbedding);
    case SearchMode::Unified:
        return unifiedSearch(trimmed, artworks, queryEmbedding);
    }
    return unifiedSearch(trimmed, artworks, queryEmbedding);
}

QVector<ArtworkSearchResult> SemanticSearchEngine::unifiedSearchWithAnalyzer(
    const QString& query,
    const QVector<Artwork>& artworks,
    OnnxVisualAnalyzer* analyzer) const {
    const QString trimmed = query.trimmed();
    if (trimmed.isEmpty()) {
        return search(query, artworks, SearchMode::Unified);
    }
    const ParsedQuery parsed = parseQuery(trimmed);
    const QString textForEmbedding = parsed.freeText.trimmed();
    QVector<float> emb;
    if (!textForEmbedding.isEmpty() && analyzer && analyzer->isSemanticModelReady()) {
        emb = analyzer->encodeTextQuery(textForEmbedding);
    }
    return unifiedSearch(trimmed, artworks, emb);
}

QVector<ArtworkSearchResult> SemanticSearchEngine::unifiedSearch(
    const QString& query,
    const QVector<Artwork>& artworks,
    const QVector<float>& queryEmbedding) const {
    const QString trimmed = query.trimmed();
    if (trimmed.isEmpty()) {
        return search(query, artworks, SearchMode::Unified);
    }

    const ParsedQuery parsed = parseQuery(trimmed);
    QVector<Artwork> candidateArtworks = artworks;
    QStringList prefixLabels;
    QString effectiveText = trimmed;
    if (!parsed.fieldFilters.isEmpty()) {
        candidateArtworks = filterByFieldFilters(artworks, parsed.fieldFilters, &prefixLabels);
        effectiveText = parsed.freeText.trimmed();
        if (effectiveText.isEmpty()) {
            QVector<ArtworkSearchResult> out;
            out.reserve(candidateArtworks.size());
            for (const Artwork& a : candidateArtworks) {
                out.append({a, 10.0, prefixLabels});
            }
            return out;
        }
    }

    const QVector<ArtworkSearchResult> textResults = textSearch(effectiveText, candidateArtworks);
    const QVector<ArtworkSearchResult> aiResults = aiSearch(effectiveText, candidateArtworks, queryEmbedding);

    QMap<QString, ArtworkSearchResult> aiById;
    for (const auto& r : aiResults) {
        aiById.insert(r.artwork.id, r);
    }

    QSet<QString> seen;
    QVector<ArtworkSearchResult> merged;

    for (const auto& textHit : textResults) {
        seen.insert(textHit.artwork.id);
        QStringList combinedReasons = textHit.matchReasons;
        for (const QString& l : prefixLabels) {
            if (!combinedReasons.contains(l)) combinedReasons.prepend(l);
        }
        double aiScore = 0.0;

        if (aiById.contains(textHit.artwork.id)) {
            const auto& aiHit = aiById[textHit.artwork.id];
            aiScore = aiHit.score;
            for (const QString& reason : aiHit.matchReasons) {
                if (reason != QStringLiteral("メタデータ一致") && !combinedReasons.contains(reason)) {
                    combinedReasons.append(reason);
                }
            }
        }
        const double combinedScore = 10.0 + textHit.score * 2.0 + aiScore * 0.5;
        merged.append({textHit.artwork, combinedScore, combinedReasons});
    }

    for (const auto& aiHit : aiResults) {
        if (!seen.contains(aiHit.artwork.id)) {
            ArtworkSearchResult hit = aiHit;
            for (const QString& l : prefixLabels) {
                if (!hit.matchReasons.contains(l)) hit.matchReasons.prepend(l);
            }
            merged.append(hit);
        }
    }

    std::sort(merged.begin(), merged.end(), [](const ArtworkSearchResult& a, const ArtworkSearchResult& b) {
        return a.score > b.score;
    });
    return merged;
}

SemanticSearchEngine::ParsedQuery SemanticSearchEngine::parseQuery(const QString& query) {
    ParsedQuery out;
    const QString trimmed = query.trimmed();
    if (trimmed.isEmpty()) return out;

    // Tokenize respecting double quotes
    QStringList tokens;
    QString current;
    bool inQuotes = false;
    for (int i = 0; i < trimmed.size(); ++i) {
        const QChar ch = trimmed.at(i);
        if (ch == QLatin1Char('"')) {
            inQuotes = !inQuotes;
            continue;
        }
        if (!inQuotes && ch.isSpace()) {
            if (!current.isEmpty()) {
                tokens.append(current);
                current.clear();
            }
        } else {
            current.append(ch);
        }
    }
    if (!current.isEmpty()) {
        tokens.append(current);
    }

    auto canonicalField = [](const QString& key) -> QString {
        const QString k = key.toLower().trimmed();
        if (k == QStringLiteral("tag") || k == QStringLiteral("tags") || k == QStringLiteral("タグ")) return QStringLiteral("tag");
        if (k == QStringLiteral("artist") || k == QStringLiteral("author") || k == QStringLiteral("作者")) return QStringLiteral("artist");
        if (k == QStringLiteral("character") || k == QStringLiteral("char") || k == QStringLiteral("キャラ") || k == QStringLiteral("キャラクター")) return QStringLiteral("character");
        if (k == QStringLiteral("series") || k == QStringLiteral("source") || k == QStringLiteral("原作") || k == QStringLiteral("シリーズ")) return QStringLiteral("series");
        if (k == QStringLiteral("title") || k == QStringLiteral("タイトル")) return QStringLiteral("title");
        if (k == QStringLiteral("note") || k == QStringLiteral("memo") || k == QStringLiteral("メモ")) return QStringLiteral("note");
        if (k == QStringLiteral("color") || k == QStringLiteral("colour") || k == QStringLiteral("色")) return QStringLiteral("color");
        return {};
    };

    QStringList freeParts;
    for (const QString& tok : tokens) {
        int colonIdx = tok.indexOf(QLatin1Char(':'));
        if (colonIdx < 0) colonIdx = tok.indexOf(QChar(0xFF1A)); // full-width '：'
        if (colonIdx > 0) {
            const QString field = canonicalField(tok.left(colonIdx));
            const QString val = tok.mid(colonIdx + 1).trimmed();
            if (!field.isEmpty() && !val.isEmpty()) {
                out.fieldFilters.append({field, val.toLower()});
                continue;
            }
        }
        freeParts.append(tok);
    }
    out.freeText = freeParts.join(QLatin1Char(' '));
    return out;
}

QVector<Artwork> SemanticSearchEngine::filterByFieldFilters(
    const QVector<Artwork>& artworks,
    const QVector<ParsedQuery::FieldFilter>& filters,
    QStringList* filterLabelsOut) {
    if (filters.isEmpty()) return artworks;

    QSet<QString> labelsSet;
    QVector<Artwork> out;
    out.reserve(artworks.size());

    for (const Artwork& art : artworks) {
        bool allMatch = true;
        for (const auto& f : filters) {
            bool matched = false;
            if (f.field == QStringLiteral("tag")) {
                for (const QString& t : art.tags) {
                    if (t.toLower().contains(f.value)) { matched = true; break; }
                }
                if (matched) labelsSet.insert(QStringLiteral("タグ"));
            } else if (f.field == QStringLiteral("artist")) {
                matched = art.artist.toLower().contains(f.value);
                if (matched) labelsSet.insert(QStringLiteral("作者"));
            } else if (f.field == QStringLiteral("character")) {
                for (const QString& c : art.characters) {
                    if (c.toLower().contains(f.value)) { matched = true; break; }
                }
                if (matched) labelsSet.insert(QStringLiteral("キャラクター"));
            } else if (f.field == QStringLiteral("series")) {
                matched = art.sourceSeries.toLower().contains(f.value);
                if (matched) labelsSet.insert(QStringLiteral("元作品"));
            } else if (f.field == QStringLiteral("title")) {
                matched = art.displayTitle().toLower().contains(f.value);
                if (matched) labelsSet.insert(QStringLiteral("タイトル"));
            } else if (f.field == QStringLiteral("note")) {
                matched = art.note.toLower().contains(f.value);
                if (matched) labelsSet.insert(QStringLiteral("メモ"));
            } else if (f.field == QStringLiteral("color")) {
                if (art.visualAnalysis.has_value()) {
                    for (const QString& c : art.visualAnalysis->colorTags) {
                        if (c.toLower().contains(f.value)) { matched = true; break; }
                    }
                }
                if (matched) labelsSet.insert(QStringLiteral("色調"));
            }
            if (!matched) {
                allMatch = false;
                break;
            }
        }
        if (allMatch) {
            out.append(art);
        }
    }

    if (filterLabelsOut) {
        QStringList labels = labelsSet.values();
        std::sort(labels.begin(), labels.end());
        *filterLabelsOut = labels;
    }
    return out;
}

QVector<ArtworkSearchResult> SemanticSearchEngine::findVisuallySimilar(
    const Artwork& target,
    const QVector<Artwork>& artworks,
    int limit) const {
    if (!target.visualAnalysis.has_value()) {
        return {};
    }
    const VisualAnalysis& targetAnalysis = *target.visualAnalysis;
    const bool hasTargetVec = !targetAnalysis.featureVector.isEmpty();

    QVector<ArtworkSearchResult> results;
    for (const Artwork& candidate : artworks) {
        if (candidate.id == target.id || !candidate.visualAnalysis.has_value()) continue;
        const VisualAnalysis& cAnalysis = *candidate.visualAnalysis;

        double similarity = 0.0;
        if (hasTargetVec && !cAnalysis.featureVector.isEmpty()
            && cAnalysis.featureVector.size() == targetAnalysis.featureVector.size()) {
            similarity = OnnxVisualAnalyzer::cosineSimilarity(targetAnalysis.featureVector, cAnalysis.featureVector);
        } else {
            const QSet<QString> targetColors(targetAnalysis.colorTags.begin(), targetAnalysis.colorTags.end());
            const QSet<QString> candColors(cAnalysis.colorTags.begin(), cAnalysis.colorTags.end());
            const int interCount = QSet<QString>(targetColors).intersect(candColors).size();
            const int unionCount = targetColors.size() + candColors.size() - interCount;
            const double jaccard = unionCount > 0 ? static_cast<double>(interCount) / unionCount : 0.0;
            const double brightSim = 1.0 - std::abs(targetAnalysis.averageBrightness - cAnalysis.averageBrightness);
            const double satSim = 1.0 - std::abs(targetAnalysis.averageSaturation - cAnalysis.averageSaturation);
            similarity = 0.55 * jaccard + 0.25 * brightSim + 0.20 * satSim;
        }

        QStringList reasons;
        QStringList sharedColors;
        for (const QString& c : targetAnalysis.colorTags) {
            if (cAnalysis.colorTags.contains(c)) sharedColors.append(c);
        }
        std::sort(sharedColors.begin(), sharedColors.end());
        if (!sharedColors.isEmpty()) {
            reasons.append(QStringLiteral("色調: ") + sharedColors.mid(0, 2).join(QStringLiteral("・")));
        }
        if (!candidate.artist.trimmed().isEmpty()
            && candidate.artist.trimmed() == target.artist.trimmed()) {
            reasons.append(QStringLiteral("同じ作者"));
        }
        if (reasons.isEmpty()) {
            reasons.append(QStringLiteral("視覚特徴の類似"));
        }
        results.append({candidate, similarity, reasons});
    }

    std::sort(results.begin(), results.end(), [](const ArtworkSearchResult& a, const ArtworkSearchResult& b) {
        return a.score > b.score;
    });
    if (limit > 0 && results.size() > limit) {
        results.resize(limit);
    }
    return results;
}

QVector<ArtworkSearchResult> SemanticSearchEngine::textSearch(
    const QString& query,
    const QVector<Artwork>& artworks) {
    static const QRegularExpression wsRe(QStringLiteral(R"(\s+)"));
    const QStringList terms = query.toLower().split(wsRe, Qt::SkipEmptyParts);
    if (terms.isEmpty()) return {};

    QVector<ArtworkSearchResult> results;
    for (const Artwork& art : artworks) {
        QStringList linkParts;
        for (const auto& l : art.sourceLinks) {
            linkParts.append(l.platformName() + QLatin1Char(' ') + l.urlString);
        }

        struct Field {
            QString text;
            QString label;
            double weight;
        };
        const QVector<Field> fields = {
            {art.title.toLower(), QStringLiteral("タイトル"), 3.0},
            {art.artist.toLower(), QStringLiteral("作者"), 2.5},
            {art.sourceSeries.toLower(), QStringLiteral("元作品"), 2.5},
            {art.characters.join(QLatin1Char(' ')).toLower(), QStringLiteral("キャラクター"), 2.4},
            {art.tags.join(QLatin1Char(' ')).toLower(), QStringLiteral("タグ"), 2.2},
            {linkParts.join(QLatin1Char(' ')).toLower(), QStringLiteral("リンク"), 1.2},
            {art.note.toLower(), QStringLiteral("メモ"), 1.0}
        };

        double totalScore = 0.0;
        bool matchedAll = true;
        QSet<QString> reasonsSet;

        for (const QString& term : terms) {
            double termBest = 0.0;
            for (const Field& f : fields) {
                if (f.text.contains(term)) {
                    const double bonus = (f.text == term) ? 1.4 : 1.0;
                    termBest = std::max(termBest, f.weight * bonus);
                    reasonsSet.insert(f.label);
                }
            }
            if (termBest <= 0.0) {
                matchedAll = false;
                break;
            }
            totalScore += termBest;
        }

        if (matchedAll) {
            QStringList reasons = reasonsSet.values();
            std::sort(reasons.begin(), reasons.end());
            results.append({art, totalScore, reasons});
        }
    }

    std::sort(results.begin(), results.end(), [](const ArtworkSearchResult& a, const ArtworkSearchResult& b) {
        return a.score > b.score;
    });
    return results;
}

QMap<QString, double> SemanticSearchEngine::expandTokens(const QString& query) {
    QMap<QString, double> weights;
    const QString lowerQuery = query.toLower().trimmed();
    if (lowerQuery.isEmpty()) return weights;

    weights[lowerQuery] = 1.2;

    static const QRegularExpression splitRe(QStringLiteral(R"([\s、。・,./]+)"));
    const QStringList rawTokens = lowerQuery.split(splitRe, Qt::SkipEmptyParts);
    QSet<QString> tokenSet;
    for (const QString& t : rawTokens) {
        tokenSet.insert(t);
        weights[t] = std::max(weights.value(t, 0.0), 1.0);
    }

    // Match concept bridge safely: exact/token match for 1-char terms (prevents "海野" -> "海"),
    // substring match allowed for >= 2-char Japanese terms or >= 3-char ASCII terms.
    auto matchesEntryTerm = [&](const QString& rawTerm) -> bool {
        const QString key = rawTerm.toLower();
        if (lowerQuery == key || tokenSet.contains(key)) {
            return true;
        }
        const bool isAscii = key.isEmpty() ? false : key[0].unicode() < 128;
        const int minSubLen = isAscii ? 3 : 2;
        if (key.size() >= minSubLen && lowerQuery.contains(key)) {
            return true;
        }
        return false;
    };

    for (const ConceptBridgeEntry& entry : conceptBridge()) {
        bool matched = false;
        for (const QString& t : entry.ja) {
            if (matchesEntryTerm(t)) { matched = true; break; }
        }
        if (!matched) {
            for (const QString& t : entry.en) {
                if (matchesEntryTerm(t)) { matched = true; break; }
            }
        }

        if (matched) {
            for (const QString& term : entry.ja + entry.en) {
                const QString key = term.toLower();
                const double w = (key.size() >= 2 && lowerQuery.contains(key)) ? 1.05 : 0.72;
                weights[key] = std::max(weights.value(key, 0.0), w);
            }
        }
    }

    return weights;
}

QVector<ArtworkSearchResult> SemanticSearchEngine::aiSearch(
    const QString& query,
    const QVector<Artwork>& artworks,
    const QVector<float>& queryEmbedding) {
    const QMap<QString, double> expanded = expandTokens(query);
    const bool hasQueryVector = !queryEmbedding.isEmpty();

    QHash<QString, double> clipSims;
    double sumClip = 0.0;
    if (hasQueryVector) {
        clipSims.reserve(artworks.size());
        for (const Artwork& art : artworks) {
            if (art.visualAnalysis.has_value()
                && !art.visualAnalysis->featureVector.isEmpty()
                && art.visualAnalysis->featureVector.size() == queryEmbedding.size()) {
                const double sim = OnnxVisualAnalyzer::cosineSimilarity(queryEmbedding, art.visualAnalysis->featureVector);
                clipSims.insert(art.id, sim);
                sumClip += sim;
            }
        }
    }
    const double meanClip = clipSims.isEmpty() ? 0.0 : (sumClip / clipSims.size());

    QVector<ArtworkSearchResult> results;
    for (const Artwork& art : artworks) {
        double score = 0.0;
        QStringList reasons;

        QStringList metaParts;
        if (!art.title.isEmpty()) metaParts.append(art.title);
        if (!art.artist.isEmpty()) metaParts.append(art.artist);
        if (!art.sourceSeries.isEmpty()) metaParts.append(art.sourceSeries);
        if (!art.characters.isEmpty()) metaParts.append(art.characters.join(QLatin1Char(' ')));
        if (!art.tags.isEmpty()) metaParts.append(art.tags.join(QLatin1Char(' ')));
        if (!art.note.isEmpty()) metaParts.append(art.note);
        const QString metaLower = metaParts.join(QLatin1Char(' ')).toLower();

        const auto& analysis = art.visualAnalysis;
        const QStringList visualLabels = analysis ? analysis->labels : QStringList{};
        const QStringList colorTags = analysis ? analysis->colorTags : QStringList{};

        int directHits = 0;
        QStringList visualHits;
        QStringList colorHits;

        for (auto it = expanded.constBegin(); it != expanded.constEnd(); ++it) {
            const QString& term = it.key();
            const double weight = it.value();

            if (!metaLower.isEmpty() && metaLower.contains(term)) {
                score += 1.6 * weight;
                directHits += 1;
            }
            for (const QString& label : visualLabels) {
                const QString lowerLabel = label.toLower();
                if (lowerLabel == term || (term.size() >= 2 && (lowerLabel.contains(term) || term.contains(lowerLabel)))) {
                    score += 1.4 * weight;
                    if (visualHits.size() < 2 && !visualHits.contains(label)) {
                        visualHits.append(label);
                    }
                }
            }
            for (const QString& color : colorTags) {
                const QString lowerColor = color.toLower();
                if (lowerColor == term || (term.size() >= 2 && lowerColor.contains(term))) {
                    score += 1.5 * weight;
                    if (!colorHits.contains(color)) {
                        colorHits.append(color);
                    }
                }
            }
        }

        if (analysis.has_value()) {
            const QString qLower = query.toLower();
            if ((qLower.contains(QStringLiteral("暗")) || qLower.contains(QStringLiteral("ダーク")) || qLower.contains(QStringLiteral("夜")))
                && analysis->averageBrightness < 0.42) {
                score += 0.9 * (1.0 - analysis->averageBrightness);
            }
            if ((qLower.contains(QStringLiteral("明")) || qLower.contains(QStringLiteral("透明感")))
                && analysis->averageBrightness > 0.62) {
                score += 0.9 * analysis->averageBrightness;
            }
            if ((qLower.contains(QStringLiteral("淡い")) || qLower.contains(QStringLiteral("パステル")))
                && analysis->averageSaturation < 0.35 && analysis->averageBrightness > 0.55) {
                score += 0.95;
            }
        }

        bool clipMatched = false;
        if (const auto simIt = clipSims.constFind(art.id); simIt != clipSims.constEnd()) {
            const double sim = simIt.value();
            const double relativeGain = sim - meanClip;
            if (relativeGain > 0.0 || sim >= 0.25) {
                const double clipBoost = std::max(0.0, (sim - 0.22) * 5.0) + std::max(0.0, relativeGain * 10.0);
                score += clipBoost;
                clipMatched = (sim >= 0.25 || relativeGain >= 0.025);
            }
        }

        if (directHits > 0) reasons.append(QStringLiteral("メタデータ一致"));
        if (!colorHits.isEmpty()) reasons.append(QStringLiteral("色調: ") + colorHits.join(QStringLiteral("・")));
        if (!visualHits.isEmpty()) reasons.append(QStringLiteral("画像認識: ") + visualHits.join(QStringLiteral(", ")));
        if (clipMatched && reasons.isEmpty()) reasons.append(QStringLiteral("AI意味検索"));

        if (score >= 0.55) {
            results.append({art, score, reasons});
        }
    }

    std::sort(results.begin(), results.end(), [](const ArtworkSearchResult& a, const ArtworkSearchResult& b) {
        return a.score > b.score;
    });
    return results;
}

} // namespace folio
