#include "app/FolioTheme.hpp"
#include "store/LibraryStore.hpp"

#include <QGuiApplication>
#include <QJSEngine>
#include <QQmlEngine>
#include <QStyleHints>

namespace folio {

FolioTheme::FolioTheme(QObject* parent)
    : QObject(parent) {
    if (QGuiApplication::styleHints()) {
        connect(QGuiApplication::styleHints(), &QStyleHints::colorSchemeChanged,
                this, &FolioTheme::themeChanged);
    }
}

FolioTheme* FolioTheme::instance() {
    static FolioTheme* s_inst = new FolioTheme(nullptr);
    return s_inst;
}

FolioTheme* FolioTheme::create(QQmlEngine* qmlEngine, QJSEngine* jsEngine) {
    Q_UNUSED(qmlEngine)
    Q_UNUSED(jsEngine)
    FolioTheme* inst = instance();
    QQmlEngine::setObjectOwnership(inst, QQmlEngine::CppOwnership);
    return inst;
}

void FolioTheme::bindLibraryStore(LibraryStore* store) {
    if (m_store == store) return;
    if (m_store) {
        disconnect(m_store, &LibraryStore::uiSettingsChanged, this, &FolioTheme::themeChanged);
    }
    m_store = store;
    if (m_store) {
        connect(m_store, &LibraryStore::uiSettingsChanged, this, &FolioTheme::themeChanged);
    }
    emit themeChanged();
}

bool FolioTheme::systemDark() const {
    if (QGuiApplication::styleHints()) {
        return QGuiApplication::styleHints()->colorScheme() == Qt::ColorScheme::Dark;
    }
    return false;
}

bool FolioTheme::darkMode() const {
    if (m_store) {
        const QString pref = m_store->themePreference();
        if (pref == QStringLiteral("dark")) return true;
        if (pref == QStringLiteral("light")) return false;
    }
    return systemDark();
}

} // namespace folio
