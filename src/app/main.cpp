// SPDX-FileCopyrightText: 2026 The OpenLumiere Authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "action_registry.h"
#include "data_paths.h"
#include "engine_client.h"
#include "engine_locator.h"
#include "file_open_filter.h"
#include "folder_playlist.h"
#include "frame_capture.h"
#include "history_store.h"
#include "languages.h"
#include "last_session.h"
#include "launch_request.h"
#include "actions_vm.h"
#include "input_controller.h"
#include "keymap_service.h"
#include "mpv_thumbnailer.h"
#include "picture_controls.h"
#include "picture_vm.h"
#include "thumbnail_image_provider.h"
#include "thumbnail_service.h"
#include "keymap_vm.h"
#include "logging.h"
#include "open_popups.h"
#include "media_identifier.h"
#include "mpv_backend.h"
#include "osd.h"
#include "osd_vm.h"
#include "playback_actions.h"
#include "player_preferences.h"
#include "player_vm.h"
#include "power_inhibitor.h"
#include "recent_files.h"
#include "recent_vm.h"
#include "release_feed.h"
#include "playlist_vm.h"
#include "resume_service.h"
#include "self_test.h"
#include "settings_file.h"
#include "settings_store.h"
#include "settings_vm.h"
#include "stay_on_top.h"
#include "subtitle_service.h"
#include "subtitles_vm.h"
#include "shell_vm.h"
#include "single_window.h"
#include "sleep_guard.h"
#include "taskbar_recent.h"
#include "update_installer.h"
#include "update_checker.h"
#include "updates_vm.h"

#include <QCommandLineParser>
#include <QCoreApplication>
#include <QDesktopServices>
#include <QDir>
#include <QFileInfo>
#include <QPointer>

#include <algorithm>
#include <QProcess>
#include <QStandardPaths>
#include <QTranslator>
#include <QGuiApplication>
#include <QIcon>
#include <QLibraryInfo>
#include <QLocale>
#include <QLoggingCategory>
#include <QQmlApplicationEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QTimer>
#include <QUrl>
#include <QtQml/qqmlextensionplugin.h>

#include <clocale>
#include <cstdio>
#include <cstring>
#include <memory>

#ifdef Q_OS_WIN
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#endif

Q_IMPORT_QML_PLUGIN(OpenLumiere_VideoPlugin)
Q_IMPORT_QML_PLUGIN(OpenLumiere_VmPlugin)
Q_IMPORT_QML_PLUGIN(OpenLumiere_UiPlugin)

Q_LOGGING_CATEGORY(lcApp, "ol.app")

namespace {

#ifdef Q_OS_WIN
// The executable is GUI-subsystem (no console window). When started from a
// terminal, borrow its console so --self-test, --help and logs still print.
// Redirected output (pipes, CI) already works and is left alone.
void attachParentConsole()
{
    if (GetFileType(GetStdHandle(STD_OUTPUT_HANDLE)) != FILE_TYPE_UNKNOWN)
        return;
    if (!AttachConsole(ATTACH_PARENT_PROCESS))
        return;
    FILE *stream = nullptr;
    freopen_s(&stream, "CONOUT$", "w", stdout);
    freopen_s(&stream, "CONOUT$", "w", stderr);
}
#endif

bool hasArg(int argc, char **argv, const char *flag)
{
    for (int i = 1; i < argc; ++i)
        if (std::strcmp(argv[i], flag) == 0)
            return true;
    return false;
}

} // namespace

int main(int argc, char **argv)
{
#ifdef Q_OS_WIN
    attachParentConsole();
#endif
    QCoreApplication::setApplicationName(QStringLiteral("OpenLumiere"));
    QCoreApplication::setApplicationVersion(QStringLiteral(OL_VERSION));
    QCoreApplication::setOrganizationName(QStringLiteral("OpenLumiere"));

    // Self-test must work without a display (CI), so it never creates a
    // QGuiApplication.
    const bool selfTest = hasArg(argc, argv, "--self-test");

    if (!selfTest) {
        // mpv's VA-API interop needs EGL; Qt's xcb default is GLX.
        if (qEnvironmentVariableIsEmpty("QT_XCB_GL_INTEGRATION"))
            qputenv("QT_XCB_GL_INTEGRATION", "xcb_egl");
        // The libmpv render API used here is OpenGL only.
        QQuickWindow::setGraphicsApi(QSGRendererInterface::OpenGL);
    }

    std::unique_ptr<QCoreApplication> app = selfTest
        ? std::make_unique<QCoreApplication>(argc, argv)
        : std::make_unique<QGuiApplication>(argc, argv);

    QTranslator appTranslator;
    QTranslator qtTranslator;

    // Files opened from Finder arrive as events, possibly before the window.
    ol::FileOpenFilter fileOpen;
    if (!selfTest) {
        app->installEventFilter(&fileOpen);
        QGuiApplication::setWindowIcon(QIcon(QStringLiteral(":/icons/openlumiere-256.png")));
        // Matches the .desktop file: icon and grouping on Wayland and X11.
        QGuiApplication::setDesktopFileName(QStringLiteral(OL_APP_ID));
    }

    // mpv refuses to start unless numbers are formatted the C way.
    std::setlocale(LC_NUMERIC, "C");

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("OpenLumière video player"));
    parser.addHelpOption();
    parser.addVersionOption();
    QCommandLineOption selfTestOpt(QStringLiteral("self-test"),
                                   QStringLiteral("Run a headless playback check and print a JSON report."));
    QCommandLineOption cyclesOpt(QStringLiteral("cycles"),
                                 QStringLiteral("Open and close the video <n> times, then quit."),
                                 QStringLiteral("n"), QStringLiteral("0"));
    QCommandLineOption hwdecOpt(QStringLiteral("hwdec"),
                                QStringLiteral("mpv hwdec mode for this run (overrides the setting)."),
                                QStringLiteral("mode"));
    // The icon's right-click entries on Linux (.desktop actions).
    QCommandLineOption continueOpt(QStringLiteral("continue"),
                                   QStringLiteral("Play the last video from where it was left."));
    QCommandLineOption openOpt(QStringLiteral("open"), QStringLiteral("Start by asking which video to open."));
    // Given by the Flatpak update, which opens the new version while the old
    // one is still closing: that one must not get this start.
    QCommandLineOption afterUpdateOpt(QStringLiteral("after-update"));
    afterUpdateOpt.setFlags(QCommandLineOption::HiddenFromHelp);
    parser.addOptions({selfTestOpt, cyclesOpt, hwdecOpt, continueOpt, openOpt, afterUpdateOpt});
    parser.addPositionalArgument(QStringLiteral("file"), QStringLiteral("Video file or URL to play."));
    parser.process(*app);

    if (selfTest)
        return ol::runSelfTest(15000);

    const QString dataDir = ol::dataDirectory();
    const QString logFile = ol::installLogging(dataDir);
    qCInfo(lcApp).noquote() << "OpenLumière" << QCoreApplication::applicationVersion() << "log:" << logFile
                            << (ol::isPortable() ? "(portable)" : "");

    // OpenLumière Experimental, first run: the regular app's settings and
    // history (before the history database is opened).
    if (ol::adoptRegularData(dataDir))
        qCInfo(lcApp) << "started from the regular app's settings, history and subtitle cache";

    // Small file, read once before any window exists.
    ol::SettingsStore settings;
    ol::SettingsFile settingsFile(&settings, dataDir + QStringLiteral("/settings.json"));
    settingsFile.load();

    // UI language: the setting, else the system's; English when there is no
    // translation. Applied now and again whenever the setting changes.
    const auto applyLanguage = [&] {
        QCoreApplication::removeTranslator(&appTranslator);
        QCoreApplication::removeTranslator(&qtTranslator);
        const QLocale locale = ol::interfaceLocale(settings);
        if (appTranslator.load(locale, QStringLiteral("openlumiere"), QStringLiteral("_"), QStringLiteral(":/i18n")))
            QCoreApplication::installTranslator(&appTranslator);
        // Qt's own texts (file dialog buttons…), where Qt ships them.
        if (qtTranslator.load(locale, QStringLiteral("qtbase"), QStringLiteral("_"),
                              QLibraryInfo::path(QLibraryInfo::TranslationsPath)))
            QCoreApplication::installTranslator(&qtTranslator);
        qCInfo(lcApp).noquote() << "UI language:" << locale.uiLanguages().join(QLatin1Char(','))
                                << (appTranslator.isEmpty() ? "(English)" : "(translated)");
    };
    applyLanguage();

    QUrl source;
    if (!parser.positionalArguments().isEmpty())
        source = QUrl::fromUserInput(parser.positionalArguments().constFirst(), QDir::currentPath(),
                                     QUrl::AssumeLocalFile);
    ol::LaunchRequest launch;
    launch.file = source;
    launch.resume = parser.isSet(continueOpt);
    launch.askForFile = parser.isSet(openOpt);
    const bool stressRun = parser.value(cyclesOpt).toInt() != 0;

    // "Use a single window": when one is already open, it does what this
    // start was asked for, and this start ends here.
    if (!stressRun && !parser.isSet(afterUpdateOpt) && settings.boolValue(ol::settings::kSingleWindow)
        && ol::handToOpenWindow(ol::singleWindowName(), launch.toMap())) {
        qCInfo(lcApp) << "handed to the window already open";
        return 0;
    }

    // Composition root: the only place that knows every concrete type.
    ol::MpvBackend::Options backendOptions;
    backendOptions.hwdec = parser.isSet(hwdecOpt) ? parser.value(hwdecOpt)
                                                  : settings.stringValue(ol::settings::kHwdec);
    // OL_MPV_LOG_LEVEL=v (or debug) for diagnostics.
    backendOptions.logLevel = qEnvironmentVariable("OL_MPV_LOG_LEVEL", QStringLiteral("warn")).toUtf8();
    auto backend = ol::MpvBackend::create(backendOptions);
    if (!backend) {
        qCCritical(lcApp).noquote() << "cannot start the playback engine:" << backend.error().message;
        return 1;
    }
    ol::IPlayerBackend *engineBackend = backend->get();

    ol::PlayerPreferences preferences(&settings, engineBackend);
    // Progress bar previews, from a decoder of their own.
    auto thumbnailer = ol::MpvThumbnailer::create();
    if (!thumbnailer)
        qCWarning(lcApp).noquote() << "no progress bar previews:" << thumbnailer.error().message;
    ol::ThumbnailService thumbnails(thumbnailer ? thumbnailer->get() : nullptr, engineBackend->state(), &settings);
    ol::ActionRegistry actions;
    ol::Osd osd;
    ol::MediaIdentifier identifier;
    ol::HistoryStore history(dataDir + QStringLiteral("/history.sqlite"));
    ol::ResumeService resume(engineBackend, &history, &identifier, &settings, &osd);
    ol::PlaybackActions playbackActions(engineBackend, &osd);
    ol::PictureControls pictureControls(engineBackend, &osd);
    // The engine writes the frame to the temporary folder (private in a
    // Flatpak), then it is copied to the chosen file.
    ol::FrameCapture frameCapture(engineBackend, &osd, QDir::tempPath());
    ol::ShellVm shell;
    ol::FolderPlaylist playlist(engineBackend, &actions);
    // No sleep and no screen blanking while something plays.
    const auto powerInhibitor = ol::createPowerInhibitor(QStringLiteral("Playing a video"));
    ol::SleepGuard sleepGuard(engineBackend->state(), powerInhibitor.get());
    // Says when a newer version is out; Windows copies and the Flatpak can
    // also update themselves, the rest download it from its page.
    // The system's dialogs (Flatpak asks before the first update) go over
    // the main window, created further down.
    QPointer<QWindow> mainWindow;
    const auto parentWindow = [&mainWindow]() -> QString {
        if (!mainWindow || QGuiApplication::platformName() != QLatin1String("xcb"))
            return {};
        return QStringLiteral("x11:%1").arg(mainWindow->winId(), 0, 16);
    };
    const auto releaseFeed = ol::createReleaseFeed();
    const auto updateInstaller = ol::createUpdateInstaller(parentWindow);
    // OL_PRETEND_VERSION=0.1.0-beta.1 makes it look older, to try updating.
    const QString pretendVersion = qEnvironmentVariable("OL_PRETEND_VERSION");
    ol::UpdateChecker updates(releaseFeed.get(), &settings, &osd, engineBackend->state(),
                             pretendVersion.isEmpty() ? QCoreApplication::applicationVersion() : pretendVersion,
                             updateInstaller.get());
    QObject::connect(&updates, &ol::UpdateChecker::quitRequested, app.get(), &QCoreApplication::quit,
                     Qt::QueuedConnection);
    QObject::connect(&updates, &ol::UpdateChecker::openPageRequested, app.get(),
                     [](const QString &url) { QDesktopServices::openUrl(QUrl(url)); });
    // "Open recent" and the taskbar's list.
    const auto taskbarRecent = ol::createTaskbarRecent();
    ol::RecentFiles recentFiles(&history, taskbarRecent.get());
    auto engineCommand = ol::findSubtitleEngine();
    // The engine's logs and caches live with ours (and stay writable in a
    // sandbox), apart from a standalone SubHunter's ~/.subhunter.
    if (engineCommand)
        engineCommand->environment << QStringLiteral("SUBHUNTER_DATA_DIR=") + dataDir + QStringLiteral("/subhunter");
    qCInfo(lcApp).noquote() << "subtitle engine:" << (engineCommand ? engineCommand->program : QStringLiteral("none"));
    ol::EngineClient subtitleEngine(engineCommand);
    // Downloaded and synced subtitles; the engine only creates it to download.
    const QString subtitlesDir = dataDir + QStringLiteral("/subtitles");
    QDir().mkpath(subtitlesDir);
    ol::SubtitleService subtitleService(&subtitleEngine, engineBackend, &settings, &osd, subtitlesDir);
    for (auto r : {playbackActions.registerInto(actions), shell.registerInto(actions), playlist.registerInto(actions),
                   subtitleService.registerInto(actions), settings.registerInto(actions, &osd),
                   updates.registerInto(actions), recentFiles.registerInto(actions),
                   frameCapture.registerInto(actions), preferences.registerInto(actions, &osd),
                   pictureControls.registerInto(actions)}) {
        if (!r) {
            qCCritical(lcApp).noquote() << "action setup:" << r.error().message;
            return 1;
        }
    }
    // The chosen preset with the user's changes (Options › Keyboard and mouse).
    ol::KeymapService keymaps(&settings);
    if (auto r = keymaps.registerInto(actions); !r)
        qCCritical(lcApp).noquote() << "action setup:" << r.error().message;
    ol::InputController input(keymaps.keymap(), &actions);

    ol::PlayerVm player(engineBackend);
    ol::OsdVm osdVm(&osd);
    ol::ActionsVm actionsVm(&actions, keymaps.keymap());
    ol::KeymapVm keymapVm(&keymaps, &actions, &input);
    ol::ThumbnailsVm thumbnailsVm(&thumbnails);
    ol::PictureVm pictureVm(&pictureControls);
    ol::PlaylistVm playlistVm(&playlist);
    ol::SubtitlesVm subtitlesVm(&subtitleService);
    ol::SettingsVm settingsVm(&settings, ol::SettingsSchema::standard());
    ol::UpdatesVm updatesVm(&updates);
    ol::RecentVm recentVm(&recentFiles);

    QQmlApplicationEngine engine;
    engine.setInitialProperties({
        {QStringLiteral("player"), QVariant::fromValue(&player)},
        {QStringLiteral("shell"), QVariant::fromValue(&shell)},
        {QStringLiteral("osd"), QVariant::fromValue(&osdVm)},
        {QStringLiteral("actions"), QVariant::fromValue(&actionsVm)},
        {QStringLiteral("playlist"), QVariant::fromValue(&playlistVm)},
        {QStringLiteral("subtitles"), QVariant::fromValue(&subtitlesVm)},
        {QStringLiteral("settings"), QVariant::fromValue(&settingsVm)},
        {QStringLiteral("updates"), QVariant::fromValue(&updatesVm)},
        {QStringLiteral("recent"), QVariant::fromValue(&recentVm)},
        {QStringLiteral("keymap"), QVariant::fromValue(&keymapVm)},
        {QStringLiteral("thumbnails"), QVariant::fromValue(&thumbnailsVm)},
        {QStringLiteral("picture"), QVariant::fromValue(&pictureVm)},
        {QStringLiteral("source"), source},
        {QStringLiteral("cycles"), parser.value(cyclesOpt).toInt()},
    });
    // Language changes show at once: QML retranslates its qsTr texts, and
    // the view-models refresh what they read from C++.
    QObject::connect(&settings, &ol::SettingsStore::changed, &engine, [&](const QString &key) {
        if (key != ol::settings::kUiLanguage)
            return;
        applyLanguage();
        engine.retranslate();
        actionsVm.notifyLanguageChanged();
        settingsVm.notifyLanguageChanged();
        keymapVm.notifyLanguageChanged();
    });
    QObject::connect(&engine, &QQmlApplicationEngine::objectCreationFailed, app.get(),
                     [] { QCoreApplication::exit(1); }, Qt::QueuedConnection);
    engine.addImageProvider(QStringLiteral("thumbnails"), new ol::ThumbnailImageProvider(&thumbnailsVm));
    engine.loadFromModule("OpenLumiere.Ui", "Main");
    if (engine.rootObjects().isEmpty())
        return 1;
    // All keyboard and mouse shortcuts go through one window-level filter.
    QObject *window = engine.rootObjects().constFirst();
    window->installEventFilter(&input);
    fileOpen.setHandler([&actions](const QUrl &url) { actions.trigger(QStringLiteral("file.open"), url); });
    // "Stay on top": the window decides when (setting, playing, dialogs open),
    // the platform code how.
    mainWindow = qobject_cast<QWindow *>(window);
    if (auto *quickWindow = qobject_cast<QWindow *>(window))
        new ol::StayOnTopWatcher(quickWindow); // owned by the window
    // Not with --cycles: stress runs stay offline.
    if (parser.value(cyclesOpt).toInt() == 0)
        updates.start();
    if (parser.value(cyclesOpt).toInt() == 0)
        recentFiles.refresh();
    // No file given: bring back the last one, paused where it was left
    // (playing with --continue), or ask for one with --open.
    ol::LastSession lastSession(&history, &settings, &actions);
    if (source.isEmpty() && !stressRun) {
        if (launch.isEmpty())
            lastSession.restore();
        else
            ol::carryOut(launch, actions, lastSession);
    }
    // "Use a single window": later starts hand their request to this one.
    ol::SingleWindowServer singleWindow(ol::singleWindowName());
    const auto followSingleWindow = [&] {
        if (!stressRun && settings.boolValue(ol::settings::kSingleWindow))
            singleWindow.listen();
        else
            singleWindow.close();
    };
    followSingleWindow();
    // Right after an update the old window may still hold the name: try again
    // once it has closed.
    if (parser.isSet(afterUpdateOpt))
        QTimer::singleShot(5000, &singleWindow, followSingleWindow);
    QObject::connect(&settings, &ol::SettingsStore::changed, &singleWindow, [&](const QString &key) {
        if (key == ol::settings::kSingleWindow)
            followSingleWindow();
    });
    QObject::connect(&singleWindow, &ol::SingleWindowServer::requestReceived, &singleWindow,
                     [&, window](const QVariantMap &request) {
                         ol::carryOut(ol::LaunchRequest::fromMap(request), actions, lastSession);
                         if (auto *w = qobject_cast<QWindow *>(window)) {
                             if (w->windowStates() & Qt::WindowMinimized)
                                 w->showNormal();
                             w->raise();
                             w->requestActivate();
                         }
                     });
    // Double click pauses on the video; on the title bar it maximizes.
    if (auto *video = window->findChild<QQuickItem *>(QStringLiteral("videoArea"))) {
        auto *titleBar = window->findChild<QQuickItem *>(QStringLiteral("titleBar"));
        // What may float over the video (fullscreen, see-through panels):
        // clicks there are theirs.
        QList<QPointer<QQuickItem>> over;
        for (const char *name : {"sidePanel", "controlBar", "updatePrompt"})
            over.append(window->findChild<QQuickItem *>(QLatin1String(name)));
        auto *quickWindow = qobject_cast<QQuickWindow *>(window);
        input.setClickArea([video, titleBar, over, quickWindow](QPointF pos, QEvent::Type type) {
            // A menu or dialog is open: the click is for it (or closes it).
            if (quickWindow && ol::hasOpenPopup(quickWindow))
                return false;
            const bool onBar = titleBar && titleBar->isVisible() && titleBar->contains(titleBar->mapFromScene(pos));
            const bool onTop = std::any_of(over.begin(), over.end(), [pos](const QPointer<QQuickItem> &item) {
                return item && item->isVisible() && item->contains(item->mapFromScene(pos));
            });
            const bool onVideo = !onTop && video->contains(video->mapFromScene(pos));
            // Middle click anywhere on the picture or the bar; double click
            // on the bar is the bar's own (maximize).
            return type == QEvent::MouseButtonPress ? onVideo : (onVideo && !onBar);
        });
    }
    // Open menus and dialogs, and the side panel, scroll with the wheel;
    // elsewhere the wheel is volume.
    {
        QPointer<QQuickItem> panel = window->findChild<QQuickItem *>(QStringLiteral("sidePanel"));
        input.setWheelPassThrough([window = qobject_cast<QQuickWindow *>(window), panel](QPointF pos) {
            if (ol::hasOpenPopup(window))
                return true;
            return panel && panel->isVisible() && panel->contains(panel->mapFromScene(pos));
        });
    }

    return QCoreApplication::exec();
}
