# Top-level build: defines the tympanicz executable, its C++ sources, QML module and themes.
cmake_minimum_required(VERSION 3.21)
project(tympanicz VERSION 0.11.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt6 6.5 REQUIRED COMPONENTS Quick QuickControls2 Multimedia Network Widgets)
qt_standard_project_setup(REQUIRES 6.5)

qt_add_executable(tympanicz
    src/app/main.cpp
    src/app/AppContext.h src/app/AppContext.cpp src/app/AppMedia.cpp src/app/AppSetup.cpp
    src/transfer/Curve25519.h src/transfer/Curve25519.cpp src/transfer/QrCode.h src/transfer/QrCode.cpp src/transfer/SecretChannel.h src/transfer/SecretChannel.cpp
    src/transfer/DeviceLink.h src/transfer/DeviceLink.cpp src/transfer/LoginVault.h src/transfer/LoginVault.cpp src/transfer/SetupBundle.h src/transfer/SetupBundle.cpp src/transfer/SetupTransfer.h src/transfer/SetupTransfer.cpp
    src/library/OfflineMusic.h src/library/OfflineMusic.cpp src/sync/Handoff.h src/sync/Handoff.cpp
    src/app/Tray.h src/app/Tray.cpp
    src/app/MediaRemote.h src/app/MediaRemote.cpp src/app/MediaTree.h src/app/MediaTree.cpp
    src/app/Autoplay.h src/app/Autoplay.cpp src/app/OtherDevices.h src/app/OtherDevices.cpp
    src/app/ItemActions.h src/app/ItemActions.cpp src/app/ActionRules.h src/app/DeepLink.h
    src/core/SecretStore.h src/core/SecretStore.cpp src/core/HomeNetwork.h
    src/core/ZipFile.h src/core/ZipFile.cpp
    src/account/Profile.h src/account/Profile.cpp
    src/account/LocalDocs.h src/account/LocalDocs.cpp
    src/account/SyncClient.h src/account/SyncClient.cpp
    src/abs/AbsClient.h src/abs/AbsClient.cpp src/abs/AbsLists.cpp src/abs/AbsUpload.h src/abs/AbsUpload.cpp
    src/adding/FileAdder.h src/adding/FileAdder.cpp
    src/adding/FileSorter.h src/adding/FileSorter.cpp
    src/adding/TagReader.h src/adding/TagReader.cpp
    src/library/LibraryModel.h src/library/LibraryModel.cpp src/library/Suggestions.cpp
    src/library/MixPlaylists.h src/library/MixPlaylists.cpp
    src/library/MixImporter.h src/library/MixImporter.cpp
    src/library/PlaylistFile.h src/library/PlaylistFile.cpp
    src/downloads/DownloadManager.h src/downloads/DownloadManager.cpp src/downloads/DownloadFolder.cpp
    src/downloads/MadeBook.h src/downloads/MadeBook.cpp
    src/media/ByteRanges.h src/media/RemoteFile.h src/media/RemoteFile.cpp src/media/StreamServer.h src/media/StreamServer.cpp
    src/media/MediaWorker.h src/media/MediaWorker.cpp src/media/MediaStore.h src/media/MediaStore.cpp
    src/sync/ProgressSync.h src/sync/ProgressSync.cpp
    src/podcasts/Podcasts.h src/podcasts/Podcasts.cpp
    src/wrapped/PlayLog.h src/wrapped/PlayLog.cpp src/wrapped/YearStats.h src/wrapped/YearStats.cpp src/wrapped/Wrapped.h src/wrapped/Wrapped.cpp
    src/player/PlayerEngine.h src/player/PlayerEngine.cpp src/player/PlayerEngineTrims.cpp src/player/PlayerEngineGapless.cpp
    src/player/ChannelMixer.h src/player/ChannelMixer.cpp
    src/player/CleanupDsp.h src/player/CleanupDsp.cpp
    src/player/AudioCleanup.h src/player/PcmOutput.h src/player/AudioCleanup.cpp src/player/PcmOutput.cpp
    src/player/SleepTimer.h src/player/SleepTimer.cpp
    src/player/PlaybackQueue.h src/player/PlaybackQueue.cpp
    src/lyrics/Lyrics.h src/lyrics/Lyrics.cpp src/lyrics/SpokenText.h src/lyrics/SpokenText.cpp
    src/lyrics/ReadAlong.h src/lyrics/ReadAlong.cpp
    src/ebook/EbookReader.h src/ebook/EbookReader.cpp src/ebook/ComicBook.h src/ebook/ComicBook.cpp
    src/ebook/ReadAloud.h src/ebook/ReadAloud.cpp
    src/ebook/TextBook.h src/ebook/TextBook.cpp
    src/ebook/BookFolder.h src/ebook/BookFolder.cpp
    src/ebook/AudiobookMaker.h src/ebook/AudiobookMaker.cpp src/ebook/AudiobookMakerQueue.cpp
    src/ebook/ChapterVoice.h src/ebook/ChapterVoice.cpp
    src/ebook/ShelfUploader.h src/ebook/ShelfUploader.cpp src/ebook/ChapterPart.h src/ebook/ChapterPart.cpp
    src/core/Device.h src/making/JobDocs.h src/making/JobDocs.cpp src/making/BookTags.h src/making/BookTags.cpp
    src/making/BookSender.h src/making/BookSender.cpp src/making/MakeWorker.h src/making/MakeWorker.cpp
    src/making/MakeRequests.h src/making/MakeRequests.cpp src/making/SharedBooks.h src/making/SharedBooks.cpp
    src/ebook/Read4USetup.h src/ebook/Read4USetup.cpp src/ebook/HostProgram.h
    src/sources/YouTubeSource.h src/sources/YouTubeSource.cpp
    src/sources/NavidromeSource.h src/sources/NavidromeSource.cpp src/sources/NavidromeSync.cpp src/sources/NavidromeDiscover.cpp
    src/sources/FetchClient.h src/sources/FetchClient.cpp
    src/sources/SongMatch.h src/sources/SongMatch.cpp
    src/theme/ThemeEngine.h src/theme/ThemeEngine.cpp
    src/theme/ImagePalette.h src/theme/ImagePalette.cpp
    src/theme/ImageCache.h src/theme/ImageCache.cpp
    src/theme/ShellColors.h src/theme/ShellColors.cpp
    src/theme/ThemeInstaller.h src/theme/ThemeInstaller.cpp
)

set_source_files_properties(qml/motion/Motion.qml qml/components/Ui.qml qml/components/Nav.qml qml/components/Popups.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)
qt_add_qml_module(tympanicz
    URI Tympanicz
    VERSION 1.0
    QML_FILES
        qml/Main.qml
        qml/UiWalk.qml
        qml/SpillCheck.qml
        qml/motion/Motion.qml
        qml/motion/Wipe.qml
        qml/motion/Decode.qml
        qml/motion/SliceCut.qml
        qml/motion/BlockWipe.qml
        qml/motion/Flood.qml
        qml/motion/Grow.qml
        qml/motion/Roll.qml
        qml/motion/Swap.qml
        qml/components/TButton.qml
        qml/components/IconButton.qml
        qml/components/Icon.qml
        qml/components/SettingRow.qml
        qml/components/TCheckBox.qml
        qml/components/TComboBox.qml
        qml/components/TSpinBox.qml
        qml/components/icons.js
        qml/components/TField.qml
        qml/components/TProgress.qml
        qml/components/Cover.qml
        qml/components/Seekbar.qml
        qml/components/ItemCard.qml
        qml/components/LikeButton.qml qml/components/VoiceStatus.qml qml/components/KeepOfflineButton.qml
        qml/components/DownloadPartMenu.qml qml/components/ContinuePill.qml qml/components/DownloadRow.qml
        qml/components/MadeBookRow.qml qml/components/MadeChaptersSheet.qml qml/components/ChapterList.qml qml/components/SharedBookRow.qml qml/components/SharedChaptersSheet.qml qml/components/MakeTarget.qml qml/components/MakeJobRow.qml qml/components/MakeWarning.qml qml/components/VoicePicker.qml qml/components/PresetEditor.qml
        qml/components/ReadAlongView.qml
        qml/components/EpisodeRow.qml qml/components/EpisodeList.qml
        qml/components/WaveBackdrop.qml
        qml/components/WaveZone.qml
        qml/components/Segments.qml
        qml/components/SegmentRing.qml
        qml/components/RingCover.qml
        qml/components/PixelCover.qml
        qml/components/Brackets.qml
        qml/components/TickerBand.qml
        qml/components/GridBackdrop.qml
        qml/components/Disc.qml
        qml/components/GlowEffect.qml
        qml/components/SideChannel.qml
        qml/components/VolumeLevel.qml
        qml/components/Ui.qml
        qml/components/Nav.qml
        qml/components/Popups.qml
        qml/components/Toast.qml
        qml/components/ContextMenu.qml
        qml/components/ThemedMenuItem.qml
        qml/components/StateView.qml
        qml/components/Banner.qml
        qml/components/ChannelTabs.qml
        qml/components/MixerPanel.qml
        qml/components/SearchStation.qml
        qml/components/SongRow.qml
        qml/components/Chip.qml
        qml/components/PageScaffold.qml
        qml/components/TaskSheet.qml
        qml/components/FileDrop.qml
        qml/components/AddFilesSheet.qml
        qml/components/Level.qml
        qml/components/StationTitle.qml
        qml/components/SpeedControl.qml
        qml/components/SleepControl.qml
        qml/pages/LoginPage.qml
        qml/pages/SetupPage.qml
        qml/pages/HomePage.qml
        qml/pages/LibraryPage.qml
        qml/pages/DownloadsPage.qml
        qml/pages/MakePage.qml
        qml/pages/SettingsPage.qml
        qml/pages/settings/SyncSettings.qml
        qml/pages/settings/ThemeEditor.qml
        qml/pages/settings/ThemeLinks.qml
        qml/pages/settings/AccountSettings.qml
        qml/pages/settings/ConnectionSettings.qml
        qml/pages/settings/PlaybackSettings.qml
        qml/pages/settings/AppearanceSettings.qml
        qml/pages/settings/NavidromeConnect.qml
        qml/pages/settings/FetchConnect.qml
        qml/pages/settings/YouTubeConnect.qml
        qml/pages/settings/Read4USettings.qml
        qml/pages/PlaylistsPage.qml
        qml/pages/StatsPage.qml
        qml/setup/SetupSheet.qml qml/setup/CodeScanner.qml
        qml/wrapped/WrappedView.qml qml/wrapped/WrappedCard.qml qml/wrapped/WrappedArt.qml
        qml/wrapped/WrappedRanking.qml qml/wrapped/WrappedBars.qml qml/wrapped/WrappedTotals.qml
        qml/pages/ReaderView.qml
        qml/pages/ReaderContent.qml
        qml/pages/ComicPages.qml
        qml/pages/YouTubePage.qml
        qml/pages/MusicPage.qml
        qml/pages/ArtistView.qml
        qml/pages/WeeklySheet.qml
        qml/pages/MixesPage.qml
        qml/pages/MixImportSheet.qml
        qml/pages/FindPodcastsSheet.qml
        qml/pages/GetMusicPage.qml
        qml/pages/AudiobookDialog.qml
        qml/desktop/DesktopShell.qml
        qml/desktop/Taskbar.qml
        qml/components/Heading.qml
        qml/components/LineTabs.qml
        qml/desktop/PlayerBar.qml
        qml/desktop/Stage.qml
        qml/desktop/Peek.qml
        qml/desktop/NowPlayingStation.qml
        qml/desktop/NowPlayingPanel.qml
        qml/desktop/LyricsView.qml
        qml/desktop/ItemDialog.qml
        qml/desktop/TrimEditor.qml
        qml/mobile/MobileShell.qml
        qml/mobile/MiniPlayer.qml
        qml/mobile/NowPlayingSheet.qml
        qml/mobile/BottomDock.qml
        qml/mobile/SlimTaskbar.qml
        qml/mobile/MoreSheet.qml qml/mobile/RemoteSheet.qml qml/mobile/RemotePill.qml
        qml/mobile/ListsSheet.qml
        qml/mobile/BackTrail.qml
    RESOURCES
        themes/default-dark.json
        themes/default-light.json
        themes/amoled.json
        themes/system.json
        themes/glass.json
        themes/forest.json
        themes/signal.json
        themes/material-pink.json
        fonts/SofiaSansExtraCondensed-Regular.ttf
        fonts/SofiaSansExtraCondensed-SemiBold.ttf
        fonts/SofiaSansExtraCondensed-Bold.ttf
        fonts/LeagueGothicCondensed-Regular.ttf
        fonts/ArchivoExpanded-Medium.ttf
        fonts/ArchivoExpanded-ExtraBold.ttf
        fonts/ArchivoExpanded-Black.ttf
        fonts/ArchivoExpandedUnderscore-ExtraBold.ttf
        fonts/ArchivoExpandedUnderscore-Black.ttf
        fonts/SpaceMono-Regular.ttf
        fonts/SpaceMono-Bold.ttf
        packaging/linux/io.github.evelynnsrepos.tympanicz.svg
)

# A macOS .app bundle also avoids the "tympanicz" binary clashing with the "Tympanicz/" QML
# module dir on case-insensitive file systems.
set_target_properties(tympanicz PROPERTIES MACOSX_BUNDLE TRUE WIN32_EXECUTABLE TRUE
    QT_ANDROID_PACKAGE_NAME io.github.evelynnsrepos.tympanicz
    QT_ANDROID_APP_NAME Tympanicz
    QT_ANDROID_PACKAGE_SOURCE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/packaging/android
    QT_ANDROID_VERSION_NAME ${PROJECT_VERSION})
if(UNIX AND NOT APPLE AND NOT ANDROID)
    find_package(Qt6 REQUIRED COMPONENTS DBus)
    target_sources(tympanicz PRIVATE src/player/Mpris.h src/player/Mpris.cpp)
    target_link_libraries(tympanicz PRIVATE Qt6::DBus)
    target_sources(tympanicz PRIVATE src/player/PulseGuard.h src/player/PulseGuard.cpp)
    target_link_libraries(tympanicz PRIVATE ${CMAKE_DL_LIBS})
    target_link_options(tympanicz PRIVATE -Wl,--export-dynamic-symbol=pa_context_get_state)   # PulseGuard
    target_compile_definitions(tympanicz PRIVATE TYMPANICZ_MPRIS TYMPANICZ_PULSE_GUARD)
endif()
if(ANDROID)
    # Media session, notification and Android Auto; the Java side is in packaging/android/src.
    target_sources(tympanicz PRIVATE src/app/AndroidMedia.h src/app/AndroidMedia.cpp)
    find_package(Qt6 REQUIRED COMPONENTS CorePrivate)   # main.cpp: starting without a window
    target_link_libraries(tympanicz PRIVATE Qt6::CorePrivate)
    # Android has no OpenSSL that apps may use and Qt doesn't bring one: without this, no https address opens.
    include(FetchContent)
    FetchContent_Declare(android_openssl
        URL https://github.com/KDAB/android_openssl/archive/b71f1470962019bd89534a2919f5925f93bc5779.tar.gz
        URL_HASH SHA256=6c1dfff0af367bba2f2c2a27f1c2061019537524dc7892ee8efbdc8e1c6224fa)
    FetchContent_MakeAvailable(android_openssl)
    include(${android_openssl_SOURCE_DIR}/android_openssl.cmake)
    add_android_openssl_libraries(tympanicz)
endif()
# App icon: Windows .rc, macOS .icns, iOS asset catalog (Android picks up packaging/android/res).
if(WIN32)
    target_sources(tympanicz PRIVATE packaging/windows/tympanicz.rc)
elseif(IOS)
    target_sources(tympanicz PRIVATE packaging/ios/Assets.xcassets)
    set_source_files_properties(packaging/ios/Assets.xcassets PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
    set_target_properties(tympanicz PROPERTIES XCODE_ATTRIBUTE_ASSETCATALOG_COMPILER_APPICON_NAME AppIcon)
elseif(APPLE)
    target_sources(tympanicz PRIVATE packaging/macos/tympanicz.icns)
    set_source_files_properties(packaging/macos/tympanicz.icns PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
    set_target_properties(tympanicz PROPERTIES MACOSX_BUNDLE_ICON_FILE tympanicz.icns)
endif()
if(WIN32)
    target_sources(tympanicz PRIVATE src/player/MediaKeys.h src/player/MediaKeysWin.cpp)
    target_compile_definitions(tympanicz PRIVATE TYMPANICZ_MEDIAKEYS)
elseif(APPLE)
    enable_language(OBJCXX)
    target_sources(tympanicz PRIVATE src/player/MediaKeys.h src/player/MediaKeysMac.mm)
    target_link_libraries(tympanicz PRIVATE "-framework MediaPlayer")
    target_compile_definitions(tympanicz PRIVATE TYMPANICZ_MEDIAKEYS)
endif()
# Read-aloud for ebooks: optional, needs the Qt TextToSpeech module (qtspeech).
find_package(Qt6 QUIET COMPONENTS TextToSpeech)
if(TARGET Qt6::TextToSpeech)
    target_link_libraries(tympanicz PRIVATE Qt6::TextToSpeech)
    target_compile_definitions(tympanicz PRIVATE TYMPANICZ_TTS)
endif()
# EPUB unzip needs zlib: the system one, or built from source where there is none (Windows).
find_package(ZLIB QUIET)
if(NOT ZLIB_FOUND)
    include(FetchContent)
    FetchContent_Declare(zlib
        URL https://github.com/madler/zlib/releases/download/v1.3.1/zlib-1.3.1.tar.gz
        URL_HASH SHA256=9a93b2b7dfdac77ceba5a558a580e74667dd6fede4585b91eefb60f03b72df23)
    FetchContent_MakeAvailable(zlib)
    target_include_directories(zlibstatic INTERFACE ${zlib_SOURCE_DIR} ${zlib_BINARY_DIR})
    add_library(ZLIB::ZLIB ALIAS zlibstatic)
endif()
target_link_libraries(tympanicz PRIVATE ZLIB::ZLIB)
# Reading QR codes with the camera (src/transfer/QrScanner). Showing them needs nothing.
option(TYMPANICZ_SCANNER "Scan QR codes with the camera" ${ANDROID})
if(TYMPANICZ_SCANNER)
    include(FetchContent)
    set(ZXING_WRITERS OFF CACHE STRING "" FORCE)
    set(ZXING_READERS ON CACHE BOOL "" FORCE)
    set(ZXING_EXAMPLES OFF CACHE BOOL "" FORCE)
    set(ZXING_C_API OFF CACHE BOOL "" FORCE)
    set(ZXING_BLACKBOX_TESTS OFF CACHE BOOL "" FORCE)
    set(ZXING_UNIT_TESTS OFF CACHE BOOL "" FORCE)
    set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(zxing
        URL https://github.com/zxing-cpp/zxing-cpp/archive/refs/tags/v2.3.0.tar.gz
        URL_HASH SHA256=64e4139103fdbc57752698ee15b5f0b0f7af9a0331ecbdc492047e0772c417ba)
    FetchContent_MakeAvailable(zxing)
    if(NOT MSVC)   # fast enough for a live picture, and without its debug files, also in a debug build
        target_compile_options(ZXing PRIVATE -O2 -DNDEBUG)
    endif()
    target_sources(tympanicz PRIVATE src/transfer/QrScanner.h src/transfer/QrScanner.cpp)
    target_compile_definitions(tympanicz PRIVATE TYMPANICZ_SCANNER)
    target_link_libraries(tympanicz PRIVATE ZXing::ZXing)
endif()
include(cmake/Archive.cmake)
# Logins live in the OS keychain through QtKeychain: built from source as a static library, or the
# system's copy for distro packages (they build without network).
if(TYMPANICZ_SYSTEM_KEYCHAIN)
    find_package(Qt6Keychain REQUIRED)
else()
    include(FetchContent)
    find_package(PkgConfig QUIET)
    if(PkgConfig_FOUND AND UNIX AND NOT APPLE AND NOT ANDROID)
        pkg_check_modules(LIBSECRET QUIET libsecret-1)
    endif()
    set(LIBSECRET_SUPPORT ${LIBSECRET_FOUND} CACHE BOOL "" FORCE)   # else KWallet over D-Bus only
    set(BUILD_WITH_QT6 ON CACHE BOOL "" FORCE)
    set(BUILD_TRANSLATIONS OFF CACHE BOOL "" FORCE)
    set(BUILD_TEST_APPLICATION OFF CACHE BOOL "" FORCE)
    set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
    set(BUILD_TESTING OFF CACHE BOOL "" FORCE)   # QtKeychain's own tests need a desktop keyring
    FetchContent_Declare(qtkeychain
        GIT_REPOSITORY https://github.com/frankosterfeld/qtkeychain.git
        GIT_TAG 0.15.0
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(qtkeychain)
endif()
target_link_libraries(tympanicz PRIVATE qt6keychain tympanicz_archive)
target_include_directories(tympanicz PRIVATE src)
target_link_libraries(tympanicz PRIVATE Qt6::Quick Qt6::QuickControls2 Qt6::Multimedia Qt6::Network Qt6::Widgets)

option(TYMPANICZ_TESTS "Build unit tests" OFF)
if(TYMPANICZ_TESTS)
    enable_testing()
    find_package(Qt6 REQUIRED COMPONENTS Test)
    set(MEDIA_SOURCES src/media/RemoteFile.cpp src/media/StreamServer.cpp src/media/MediaWorker.cpp src/media/MediaStore.cpp)
    qt_add_executable(test_theme tests/test_theme.cpp
        src/theme/ImagePalette.cpp src/theme/ImageCache.cpp src/theme/ShellColors.cpp
        src/theme/ThemeInstaller.cpp src/theme/ThemeEngine.cpp)
    qt_add_resources(test_theme theme_defaults PREFIX "/qt/qml/Tympanicz"
        FILES themes/default-dark.json themes/default-light.json)
    target_include_directories(test_theme PRIVATE src)
    target_link_libraries(test_theme PRIVATE Qt6::Gui Qt6::Network Qt6::Test)
    add_test(NAME test_theme COMMAND test_theme)
    set_tests_properties(test_theme PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    qt_add_executable(test_queue tests/test_queue.cpp src/player/PlaybackQueue.cpp)
    target_include_directories(test_queue PRIVATE src)
    target_link_libraries(test_queue PRIVATE Qt6::Core Qt6::Test)
    add_test(NAME test_queue COMMAND test_queue)
    qt_add_executable(test_mixes tests/test_mixes.cpp src/library/MixPlaylists.cpp src/library/MixImporter.cpp
        src/library/PlaylistFile.cpp src/core/ZipFile.cpp src/sources/SongMatch.cpp src/sources/NavidromeSource.cpp src/sources/NavidromeSync.cpp src/sources/NavidromeDiscover.cpp
        src/sources/YouTubeSource.cpp)
    target_include_directories(test_mixes PRIVATE src)
    target_link_libraries(test_mixes PRIVATE Qt6::Network Qt6::Test ZLIB::ZLIB)
    add_test(NAME test_mixes COMMAND test_mixes)
    qt_add_executable(test_abs tests/test_abs.cpp tests/FakeServer.h src/abs/AbsClient.cpp src/abs/AbsLists.cpp
        src/sync/ProgressSync.cpp src/downloads/DownloadManager.cpp src/downloads/DownloadFolder.cpp src/downloads/MadeBook.cpp src/lyrics/SpokenText.cpp
        src/ebook/EbookReader.cpp src/ebook/ComicBook.cpp ${MEDIA_SOURCES}
        src/core/ZipFile.cpp)
    target_include_directories(test_abs PRIVATE src)
    target_link_libraries(test_abs PRIVATE Qt6::Gui Qt6::Network Qt6::Test ZLIB::ZLIB tympanicz_archive)
    add_test(NAME test_abs COMMAND test_abs)
    set_tests_properties(test_abs PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    qt_add_executable(test_podcasts tests/test_podcasts.cpp tests/FakeServer.h src/podcasts/Podcasts.cpp src/abs/AbsClient.cpp
        src/abs/AbsLists.cpp src/sync/ProgressSync.cpp src/downloads/DownloadManager.cpp src/downloads/DownloadFolder.cpp
        src/downloads/MadeBook.cpp src/lyrics/SpokenText.cpp ${MEDIA_SOURCES})
    target_include_directories(test_podcasts PRIVATE src)
    target_link_libraries(test_podcasts PRIVATE Qt6::Gui Qt6::Network Qt6::Test)
    add_test(NAME test_podcasts COMMAND test_podcasts)
    set_tests_properties(test_podcasts PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    qt_add_executable(test_lyrics tests/test_lyrics.cpp src/lyrics/Lyrics.cpp)
    target_include_directories(test_lyrics PRIVATE src)
    target_link_libraries(test_lyrics PRIVATE Qt6::Network Qt6::Test)
    add_test(NAME test_lyrics COMMAND test_lyrics)
    qt_add_executable(test_readalong tests/test_readalong.cpp tests/FakeServer.h src/lyrics/ReadAlong.cpp src/lyrics/SpokenText.cpp src/lyrics/Lyrics.cpp
        src/abs/AbsClient.cpp src/abs/AbsLists.cpp src/downloads/DownloadManager.cpp src/downloads/DownloadFolder.cpp src/downloads/MadeBook.cpp
        ${MEDIA_SOURCES} src/player/PlayerEngine.cpp src/player/PlayerEngineTrims.cpp src/player/PlayerEngineGapless.cpp
        src/player/SleepTimer.cpp src/player/AudioCleanup.cpp src/player/PcmOutput.cpp src/player/CleanupDsp.cpp)
    target_include_directories(test_readalong PRIVATE src)
    target_link_libraries(test_readalong PRIVATE Qt6::Gui Qt6::Multimedia Qt6::Network Qt6::Test)
    add_test(NAME test_readalong COMMAND test_readalong)
    set_tests_properties(test_readalong PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    qt_add_executable(test_ebook tests/test_ebook.cpp src/downloads/MadeBook.cpp src/lyrics/SpokenText.cpp src/ebook/EbookReader.cpp src/ebook/ComicBook.cpp src/core/ZipFile.cpp src/ebook/ReadAloud.cpp src/ebook/TextBook.cpp src/sync/ProgressSync.cpp src/abs/AbsClient.cpp src/abs/AbsLists.cpp src/core/SecretStore.cpp)
    target_include_directories(test_ebook PRIVATE src)
    target_link_libraries(test_ebook PRIVATE Qt6::Gui ZLIB::ZLIB Qt6::Network Qt6::Test qt6keychain tympanicz_archive)
    add_test(NAME test_ebook COMMAND test_ebook)
    qt_add_executable(test_read4u tests/test_read4u.cpp src/ebook/Read4USetup.cpp)
    target_include_directories(test_read4u PRIVATE src)
    target_link_libraries(test_read4u PRIVATE Qt6::Core Qt6::Test)
    add_test(NAME test_read4u COMMAND test_read4u)
    qt_add_executable(test_chapterpart tests/test_chapterpart.cpp src/ebook/ChapterPart.cpp src/ebook/ChapterVoice.cpp src/ebook/Read4USetup.cpp
        src/lyrics/SpokenText.cpp)
    target_include_directories(test_chapterpart PRIVATE src)
    target_link_libraries(test_chapterpart PRIVATE Qt6::Multimedia Qt6::Test)
    add_test(NAME test_chapterpart COMMAND test_chapterpart)
    set_tests_properties(test_chapterpart PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    qt_add_executable(test_maker tests/test_maker.cpp tests/FakeServer.h tests/FakeSecrets.h src/ebook/AudiobookMaker.cpp src/ebook/AudiobookMakerQueue.cpp src/ebook/BookFolder.cpp
        src/ebook/ChapterVoice.cpp src/ebook/ChapterPart.cpp src/ebook/Read4USetup.cpp src/ebook/EbookReader.cpp src/ebook/ComicBook.cpp src/ebook/ReadAloud.cpp
        src/ebook/TextBook.cpp src/ebook/ShelfUploader.cpp src/making/MakeWorker.cpp src/making/SharedBooks.cpp src/making/JobDocs.cpp src/account/LocalDocs.cpp
        src/account/SyncClient.cpp src/account/Profile.cpp src/abs/AbsClient.cpp src/abs/AbsLists.cpp src/abs/AbsUpload.cpp src/core/ZipFile.cpp
        src/downloads/DownloadManager.cpp src/downloads/DownloadFolder.cpp src/downloads/MadeBook.cpp src/lyrics/SpokenText.cpp ${MEDIA_SOURCES})
    target_include_directories(test_maker PRIVATE src)
    target_link_libraries(test_maker PRIVATE Qt6::Gui Qt6::Multimedia Qt6::Network Qt6::Test ZLIB::ZLIB tympanicz_archive)
    add_test(NAME test_maker COMMAND test_maker)
    set_tests_properties(test_maker PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    qt_add_executable(test_making tests/test_making.cpp src/making/JobDocs.cpp src/making/BookTags.cpp src/making/BookSender.cpp
        src/making/MakeRequests.cpp src/account/LocalDocs.cpp src/account/SyncClient.cpp src/account/Profile.cpp src/abs/AbsClient.cpp
        src/abs/AbsLists.cpp src/abs/AbsUpload.cpp src/downloads/MadeBook.cpp src/lyrics/SpokenText.cpp)
    target_include_directories(test_making PRIVATE src)
    target_link_libraries(test_making PRIVATE Qt6::Gui Qt6::Network Qt6::Test)
    add_test(NAME test_making COMMAND test_making)
    set_tests_properties(test_making PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    qt_add_executable(test_profile tests/test_profile.cpp src/account/Profile.cpp src/account/LocalDocs.cpp
        src/account/SyncClient.cpp src/core/SecretStore.cpp)
    target_include_directories(test_profile PRIVATE src)
    target_link_libraries(test_profile PRIVATE Qt6::Network Qt6::Test qt6keychain)
    add_test(NAME test_profile COMMAND test_profile)
    qt_add_executable(test_cleanup tests/test_cleanup.cpp src/player/CleanupDsp.cpp)
    target_include_directories(test_cleanup PRIVATE src)
    target_link_libraries(test_cleanup PRIVATE Qt6::Core Qt6::Test)
    add_test(NAME test_cleanup COMMAND test_cleanup)
    qt_add_executable(test_handoff tests/test_handoff.cpp src/sync/Handoff.cpp src/player/PlaybackQueue.cpp src/player/ChannelMixer.cpp
        src/player/PlayerEngine.cpp src/player/PlayerEngineTrims.cpp src/player/PlayerEngineGapless.cpp src/player/SleepTimer.cpp src/player/AudioCleanup.cpp src/player/PcmOutput.cpp src/player/CleanupDsp.cpp)
    target_include_directories(test_handoff PRIVATE src)
    target_link_libraries(test_handoff PRIVATE Qt6::Multimedia Qt6::Test)
    add_test(NAME test_handoff COMMAND test_handoff)
    set_tests_properties(test_handoff PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    qt_add_executable(test_remote tests/test_remote.cpp tests/FakeServer.h tests/FakeSecrets.h src/app/MediaRemote.cpp src/app/MediaTree.cpp
        src/sync/Handoff.cpp src/player/PlaybackQueue.cpp src/player/ChannelMixer.cpp src/player/PlayerEngine.cpp
        src/player/PlayerEngineTrims.cpp src/player/PlayerEngineGapless.cpp src/player/SleepTimer.cpp src/player/AudioCleanup.cpp src/player/PcmOutput.cpp src/player/CleanupDsp.cpp
        src/library/LibraryModel.cpp src/library/Suggestions.cpp src/library/OfflineMusic.cpp src/library/MixPlaylists.cpp
        src/sources/NavidromeSource.cpp src/sources/NavidromeSync.cpp src/sources/NavidromeDiscover.cpp src/abs/AbsClient.cpp src/abs/AbsLists.cpp
        src/downloads/DownloadManager.cpp src/downloads/DownloadFolder.cpp src/downloads/MadeBook.cpp src/lyrics/SpokenText.cpp ${MEDIA_SOURCES})
    target_include_directories(test_remote PRIVATE src)
    target_link_libraries(test_remote PRIVATE Qt6::Gui Qt6::Multimedia Qt6::Network Qt6::Test)
    add_test(NAME test_remote COMMAND test_remote)
    set_tests_properties(test_remote PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    # Two copies of OtherDevices with a small stand-in for the sync server between them
    qt_add_executable(test_devices tests/test_devices.cpp tests/FakeSecrets.h src/app/OtherDevices.cpp src/app/MediaRemote.cpp
        src/account/SyncClient.cpp src/account/LocalDocs.cpp src/account/Profile.cpp
        src/player/PlaybackQueue.cpp src/player/ChannelMixer.cpp src/player/PlayerEngine.cpp src/player/PlayerEngineTrims.cpp
        src/player/PlayerEngineGapless.cpp src/player/SleepTimer.cpp src/player/AudioCleanup.cpp src/player/PcmOutput.cpp src/player/CleanupDsp.cpp)
    target_include_directories(test_devices PRIVATE src)
    target_link_libraries(test_devices PRIVATE Qt6::Gui Qt6::Multimedia Qt6::Network Qt6::Test)
    add_test(NAME test_devices COMMAND test_devices)
    set_tests_properties(test_devices PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    qt_add_executable(test_offline tests/test_offline.cpp src/library/OfflineMusic.cpp src/library/MixPlaylists.cpp
        src/sources/NavidromeSource.cpp src/sources/NavidromeSync.cpp src/sources/NavidromeDiscover.cpp src/abs/AbsClient.cpp src/abs/AbsLists.cpp
        src/downloads/DownloadManager.cpp src/downloads/DownloadFolder.cpp src/downloads/MadeBook.cpp src/lyrics/SpokenText.cpp ${MEDIA_SOURCES})
    target_include_directories(test_offline PRIVATE src)
    target_link_libraries(test_offline PRIVATE Qt6::Network Qt6::Gui Qt6::Test)
    add_test(NAME test_offline COMMAND test_offline)

    qt_add_executable(test_sources tests/test_sources.cpp src/sources/YouTubeSource.cpp src/sources/NavidromeSource.cpp src/sources/NavidromeSync.cpp src/sources/NavidromeDiscover.cpp
        src/sources/FetchClient.cpp tests/FakeServer.h tests/FakeSecrets.h)
    target_include_directories(test_sources PRIVATE src)
    target_link_libraries(test_sources PRIVATE Qt6::Network Qt6::Test)
    add_test(NAME test_sources COMMAND test_sources)
    # Two devices in one program: the code, the connection and the setup that goes over
    qt_add_executable(test_transfer tests/test_transfer.cpp tests/FakeServer.h tests/FakeSecrets.h
        src/transfer/Curve25519.cpp src/transfer/QrCode.cpp src/transfer/SecretChannel.cpp src/transfer/DeviceLink.cpp
        src/transfer/SetupBundle.cpp src/transfer/SetupTransfer.cpp src/account/LocalDocs.cpp src/account/SyncClient.cpp src/account/Profile.cpp
        src/abs/AbsClient.cpp src/abs/AbsLists.cpp src/sources/FetchClient.cpp
        src/sources/NavidromeSource.cpp src/sources/NavidromeSync.cpp src/sources/NavidromeDiscover.cpp)
    target_include_directories(test_transfer PRIVATE src)
    target_link_libraries(test_transfer PRIVATE Qt6::Gui Qt6::Network Qt6::Test)
    if(TYMPANICZ_SCANNER)
        target_sources(test_transfer PRIVATE src/transfer/QrScanner.cpp)
        target_compile_definitions(test_transfer PRIVATE TYMPANICZ_SCANNER)
        target_link_libraries(test_transfer PRIVATE Qt6::Multimedia ZXing::ZXing)
    endif()
    add_test(NAME test_transfer COMMAND test_transfer)
    set_tests_properties(test_transfer PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    qt_add_executable(test_logins tests/test_logins.cpp tests/FakeServer.h tests/FakeSecrets.h
        src/transfer/Curve25519.cpp src/transfer/SecretChannel.cpp src/transfer/LoginVault.cpp
        src/account/LocalDocs.cpp src/account/SyncClient.cpp src/account/Profile.cpp src/abs/AbsClient.cpp src/abs/AbsLists.cpp
        src/sources/FetchClient.cpp src/sources/NavidromeSource.cpp src/sources/NavidromeSync.cpp src/sources/NavidromeDiscover.cpp)
    target_include_directories(test_logins PRIVATE src)
    target_link_libraries(test_logins PRIVATE Qt6::Gui Qt6::Network Qt6::Test)
    add_test(NAME test_logins COMMAND test_logins)
    set_tests_properties(test_logins PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    # Autoplay with the real queue and a fake music server
    qt_add_executable(test_autoplay tests/test_autoplay.cpp src/app/Autoplay.h src/app/Autoplay.cpp src/player/PlaybackQueue.cpp
        src/sources/NavidromeSource.cpp src/sources/NavidromeSync.cpp src/sources/NavidromeDiscover.cpp tests/FakeServer.h tests/FakeSecrets.h)
    target_include_directories(test_autoplay PRIVATE src)
    target_link_libraries(test_autoplay PRIVATE Qt6::Network Qt6::Test)
    add_test(NAME test_autoplay COMMAND test_autoplay)
    qt_add_executable(test_wrapped tests/test_wrapped.cpp tests/FakeServer.h tests/FakeSecrets.h src/wrapped/PlayLog.cpp src/wrapped/YearStats.cpp
        src/wrapped/Wrapped.cpp src/account/LocalDocs.cpp src/abs/AbsClient.cpp src/abs/AbsLists.cpp
        src/sources/NavidromeSource.cpp src/sources/NavidromeSync.cpp src/sources/NavidromeDiscover.cpp)
    target_include_directories(test_wrapped PRIVATE src)
    target_link_libraries(test_wrapped PRIVATE Qt6::Gui Qt6::Network Qt6::Test)
    add_test(NAME test_wrapped COMMAND test_wrapped)
    set_tests_properties(test_wrapped PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    qt_add_executable(test_adding tests/test_adding.cpp tests/FakeServer.h tests/FakeSecrets.h src/adding/FileAdder.cpp
        src/adding/FileSorter.cpp src/adding/TagReader.cpp src/abs/AbsClient.cpp src/abs/AbsLists.cpp src/abs/AbsUpload.cpp
        src/downloads/MadeBook.cpp src/lyrics/SpokenText.cpp src/sources/FetchClient.cpp)
    target_include_directories(test_adding PRIVATE src)
    target_link_libraries(test_adding PRIVATE Qt6::Gui Qt6::Multimedia Qt6::Network Qt6::Test)
    add_test(NAME test_adding COMMAND test_adding)
    set_tests_properties(test_adding PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    qt_add_executable(test_player tests/test_player.cpp tests/FakeServer.h src/player/PlayerEngine.cpp src/player/PlayerEngineTrims.cpp src/player/PlayerEngineGapless.cpp
        src/player/SleepTimer.cpp src/player/AudioCleanup.cpp src/player/PcmOutput.cpp src/player/CleanupDsp.cpp)
    target_include_directories(test_player PRIVATE src)
    target_link_libraries(test_player PRIVATE Qt6::Gui Qt6::Multimedia Qt6::Network Qt6::Test)
    add_test(NAME test_player COMMAND test_player)
    set_tests_properties(test_player PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    qt_add_executable(test_media tests/test_media.cpp tests/FakeServer.h ${MEDIA_SOURCES} src/player/PlayerEngine.cpp
        src/player/PlayerEngineTrims.cpp src/player/PlayerEngineGapless.cpp src/player/SleepTimer.cpp src/player/AudioCleanup.cpp src/player/PcmOutput.cpp src/player/CleanupDsp.cpp)
    target_include_directories(test_media PRIVATE src)
    target_link_libraries(test_media PRIVATE Qt6::Gui Qt6::Multimedia Qt6::Network Qt6::Test)
    add_test(NAME test_media COMMAND test_media)
    set_tests_properties(test_media PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    qt_add_executable(test_mixer tests/test_mixer.cpp)
    target_include_directories(test_mixer PRIVATE src)
    target_link_libraries(test_mixer PRIVATE Qt6::Core Qt6::Test)
    add_test(NAME test_mixer COMMAND test_mixer)
    qt_add_executable(test_nav tests/test_nav.cpp)
    target_include_directories(test_nav PRIVATE src)
    target_link_libraries(test_nav PRIVATE Qt6::Core Qt6::Test)
    add_test(NAME test_nav COMMAND test_nav)
    set_tests_properties(test_ebook PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
endif()

include(GNUInstallDirs)
install(TARGETS tympanicz BUNDLE DESTINATION . RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
if(UNIX AND NOT APPLE AND NOT ANDROID)
    install(FILES packaging/linux/io.github.evelynnsrepos.tympanicz.desktop
            DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
    install(FILES packaging/linux/io.github.evelynnsrepos.tympanicz.metainfo.xml
            DESTINATION ${CMAKE_INSTALL_DATADIR}/metainfo)
    install(FILES packaging/linux/io.github.evelynnsrepos.tympanicz.svg
            DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
    include(packaging/linux/Packages.cmake)
endif()
