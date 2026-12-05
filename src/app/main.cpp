#include "app/FolioTheme.hpp"
#include "storage/ThumbnailCache.hpp"
#include "store/LibraryStore.hpp"
#include "updater/AppUpdater.hpp"

#include <QApplication>
#include <QFontDatabase>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QtWebEngineQuick/QtWebEngineQuick>

int main(int argc, char* argv[]) {
    QtWebEngineQuick::initialize();

    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("Folio"));
    app.setApplicationDisplayName(QStringLiteral("Folio"));
    app.setOrganizationName(QStringLiteral("io.github.burugou05"));
    app.setApplicationVersion(QString::fromLatin1(FOLIO_APP_VERSION));
    app.setDesktopFileName(QStringLiteral("io.github.burugou05.folio"));
    app.setWindowIcon(QIcon(QStringLiteral(":/icons/folio-linux.svg")));

    QQuickStyle::setStyle(QStringLiteral("Material"));

    // Load Material Symbols Rounded if available in system font path
    const QStringList candidateSymbolFonts = {
        QStringLiteral("/usr/share/fonts/ttf-material-symbols-variable/MaterialSymbolsRounded[FILL,GRAD,opsz,wght].ttf"),
        QStringLiteral("/usr/share/fonts/ttf-material-symbols-variable/MaterialSymbolsOutlined[FILL,GRAD,opsz,wght].ttf"),
        QStringLiteral("/usr/share/fonts/OTF/MaterialIcons-Regular.otf"),
        QStringLiteral("/usr/share/fonts/TTF/MaterialIcons-Regular.ttf")
    };
    QString loadedIconFamily;
    for (const QString& fontPath : candidateSymbolFonts) {
        const int fontId = QFontDatabase::addApplicationFont(fontPath);
        if (fontId >= 0) {
            const QStringList families = QFontDatabase::applicationFontFamilies(fontId);
            if (!families.isEmpty()) {
                loadedIconFamily = families.first();
                break;
            }
        }
    }

    folio::LibraryStore store;
    folio::FolioTheme::instance()->bindLibraryStore(&store);
    folio::AppUpdater updater;

    QQmlApplicationEngine engine;
    engine.addImageProvider(QStringLiteral("folio"), new folio::FolioImageProvider());
    engine.rootContext()->setContextProperty(QStringLiteral("libraryStore"), &store);
    engine.rootContext()->setContextProperty(QStringLiteral("appUpdater"), &updater);
    engine.rootContext()->setContextProperty(QStringLiteral("materialSymbolFontFamily"), loadedIconFamily);

    QObject::connect(
        &engine,
        &QQmlApplicationEngine::objectCreationFailed,
        &app,
        []() { QCoreApplication::exit(-1); },
        Qt::QueuedConnection);

    engine.loadFromModule(QStringLiteral("Folio"), QStringLiteral("MainWindow"));

    return app.exec();
}
