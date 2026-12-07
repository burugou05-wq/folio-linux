cmake_minimum_required(VERSION 3.24)
project(FolioLinux VERSION 1.1.12 LANGUAGES C CXX)

if(COMMAND qt_policy)
    qt_policy(SET QTP0004 NEW)
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(FOLIO_BUILD_TESTS "Build automated unit and integration tests" ON)
option(FOLIO_PREFER_DYNAMIC_AI "Load ONNX Runtime dynamically at runtime and use built-in SentencePiece tokenizer" ON)
set(FOLIO_REPO_SLUG "burugou05-wq/folio-linux" CACHE STRING "GitHub repository owner/name for updates and links")
set(FOLIO_GOOGLE_CLIENT_ID "" CACHE STRING "Optional build-time Google OAuth Client ID")
set(FOLIO_GOOGLE_CLIENT_SECRET "" CACHE STRING "Optional build-time Google OAuth Client Secret")

find_package(Qt6 REQUIRED COMPONENTS
    Core
    Gui
    Qml
    Quick
    QuickControls2
    QuickLayouts
    Widgets
    Network
    Sql
    Svg
    WebEngineQuick
    Test
)

find_package(SQLite3 REQUIRED)
find_package(Qt6Keychain QUIET)
find_package(exiv2 QUIET)
find_package(PkgConfig QUIET)
if(PkgConfig_FOUND)
    pkg_check_modules(LIBHEIF QUIET IMPORTED_TARGET libheif)
endif()

if(NOT FOLIO_PREFER_DYNAMIC_AI)
    find_path(SYSTEM_ONNXRUNTIME_INCLUDE_DIR
        NAMES onnxruntime_c_api.h onnxruntime/onnxruntime_c_api.h
        PATH_SUFFIXES onnxruntime onnxruntime/core/session
    )
    find_library(SYSTEM_ONNXRUNTIME_LIBRARY NAMES onnxruntime)

    find_path(SYSTEM_SENTENCEPIECE_INCLUDE_DIR NAMES sentencepiece_processor.h)
    find_library(SYSTEM_SENTENCEPIECE_LIBRARY NAMES sentencepiece)
endif()

qt_standard_project_setup(REQUIRES 6.5)

set(FOLIO_CORE_SOURCES
    src/core/ArtworkModels.hpp
    src/core/ArtworkModels.cpp
    src/core/NaturalSort.hpp
    src/core/NaturalSort.cpp
    src/core/SuggestionHelper.hpp
    src/core/SuggestionHelper.cpp
    src/core/ViewerGestureHelper.hpp
    src/core/ViewerGestureHelper.cpp

    src/storage/LibraryStorage.hpp
    src/storage/LibraryStorage.cpp
    src/storage/SqliteCacheStore.hpp
    src/storage/SqliteCacheStore.cpp
    src/storage/ThumbnailCache.hpp
    src/storage/ThumbnailCache.cpp
    src/storage/SecretStore.hpp
    src/storage/SecretStore.cpp

    src/network/HttpClient.hpp
    src/network/HttpClient.cpp
    src/network/XMediaDownloader.hpp
    src/network/XMediaDownloader.cpp
    src/network/PixivAuthService.hpp
    src/network/PixivAuthService.cpp
    src/network/GoogleAuthService.hpp
    src/network/GoogleAuthService.cpp
    src/network/GoogleDriveClient.hpp
    src/network/GoogleDriveClient.cpp

    src/sync/LibrarySyncEngine.hpp
    src/sync/LibrarySyncEngine.cpp
    src/sync/SyncErrorFormatter.hpp
    src/sync/SyncErrorFormatter.cpp

    src/ai/ColorProfileExtractor.hpp
    src/ai/ColorProfileExtractor.cpp
    src/ai/ClipModelManager.hpp
    src/ai/ClipModelManager.cpp
    src/ai/SentencePieceFallback.hpp
    src/ai/SentencePieceFallback.cpp
    src/ai/OnnxVisualAnalyzer.hpp
    src/ai/OnnxVisualAnalyzer.cpp
    src/ai/SemanticSearchEngine.hpp
    src/ai/SemanticSearchEngine.cpp

    src/store/ArtworkListModel.hpp
    src/store/ArtworkListModel.cpp
    src/store/ArtworkPageListModel.hpp
    src/store/ArtworkPageListModel.cpp
    src/store/LibraryStore.hpp
    src/store/LibraryStore.cpp

    src/updater/AppUpdater.hpp
    src/updater/AppUpdater.cpp
)

add_library(FolioCore STATIC ${FOLIO_CORE_SOURCES})

target_include_directories(FolioCore PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

if(SYSTEM_ONNXRUNTIME_INCLUDE_DIR)
    message(STATUS "Folio: Using system ONNX Runtime headers at ${SYSTEM_ONNXRUNTIME_INCLUDE_DIR}")
    target_include_directories(FolioCore PRIVATE ${SYSTEM_ONNXRUNTIME_INCLUDE_DIR})
else()
    message(STATUS "Folio: Using bundled MIT ONNX Runtime C API headers (dynamic libonnxruntime.so loading)")
    target_include_directories(FolioCore PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/third_party/onnxruntime)
endif()

if(SYSTEM_ONNXRUNTIME_LIBRARY)
    target_link_libraries(FolioCore PUBLIC ${SYSTEM_ONNXRUNTIME_LIBRARY})
    target_compile_definitions(FolioCore PUBLIC FOLIO_LINKED_ONNXRUNTIME=1)
endif()

if(SYSTEM_SENTENCEPIECE_INCLUDE_DIR AND SYSTEM_SENTENCEPIECE_LIBRARY)
    message(STATUS "Folio: Using system SentencePiece at ${SYSTEM_SENTENCEPIECE_LIBRARY}")
    target_include_directories(FolioCore PRIVATE ${SYSTEM_SENTENCEPIECE_INCLUDE_DIR})
    target_link_libraries(FolioCore PUBLIC ${SYSTEM_SENTENCEPIECE_LIBRARY})
    target_compile_definitions(FolioCore PUBLIC FOLIO_HAS_SYSTEM_SENTENCEPIECE=1)
else()
    message(STATUS "Folio: Using built-in SentencePiece Unigram Viterbi tokenizer")
endif()

target_link_libraries(FolioCore PUBLIC
    Qt6::Core
    Qt6::Gui
    Qt6::Qml
    Qt6::Quick
    Qt6::QuickControls2
    Qt6::QuickLayouts
    Qt6::Widgets
    Qt6::Network
    Qt6::Sql
    Qt6::Svg
    Qt6::WebEngineQuick
    SQLite3::SQLite3
)

if(Qt6Keychain_FOUND)
    message(STATUS "Folio: Qt6Keychain enabled")
    target_link_libraries(FolioCore PUBLIC Qt6Keychain::Qt6Keychain)
    target_compile_definitions(FolioCore PUBLIC FOLIO_HAS_QTKEYCHAIN=1)
endif()

if(exiv2_FOUND)
    message(STATUS "Folio: Exiv2 enabled")
    target_link_libraries(FolioCore PUBLIC Exiv2::exiv2lib)
    target_compile_definitions(FolioCore PUBLIC FOLIO_HAS_EXIV2=1)
endif()

if(TARGET PkgConfig::LIBHEIF)
    message(STATUS "Folio: libheif fallback enabled")
    target_link_libraries(FolioCore PUBLIC PkgConfig::LIBHEIF)
    target_compile_definitions(FolioCore PUBLIC FOLIO_HAS_LIBHEIF=1)
endif()

target_compile_definitions(FolioCore PUBLIC
    FOLIO_APP_VERSION="${PROJECT_VERSION}"
    FOLIO_REPO_SLUG="${FOLIO_REPO_SLUG}"
    FOLIO_BUNDLED_GOOGLE_CLIENT_ID="${FOLIO_GOOGLE_CLIENT_ID}"
    FOLIO_BUNDLED_GOOGLE_CLIENT_SECRET="${FOLIO_GOOGLE_CLIENT_SECRET}"
)

qt_add_executable(folio-linux
    src/app/main.cpp
    resources/resources.qrc
)

set(FOLIO_QML_FILES
    src/qml/MaterialIcon.qml
    src/qml/FolioIconButton.qml
    src/qml/FolioPillButton.qml
    src/qml/BatchEditDialog.qml
    src/qml/FolioConfirmDialog.qml
    src/qml/MainWindow.qml
    src/qml/SidebarPane.qml
    src/qml/GalleryGridView.qml
    src/qml/ArtworkDetailView.qml
    src/qml/InspectorPane.qml
    src/qml/ChipTokenEditor.qml
    src/qml/SingleValueSuggestionsRow.qml
    src/qml/ImportArtworkDialog.qml
    src/qml/XLinkImportDialog.qml
    src/qml/PixivLoginDialog.qml
    src/qml/GoogleSyncDialog.qml
    src/qml/HelpDialog.qml
    src/qml/UpdateDialog.qml
)

foreach(QML_FILE ${FOLIO_QML_FILES})
    get_filename_component(QML_BASENAME "${QML_FILE}" NAME)
    set_source_files_properties("${QML_FILE}" PROPERTIES QT_RESOURCE_ALIAS "${QML_BASENAME}")
endforeach()

qt_add_qml_module(folio-linux
    URI Folio
    VERSION 1.0
    RESOURCE_PREFIX /qt/qml
    SOURCES
        src/app/FolioTheme.hpp
        src/app/FolioTheme.cpp
    QML_FILES ${FOLIO_QML_FILES}
)

target_include_directories(folio-linux PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src/app
)
target_link_libraries(folio-linux PRIVATE FolioCore)

# Install rules (FHS / Arch Linux compatible)
include(GNUInstallDirs)
install(TARGETS folio-linux
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)
install(FILES resources/desktop/io.github.burugou05.folio.desktop
    DESTINATION ${CMAKE_INSTALL_DATADIR}/applications
)
install(FILES resources/desktop/io.github.burugou05.folio.metainfo.xml
    DESTINATION ${CMAKE_INSTALL_DATADIR}/metainfo
)
install(FILES resources/icons/folio-linux.svg
    DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps
    RENAME folio-linux.svg
)
foreach(ICON_SIZE 16 32 48 64 128 256 512)
    install(FILES "resources/icons/folio-linux-${ICON_SIZE}.png"
        DESTINATION "${CMAKE_INSTALL_DATADIR}/icons/hicolor/${ICON_SIZE}x${ICON_SIZE}/apps"
        RENAME folio-linux.png
    )
endforeach()

if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/oauth-defaults.json")
    install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/oauth-defaults.json"
        DESTINATION ${CMAKE_INSTALL_DATADIR}/folio-linux
    )
endif()

if(FOLIO_BUILD_TESTS)
    enable_testing()
    add_executable(folio-tests
        tests/test_main.cpp
    )
    target_link_libraries(folio-tests PRIVATE FolioCore Qt6::Test)
    add_test(NAME folio-tests COMMAND folio-tests)

    # Scripted offscreen UI smoke test: fails on any QML runtime warning
    set(FOLIO_SMOKE_HOME "${CMAKE_CURRENT_BINARY_DIR}/ui-smoke-home")
    add_test(NAME folio-ui-smoke
        COMMAND ${CMAKE_COMMAND} -E env
            "FOLIO_UI_SMOKE_TEST=1"
            "QT_QPA_PLATFORM=offscreen"
            "XDG_DATA_HOME=${FOLIO_SMOKE_HOME}/data"
            "XDG_CONFIG_HOME=${FOLIO_SMOKE_HOME}/config"
            "XDG_CACHE_HOME=${FOLIO_SMOKE_HOME}/cache"
            $<TARGET_FILE:folio-linux>)
    set_tests_properties(folio-ui-smoke PROPERTIES TIMEOUT 60)
    set_property(TEST folio-ui-smoke APPEND PROPERTY FIXTURES_REQUIRED folio-ui-smoke-clean)
    add_test(NAME folio-ui-smoke-clean COMMAND ${CMAKE_COMMAND} -E rm -rf "${FOLIO_SMOKE_HOME}")
    set_tests_properties(folio-ui-smoke-clean PROPERTIES FIXTURES_SETUP folio-ui-smoke-clean)
endif()
