#include "app/FolioTheme.hpp"
#include "storage/ThumbnailCache.hpp"
#include "store/LibraryStore.hpp"
#include "updater/AppUpdater.hpp"

#include <QApplication>
#include <QDir>
#include <QFontDatabase>
#include <QIcon>
#include <QImage>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QTimer>
#include <QUrl>
#include <QtWebEngineQuick/QtWebEngineQuick>

#include <atomic>
#include <cstdio>
#include <functional>

namespace {

std::atomic<int> g_smokeQmlWarnings{0};
QtMessageHandler g_previousHandler = nullptr;

void smokeMessageHandler(QtMsgType type, const QMessageLogContext& ctx, const QString& msg) {
    if (type != QtDebugMsg && type != QtInfoMsg
        && (msg.contains(QStringLiteral("qrc:/")) || msg.contains(QStringLiteral(".qml")))) {
        g_smokeQmlWarnings.fetch_add(1);
    }
    if (g_previousHandler) {
        g_previousHandler(type, ctx, msg);
    } else {
        std::fprintf(stderr, "%s\n", qPrintable(msg));
    }
}

// Scripted UI exercise used by ctest (FOLIO_UI_SMOKE_TEST=1). Fails on any QML warning.
void runUiSmokeTest(folio::LibraryStore* store) {
    const QString imgDir = QDir(QDir::tempPath()).filePath(QStringLiteral("folio-ui-smoke-images"));
    QDir().mkpath(imgDir);
    QList<QUrl> pageUrls;
    const QList<QColor> colors = {Qt::red, Qt::green, Qt::blue, Qt::yellow};
    for (int i = 0; i < colors.size(); ++i) {
        QImage img(120 + i * 10, 160, QImage::Format_RGB32);
        img.fill(colors.at(i));
        const QString path = QDir(imgDir).filePath(QStringLiteral("page_%1.png").arg(i + 1));
        img.save(path, "PNG");
        pageUrls.append(QUrl::fromLocalFile(path));
    }

    using Step = std::function<void()>;
    auto steps = std::make_shared<QVector<Step>>();
    steps->append([store, pageUrls]() {
        store->prepareImportFromUrls(pageUrls);
        store->commitPendingImport(true, QStringLiteral("Smoke Manga"), QStringLiteral("Smoker"),
            QStringLiteral("derivative"), QStringLiteral("manga"), QStringLiteral("SmokeSeries"),
            {QStringLiteral("CharA")}, {QStringLiteral("smoke")}, {}, {}, QStringLiteral("note"));
    });
    steps->append([store, pageUrls]() {
        store->prepareImportFromUrls({pageUrls.first()});
        store->appendPendingImportFromUrls({pageUrls.last()});
        store->commitPendingImport(false, {}, QStringLiteral("Other"), QStringLiteral("original"),
            QStringLiteral("illustration"), {}, {}, {}, {}, {}, {});
    });
    steps->append([store]() { store->openArtwork(store->artworks().last().id); });
    steps->append([store]() { store->setViewerLayoutModeStr(QStringLiteral("twoPage")); store->jumpToPage(1); });
    steps->append([store]() { store->setViewerReadingDirectionStr(QStringLiteral("rtl")); store->jumpToPage(3); });
    steps->append([store]() { store->setViewerLayoutModeStr(QStringLiteral("verticalScroll")); });
    steps->append([store]() { store->jumpToPage(2); store->zoomIn(); });
    steps->append([store]() { store->setViewerLayoutModeStr(QStringLiteral("singlePage")); store->setViewerReadingDirectionStr(QStringLiteral("ltr")); });
    steps->append([store]() { store->toggleFavorite(store->selectedArtworkId()); store->addTagToSelected(QStringLiteral("extra")); });
    steps->append([store]() { store->moveSelectedPage(0, 2); });
    steps->append([store]() { store->removeSelectedPage(store->selectedPagesModel()->pageIdAt(1)); });
    steps->append([store]() { store->undo(); });
    steps->append([store]() { store->openAdjacentArtwork(1); });
    steps->append([store]() { store->setFullScreenPresentation(true); });
    steps->append([store]() { store->setFullScreenPresentation(false); store->closeArtwork(); });
    steps->append([store]() { store->setSearchText(QStringLiteral("tag:smoke")); });
    steps->append([store]() { store->setSearchText(QString()); store->navigateToFilter(QStringLiteral("tag"), QStringLiteral("smoke")); });
    steps->append([store]() { store->deleteArtwork(store->artworks().first().id); });
    steps->append([store]() { store->navigateToFilter(QStringLiteral("trash")); });
    steps->append([store]() { store->undo(); store->navigateToFilter(QStringLiteral("all")); });
    steps->append([store]() {
        QStringList ids;
        for (const auto& a : store->artworks()) ids.append(a.id);
        store->batchSetFavorite(ids, true);
        store->batchEditMetadata(ids, QStringLiteral("Batch"), true, {}, false, {}, false, {}, false, {QStringLiteral("b")}, {});
    });
    steps->append([store]() { store->batchDeleteArtworks({store->artworks().first().id}); });
    steps->append([store]() { store->navigateToFilter(QStringLiteral("trash")); });
    steps->append([store]() { store->emptyTrash(); store->navigateToFilter(QStringLiteral("all")); });
    steps->append([]() {
        const int warnings = g_smokeQmlWarnings.load();
        std::fprintf(stderr, "UI smoke test finished: %d QML warning(s)\n", warnings);
        QDir(QDir(QDir::tempPath()).filePath(QStringLiteral("folio-ui-smoke-images"))).removeRecursively();
        QCoreApplication::exit(warnings == 0 ? 0 : 1);
    });

    auto index = std::make_shared<int>(0);
    auto* timer = new QTimer(qApp);
    timer->setInterval(250);
    QObject::connect(timer, &QTimer::timeout, qApp, [steps, index, timer]() {
        if (*index >= steps->size()) {
            timer->stop();
            return;
        }
        (*steps)[(*index)++]();
    });
    QTimer::singleShot(800, timer, [timer]() { timer->start(); });
}

} // namespace

int main(int argc, char* argv[]) {
    const bool smokeTest = qEnvironmentVariableIntValue("FOLIO_UI_SMOKE_TEST") == 1;
    if (smokeTest) {
        g_previousHandler = qInstallMessageHandler(smokeMessageHandler);
    }

    QtWebEngineQuick::initialize();

    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("Folio"));
    app.setApplicationDisplayName(QStringLiteral("Folio"));
    app.setOrganizationName(QStringLiteral("io.github.burugou05"));
    app.setApplicationVersion(QString::fromLatin1(FOLIO_APP_VERSION));
    app.setDesktopFileName(QStringLiteral("io.github.burugou05.folio"));
    app.setWindowIcon(QIcon(QStringLiteral(":/icons/folio-linux.svg")));

    QQuickStyle::setStyle(QStringLiteral("Material"));

    // Load bundled Material Symbols Rounded font first, falling back to system font paths
    const QStringList candidateSymbolFonts = {
        QStringLiteral(":/fonts/MaterialSymbolsRounded.ttf"),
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

    if (smokeTest) {
        runUiSmokeTest(&store);
    }

    return app.exec();
}
