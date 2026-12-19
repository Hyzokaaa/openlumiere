// SPDX-FileCopyrightText: 2026 The OpenLumiere Authors
// SPDX-License-Identifier: GPL-3.0-or-later

// QML component tests: the real view-models over FakePlayerBackend.

#include "action_registry.h"
#include "actions_vm.h"
#include "fake_player_backend.h"
#include "fake_release_feed.h"
#include "fake_update_installer.h"
#include "history_store.h"
#include "recent_files.h"
#include "recent_vm.h"
#include "fake_subtitle_engine.h"
#include "open_popups.h"
#include "folder_playlist.h"
#include "input_controller.h"
#include "keymap_service.h"
#include "keymap_vm.h"
#include "fake_thumbnailer.h"
#include "thumbnail_image_provider.h"
#include "thumbnail_service.h"
#include "thumbnails_vm.h"
#include "picture_controls.h"
#include "picture_vm.h"
#include "osd.h"
#include "playback_actions.h"
#include "player_state.h"
#include "player_vm.h"
#include "playlist_vm.h"
#include "settings_schema.h"
#include "settings_store.h"
#include "settings_vm.h"
#include "subtitle_service.h"
#include "subtitles_vm.h"
#include "shell_vm.h"
#include "update_checker.h"
#include "updates_vm.h"

#include <QDir>
#include <QFile>
#include <QKeyEvent>
#include <QQmlContext>
#include <QQuickItem>
#include <QTemporaryDir>
#include <QTranslator>
#include <QQmlEngine>
#include <QtQml/qqmlextensionplugin.h>
#include <QtQuickTest/quicktest.h>

Q_IMPORT_QML_PLUGIN(OpenLumiere_VideoPlugin)
Q_IMPORT_QML_PLUGIN(OpenLumiere_VmPlugin)
Q_IMPORT_QML_PLUGIN(OpenLumiere_UiPlugin)

namespace ol {

// Compiled translations; OL_QM_DIR overrides the build-time path when the
// tests run from another place than the build sandbox.
QString qmDir()
{
    return qEnvironmentVariable("OL_QM_DIR", QStringLiteral(QM_DIR));
}

// Exposed to QML as `fixture`.
class Fixture : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString shotsDir READ shotsDir CONSTANT)
    Q_PROPERTY(QString landingFrame READ landingFrame CONSTANT)

public:
    Fixture()
        : m_playback(&m_backend, &m_osd)
        , m_keymaps(&m_settings)
        , m_input(m_keymaps.keymap(), &m_registry)
        , m_player(&m_backend)
        , m_actionsVm(&m_registry, m_keymaps.keymap())
        , m_playlist(&m_backend, &m_registry)
        , m_playlistVm(&m_playlist)
        , m_subtitleService(&m_engine, &m_backend, &m_settings, &m_osd, QStringLiteral("/tmp/subs"))
        , m_subtitlesVm(&m_subtitleService)
        , m_settingsVm(&m_settings, SettingsSchema::standard(), qmDir())
        , m_updates(&m_releases, &m_settings, &m_osd, m_backend.state(), QStringLiteral("0.1.0-beta.2"), &m_installer)
        , m_updatesVm(&m_updates)
        , m_history(QStringLiteral(":memory:"))
        , m_recent(&m_history, nullptr)
        , m_recentVm(&m_recent)
        , m_keymapVm(&m_keymaps, &m_registry, &m_input)
        , m_thumbnails(&m_thumbnailer, m_backend.state(), &m_settings)
        , m_thumbnailsVm(&m_thumbnails)
        , m_picture(&m_backend, &m_osd)
        , m_pictureVm(&m_picture)
    {
        m_picture.registerInto(m_registry);
        m_keymaps.registerInto(m_registry);
        m_recent.registerInto(m_registry);
        m_updates.registerInto(m_registry);
        m_settings.registerInto(m_registry, &m_osd);
        m_subtitleService.registerInto(m_registry);
        m_playback.registerInto(m_registry);
        m_shell.registerInto(m_registry);
        m_playlist.registerInto(m_registry);
        for (const char *name : {"Amber Tide.mkv", "Northern Line.mkv", "Salt and Ember.mkv"}) {
            QFile f(QDir(m_folder.path()).absoluteFilePath(QString::fromLatin1(name)));
            f.open(QIODevice::WriteOnly);
        }
    }

    // The picture asked last arrives: a teal one, as the decoder would send it.
    Q_INVOKABLE double deliverThumbnail()
    {
        if (m_thumbnailer.requests.isEmpty())
            return -1;
        const double at = m_thumbnailer.requests.last();
        const int w = 240, h = 135;
        QByteArray pixels(w * h * 4, '\0');
        for (int i = 0; i < w * h; ++i) {
            const int x = i % w;
            pixels[i * 4] = char(191 - x / 4);  // blue
            pixels[i * 4 + 1] = char(212);       // green
            pixels[i * 4 + 2] = char(45 + x / 3); // red
        }
        Q_EMIT m_thumbnailer.ready(Thumbnail{at, w, h, w * 4, pixels});
        return at;
    }

    // A key pressed on the window, as the app's input filter sees it.
    Q_INVOKABLE void pressKey(int key, int modifiers = 0)
    {
        QObject window;
        QKeyEvent press(QEvent::KeyPress, key, Qt::KeyboardModifiers(modifiers));
        m_input.eventFilter(&window, &press);
    }
    // Shortcuts as they come, settings as they come.
    Q_INVOKABLE void resetKeymap() { m_settings.set(settings::kKeyboardBindings, QString()); }

    // A loaded file with two audio and two subtitle tracks, panel closed.
    Q_INVOKABLE void reset()
    {
        m_backend.stop();
        m_backend.setSpeed(1.0);
        m_backend.setVolume(100.0);
        m_backend.setMuted(false);
        if (m_shell.panel() != ShellVm::Panel::None)
            m_registry.trigger(QStringLiteral("view.closePanel"));
        m_backend.load(MediaSource{QDir(m_folder.path()).absoluteFilePath(QStringLiteral("Amber Tide.mkv"))});
        m_backend.state()->setVideoWidth(1920);
        m_backend.state()->setTracks({
            Track{TrackType::Video, 1, {}, {}, QStringLiteral("hevc"), true, false},
            Track{TrackType::Audio, 1, {}, QStringLiteral("jpn"), QStringLiteral("aac"), true, false},
            Track{TrackType::Audio, 2, {}, QStringLiteral("spa"), QStringLiteral("aac"), false, false},
            Track{TrackType::Subtitle, 1, {}, QStringLiteral("spa"), QStringLiteral("ass"), true, false},
            Track{TrackType::Subtitle, 2, {}, QStringLiteral("eng"), QStringLiteral("ass"), false, false},
        });
        m_backend.seek(61.0, SeekMode::Absolute);
    }

    Q_INVOKABLE void unload() { m_backend.stop(); }
    // What the app checks before turning the wheel into volume.
    Q_INVOKABLE bool popupOpen(QQuickItem *item) const { return item && hasOpenPopup(item->window()); }
    // A newer version is published and found; `installable`: this copy came
    // from the Windows setup, so it can update itself.
    Q_INVOKABLE void announceUpdate(bool installable = false)
    {
        m_installer.suffix = installable ? QStringLiteral("-windows-x64-setup.exe") : QString();
        m_releases.answer = QList<ReleaseInfo>{FakeReleaseFeed::withFiles(QStringLiteral("v0.1.0-beta.3"), true)};
        m_registry.trigger(QStringLiteral("updates.check"));
    }
    // Two films were watched, Northern Line last and left at 13:14.
    Q_INVOKABLE void watchedTwoFilms()
    {
        const QDir folder(m_folder.path());
        const MediaKey one{QStringLiteral("0000000000000001"), 1};
        const MediaKey two{QStringLiteral("0000000000000002"), 2};
        m_history.recordOpened(one, folder.absoluteFilePath(QStringLiteral("Amber Tide.mkv")), {});
        PlaybackMemory left;
        left.position = 794.0;
        left.duration = 1432.0;
        m_history.saveMemory(two, left);
        m_history.recordOpened(two, folder.absoluteFilePath(QStringLiteral("Northern Line.mkv")),
                               QStringLiteral("Northern Line (2024)"));
    }
    Q_INVOKABLE void forgetRecent() { m_history.clearHistory(); }
    Q_INVOKABLE void advance(double seconds) { m_backend.advance(seconds); }
    // The download of the new version gets to `part` (0..1).
    Q_INVOKABLE void updateDownload(double part) { m_installer.report(part); }
    // Ends a pending update and forgets the announced version.
    Q_INVOKABLE void forgetUpdate()
    {
        if (m_installer.promise && !m_installer.promise->future().isFinished())
            m_installer.finish(fail(Error::Code::Unknown, QStringLiteral("test ended")));
        QCoreApplication::processEvents();
        (void)m_settings.set(settings::kCheckUpdates, false);
        (void)m_settings.set(settings::kCheckUpdates, true);
    }
    // A film of real length, part watched (website screenshots).
    Q_INVOKABLE void showFilmTime(double position, double duration)
    {
        m_backend.state()->setDuration(duration);
        m_backend.state()->setPosition(position);
    }
    // Fake online search: two providers, one slow, results as in a real search.
    Q_INVOKABLE void reportSearch()
    {
        m_engine.emitStatus(QStringLiteral("opensubtitlescom"), ProviderState::Searching);
        m_engine.emitStatus(QStringLiteral("animetosho_net"), ProviderState::Searching);
        m_engine.emitStatus(QStringLiteral("subdl"), ProviderState::Searching);
        SubtitleResult a = fakeResult(QStringLiteral("s1:1"), QStringLiteral("opensubtitlescom"), 100);
        a.name = QStringLiteral("Salt.and.Ember.2025.1080p.WEB");
        SubtitleResult b = fakeResult(QStringLiteral("s1:2"), QStringLiteral("animetosho_net"), 87);
        b.name = QStringLiteral("Salt and Ember (2025) [720p]");
        b.matchedBy = QStringLiteral("title");
        b.language = QStringLiteral("spa-MX");
        m_engine.emitResults({a, b});
        m_engine.emitStatus(QStringLiteral("opensubtitlescom"), ProviderState::Done, 1);
        m_engine.emitStatus(QStringLiteral("animetosho_net"), ProviderState::Done, 1);
        m_engine.emitStatus(QStringLiteral("subdl"), ProviderState::Failed, 0, QStringLiteral("ConnectionError"));
    }
    Q_INVOKABLE void endSearch() { m_engine.emitDone(); }
    // Every site of a real search silent until the end.
    Q_INVOKABLE void reportNoAnswer()
    {
        const QStringList sites{QStringLiteral("animetosho_net"), QStringLiteral("gestdown"), QStringLiteral("opensubtitles"),
                                QStringLiteral("opensubtitlescom"), QStringLiteral("subtis"), QStringLiteral("subtitulamostv"),
                                QStringLiteral("yifysubtitles")};
        for (const QString &s : sites)
            m_engine.emitStatus(s, ProviderState::Searching);
        for (const QString &s : sites)
            m_engine.emitStatus(s, ProviderState::Timeout);
        m_engine.emitDone();
    }
    // A subtitle file added to what plays, as downloads and syncs are.
    Q_INVOKABLE void addSubtitleFile(const QString &path) { m_backend.addSubtitle(MediaSource{path}); }
    Q_INVOKABLE QString pendingDownload() const { return m_engine.pendingDownload(); }
    Q_INVOKABLE void finishDownload()
    {
        m_engine.finishDownload(DownloadedSubtitle{QStringLiteral("/tmp/subs/ep01.spa.srt"), QStringLiteral("srt"),
                                                   QStringLiteral("spa")});
    }

    // Set OL_QML_SHOTS=<dir> to save component screenshots there.
    QString shotsDir() const { return qEnvironmentVariable("OL_QML_SHOTS"); }
    // OL_LANDING_FRAME=<image>: a still of a free film for the website's
    // screenshots (tst_landing.qml).
    QString landingFrame() const
    {
        const QString path = qEnvironmentVariable("OL_LANDING_FRAME");
        return path.isEmpty() ? QString() : QUrl::fromLocalFile(path).toString();
    }

    void expose(QQmlContext *context)
    {
        context->setContextProperty(QStringLiteral("fixture"), this);
        context->setContextProperty(QStringLiteral("testPlayer"), &m_player);
        context->setContextProperty(QStringLiteral("testShell"), &m_shell);
        context->setContextProperty(QStringLiteral("testActions"), &m_actionsVm);
        context->setContextProperty(QStringLiteral("testPlaylist"), &m_playlistVm);
        context->setContextProperty(QStringLiteral("testSubtitles"), &m_subtitlesVm);
        context->setContextProperty(QStringLiteral("testSettings"), &m_settingsVm);
        context->setContextProperty(QStringLiteral("testUpdates"), &m_updatesVm);
        context->setContextProperty(QStringLiteral("testRecent"), &m_recentVm);
        context->setContextProperty(QStringLiteral("testKeymap"), &m_keymapVm);
        context->setContextProperty(QStringLiteral("testThumbnails"), &m_thumbnailsVm);
        context->setContextProperty(QStringLiteral("testPicture"), &m_pictureVm);
    }

private:
    QTemporaryDir m_folder;
    FakePlayerBackend m_backend;
    Osd m_osd;
    ActionRegistry m_registry;
    SettingsStore m_settings;
    PlaybackActions m_playback;
    ShellVm m_shell;
    KeymapService m_keymaps;
    InputController m_input;
    PlayerVm m_player;
    ActionsVm m_actionsVm;
    FolderPlaylist m_playlist;
    PlaylistVm m_playlistVm;
    FakeSubtitleEngine m_engine;
    SubtitleService m_subtitleService;
    SubtitlesVm m_subtitlesVm;
    SettingsVm m_settingsVm;
    FakeReleaseFeed m_releases;
    FakeUpdateInstaller m_installer;
    UpdateChecker m_updates;
    UpdatesVm m_updatesVm;
    HistoryStore m_history;
    RecentFiles m_recent;
    RecentVm m_recentVm;
    KeymapVm m_keymapVm;
    FakeThumbnailer m_thumbnailer;
    ThumbnailService m_thumbnails;
    ThumbnailsVm m_thumbnailsVm;
    PictureControls m_picture;
    PictureVm m_pictureVm;

public:
    ThumbnailsVm *thumbnails() { return &m_thumbnailsVm; }
};

class Setup : public QObject
{
    Q_OBJECT

public Q_SLOTS:
    void qmlEngineAvailable(QQmlEngine *engine)
    {
        // OL_QML_LANG=es: screenshots in that language.
        if (const QString lang = qEnvironmentVariable("OL_QML_LANG"); !lang.isEmpty()
            && m_translator.load(QStringLiteral("openlumiere_") + lang, qmDir()))
            QCoreApplication::installTranslator(&m_translator);
        m_fixture = std::make_unique<Fixture>();
        m_fixture->expose(engine->rootContext());
        engine->addImageProvider(QStringLiteral("thumbnails"), new ThumbnailImageProvider(m_fixture->thumbnails()));
    }

private:
    QTranslator m_translator;
    std::unique_ptr<Fixture> m_fixture;
};

} // namespace ol

QUICK_TEST_MAIN_WITH_SETUP(tst_qml, ol::Setup)

#include "tst_qml.moc"
