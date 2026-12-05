#include "sync/SyncErrorFormatter.hpp"

namespace folio {

QString SyncErrorFormatter::formatHttpStatus(int statusCode, const QString& detail) {
    const QString lower = detail.toLower();
    if (statusCode == 401) {
        return QStringLiteral("Google アカウントの認証が期限切れになりました。同期設定から再サインインしてください。");
    }
    if (statusCode == 403) {
        if (lower.contains(QStringLiteral("accessnotconfigured")) || lower.contains(QStringLiteral("has not been used in project"))) {
            return QStringLiteral("Google Cloud プロジェクトで Google Drive API が有効になっていません（HTTP 403）。API とサービスで Google Drive API を有効化してください。");
        }
        if (lower.contains(QStringLiteral("insufficientpermissions")) || lower.contains(QStringLiteral("insufficient"))) {
            return QStringLiteral("Google Drive へのアクセス権限が不足しています（HTTP 403）。一度サインアウトし、権限を許可して再サインインしてください。");
        }
        if (lower.contains(QStringLiteral("ratelimitexceeded")) || lower.contains(QStringLiteral("userratelimitexceeded"))) {
            return QStringLiteral("Google Drive API のリクエスト上限に達しました。しばらく待ってから再試行してください。");
        }
        return QStringLiteral("Google Drive へのアクセスが拒否されました (HTTP 403): %1").arg(detail);
    }
    if (statusCode == 404) {
        return QStringLiteral("Drive 上の対象ファイルが見つかりませんでした (HTTP 404)。もう一度同期をお試しください。");
    }
    if (statusCode == 429) {
        return QStringLiteral("リクエストが集中しています (HTTP 429)。数秒おいて再度お試しください。");
    }
    if (statusCode >= 500 && statusCode <= 599) {
        return QStringLiteral("Google サーバー側で一時的なエラーが発生しています (HTTP %1)。しばらく待ってから再試行してください。").arg(statusCode);
    }
    return QStringLiteral("Google Drive API エラー (HTTP %1): %2").arg(statusCode).arg(detail);
}

QString SyncErrorFormatter::formatRawMessage(const QString& message) {
    const QString lower = message.toLower();
    if (lower.contains(QStringLiteral("invalid_client"))) {
        return QStringLiteral("Google OAuth Client ID または Client Secret が正しくありません。同期設定の「高度な設定」を確認してください。");
    }
    if (lower.contains(QStringLiteral("invalid_grant"))) {
        return QStringLiteral("認証の有効期限が切れているか、Google 側でアクセスが取り消されました。同期設定から一度サインアウトして再サインインしてください。");
    }
    if (lower.contains(QStringLiteral("access_denied"))) {
        return QStringLiteral("Google アカウントのアクセス許可が拒否されました。");
    }
    return message;
}

} // namespace folio
