#pragma once

#include <QColor>
#include <QObject>
#include <QPointer>
#include <QtQml/qqmlregistration.h>

class QQmlEngine;
class QJSEngine;

namespace folio {

class LibraryStore;

class FolioTheme : public QObject {
    Q_OBJECT
    QML_NAMED_ELEMENT(FolioTheme)
    QML_SINGLETON

    Q_PROPERTY(bool systemDark READ systemDark NOTIFY themeChanged)
    Q_PROPERTY(bool darkMode READ darkMode NOTIFY themeChanged)

    Q_PROPERTY(QColor surface READ surface NOTIFY themeChanged)
    Q_PROPERTY(QColor surfaceContainerLowest READ surfaceContainerLowest NOTIFY themeChanged)
    Q_PROPERTY(QColor surfaceContainerLow READ surfaceContainerLow NOTIFY themeChanged)
    Q_PROPERTY(QColor surfaceContainer READ surfaceContainer NOTIFY themeChanged)
    Q_PROPERTY(QColor surfaceContainerHigh READ surfaceContainerHigh NOTIFY themeChanged)
    Q_PROPERTY(QColor surfaceVariant READ surfaceVariant NOTIFY themeChanged)

    Q_PROPERTY(QColor primary READ primary NOTIFY themeChanged)
    Q_PROPERTY(QColor onPrimary READ onPrimary NOTIFY themeChanged)
    Q_PROPERTY(QColor primaryContainer READ primaryContainer NOTIFY themeChanged)
    Q_PROPERTY(QColor onPrimaryContainer READ onPrimaryContainer NOTIFY themeChanged)

    Q_PROPERTY(QColor secondary READ secondary NOTIFY themeChanged)
    Q_PROPERTY(QColor onSurface READ onSurface NOTIFY themeChanged)
    Q_PROPERTY(QColor onSurfaceVariant READ onSurfaceVariant NOTIFY themeChanged)
    Q_PROPERTY(QColor outlineVariant READ outlineVariant NOTIFY themeChanged)

    Q_PROPERTY(QColor focusAccent READ focusAccent NOTIFY themeChanged)
    Q_PROPERTY(QColor favoriteStar READ favoriteStar CONSTANT)
    Q_PROPERTY(QColor success READ success NOTIFY themeChanged)
    Q_PROPERTY(QColor warning READ warning NOTIFY themeChanged)
    Q_PROPERTY(QColor danger READ danger NOTIFY themeChanged)
    Q_PROPERTY(QColor hoverOverlay READ hoverOverlay NOTIFY themeChanged)
    Q_PROPERTY(QColor pressedOverlay READ pressedOverlay NOTIFY themeChanged)
    Q_PROPERTY(QColor scrim READ scrim CONSTANT)

    Q_PROPERTY(int radiusSmall READ radiusSmall CONSTANT)
    Q_PROPERTY(int radiusMedium READ radiusMedium CONSTANT)
    Q_PROPERTY(int radiusLarge READ radiusLarge CONSTANT)

public:
    static FolioTheme* instance();
    static FolioTheme* create(QQmlEngine* qmlEngine, QJSEngine* jsEngine);

    void bindLibraryStore(LibraryStore* store);

    bool systemDark() const;
    bool darkMode() const;

    QColor surface() const { return darkMode() ? QColor(QStringLiteral("#121316")) : QColor(QStringLiteral("#FAFAFC")); }
    QColor surfaceContainerLowest() const { return darkMode() ? QColor(QStringLiteral("#0D0E10")) : QColor(QStringLiteral("#FFFFFF")); }
    QColor surfaceContainerLow() const { return darkMode() ? QColor(QStringLiteral("#18191D")) : QColor(QStringLiteral("#F4F5F7")); }
    QColor surfaceContainer() const { return darkMode() ? QColor(QStringLiteral("#1E2025")) : QColor(QStringLiteral("#EEEFF3")); }
    QColor surfaceContainerHigh() const { return darkMode() ? QColor(QStringLiteral("#26282E")) : QColor(QStringLiteral("#E8E9EE")); }
    QColor surfaceVariant() const { return darkMode() ? QColor(QStringLiteral("#23252B")) : QColor(QStringLiteral("#EBEDF1")); }

    QColor primary() const { return darkMode() ? QColor(QStringLiteral("#D9DCE3")) : QColor(QStringLiteral("#2B2D33")); }
    QColor onPrimary() const { return darkMode() ? QColor(QStringLiteral("#1A1C20")) : QColor(QStringLiteral("#FFFFFF")); }
    QColor primaryContainer() const { return darkMode() ? QColor(QStringLiteral("#33363C")) : QColor(QStringLiteral("#E5E7EC")); }
    QColor onPrimaryContainer() const { return darkMode() ? QColor(QStringLiteral("#ECEEF2")) : QColor(QStringLiteral("#1A1C20")); }

    QColor secondary() const { return darkMode() ? QColor(QStringLiteral("#A0A5B0")) : QColor(QStringLiteral("#5A5E66")); }
    QColor onSurface() const { return darkMode() ? QColor(QStringLiteral("#ECEEF2")) : QColor(QStringLiteral("#1A1C20")); }
    QColor onSurfaceVariant() const { return darkMode() ? QColor(QStringLiteral("#A0A5B0")) : QColor(QStringLiteral("#5A5E66")); }
    QColor outlineVariant() const { return darkMode() ? QColor(QStringLiteral("#383B43")) : QColor(QStringLiteral("#DADCE2")); }

    QColor focusAccent() const { return darkMode() ? QColor(QStringLiteral("#8AB4F8")) : QColor(QStringLiteral("#1A73E8")); }
    QColor favoriteStar() const { return QColor(QStringLiteral("#D99B26")); }
    QColor success() const { return darkMode() ? QColor(QStringLiteral("#6DD58C")) : QColor(QStringLiteral("#1E7E3E")); }
    QColor warning() const { return darkMode() ? QColor(QStringLiteral("#F2B866")) : QColor(QStringLiteral("#B26B00")); }
    QColor danger() const { return darkMode() ? QColor(QStringLiteral("#F28B82")) : QColor(QStringLiteral("#B3261E")); }
    QColor hoverOverlay() const { return darkMode() ? QColor(255, 255, 255, 15) : QColor(0, 0, 0, 10); }
    QColor pressedOverlay() const { return darkMode() ? QColor(255, 255, 255, 26) : QColor(0, 0, 0, 20); }
    QColor scrim() const { return QColor(0, 0, 0, 115); }

    int radiusSmall() const { return 8; }
    int radiusMedium() const { return 12; }
    int radiusLarge() const { return 16; }

signals:
    void themeChanged();

private:
    explicit FolioTheme(QObject* parent = nullptr);
    QPointer<LibraryStore> m_store;
};

} // namespace folio
