#include <functional>

#include <QApplication>
#include <QDir>
#include <QLockFile>
#include <QStandardPaths>
#include <QIcon>
#include <QMessageBox>
#include <QPalette>
#include <QPointer>
#include <QStyleFactory>
#include <QTimer>

#include "Theme.h"
#include "data/DataStore.h"
#include "data/DemoData.h"
#include "models/DiscordPresence.h"
#include "net/SupabaseClient.h"
#include "net/SyncService.h"
#include "models/PomodoroTimer.h"
#include "ui/Dialogs.h"
#include "ui/MainWindow.h"
#include "ui/UiHelpers.h"

// Applies the palette chosen in the Rewards shop to the whole application:
// Fusion style + a themed QPalette + the generated style sheet.
static void applyTheme(QApplication& app, const DataStore& store)
{
    Theme::applyMode(store.settings.groovy(), store.rewards.palette);
    QApplication::setStyle(QStyleFactory::create("Fusion"));
    QPalette pal;
    pal.setColor(QPalette::Window, Theme::Background);
    pal.setColor(QPalette::WindowText, Theme::Text);
    pal.setColor(QPalette::Base, Theme::Input);
    pal.setColor(QPalette::AlternateBase, Theme::Surface);
    pal.setColor(QPalette::Text, Theme::Text);
    pal.setColor(QPalette::Button, Theme::SurfaceAlt);
    pal.setColor(QPalette::ButtonText, Theme::Text);
    pal.setColor(QPalette::Highlight, Theme::Primary);
    pal.setColor(QPalette::HighlightedText, Theme::TextOnDark);
    pal.setColor(QPalette::ToolTipBase, Theme::Text);
    pal.setColor(QPalette::ToolTipText, Theme::Surface);
    pal.setColor(QPalette::PlaceholderText, Theme::TextMuted);
    app.setPalette(pal);
    app.setFont(QFont(Theme::FontFamily, Theme::FontSize));
    app.setStyleSheet(Theme::styleSheet());
    QApplication::setWindowIcon(QIcon(Ui::appIcon(store.rewards.icon, 256)));
}

int main(int argc, char* argv[])
{
    QApplication::setApplicationName("Focal");   // data goes to %APPDATA%\Focal
    QApplication::setApplicationVersion(FOCAL_VERSION);   // from CMake's project(VERSION)

    // "Interface size" (Settings) must be applied before QApplication exists:
    // Qt then lays out and draws everything at that scale, so nothing blurs.
    // Always set it (also 1.0), so a restart from 150% back to 100% isn't
    // left with the factor inherited from the previous instance.
    qputenv("QT_SCALE_FACTOR", QByteArray::number(DataStore::savedInterfaceScale() / 100.0));

    // Play sounds with Windows' own media engine (Media Foundation). Qt's
    // FFmpeg engine can fail to convert audio for some output devices (e.g.
    // USB microphones with a headphone jack) and then plays silence.
    if (!qEnvironmentVariableIsSet("QT_MEDIA_BACKEND"))
        qputenv("QT_MEDIA_BACKEND", "windows");

    QApplication app(argc, argv);

    // Only one Focal at a time: two copies would overwrite each other's data.
    // After an "interface size" restart, wait for the old copy to close.
    const QString dataDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(dataDir);
    // A guest session ("--guest", or chosen on the welcome screen) is a one-time
    // try-out on example data: it never reads or writes the user's files, so it
    // may also run next to a normal Focal.
    bool guest = app.arguments().contains("--guest");
    QLockFile instanceLock(dataDir + "/focal.lock");
    const bool restarted = app.arguments().contains("--restarted");
    if (!guest && !instanceLock.tryLock(restarted ? 10000 : 300)) {
        QMessageBox::information(nullptr, "Focal", QObject::tr("Focal is already open."));
        return 0;
    }

    DataStore store;
    auto startGuest = [&store] {
        store.setEphemeral(true);   // from here on nothing is written
        DemoData::fill(store);      // something to look at, in memory only
        store.settings.userName = QObject::tr("Guest");
        store.settings.onboarded = true;
        store.rewards.stars = 3000;
        store.rewards.unlockAll();  // every shop item can be tried
    };

    // Load saved data. Demo data is only written for a brand-new user; an
    // existing file that can't be read is never overwritten.
    DataStore::LoadResult loaded = guest ? DataStore::LoadResult::Loaded : store.load();
    if (guest)
        startGuest();
    // The user's file exists but can't be read right now (another program has
    // it open): never start on sample data in its place; let the user retry.
    while (loaded == DataStore::LoadResult::Unreadable) {
        const auto answer = QMessageBox::warning(
            nullptr, "Focal",
            QObject::tr("Focal can't open your data file right now:\n%1\n\n"
                        "Another program may be using it (for example another copy of Focal, "
                        "antivirus or OneDrive). Your data is safe and untouched.\n\n"
                        "Close the other program and choose Retry.").arg(store.filePath()),
            QMessageBox::Retry | QMessageBox::Close, QMessageBox::Retry);
        if (answer != QMessageBox::Retry)
            return 0;
        loaded = store.load();
    }
    switch (loaded) {
    case DataStore::LoadResult::Loaded:
    case DataStore::LoadResult::Unreadable:   // handled by the loop above
        break;
    case DataStore::LoadResult::Missing:     // first launch: a clean start, zero progress
        store.clearAll();                    // (example data: Settings > Reset to demo data)
        store.save();
        break;
    case DataStore::LoadResult::Corrupt:     // backed up first, safe to replace
        store.clearAll();
        store.save();
        QMessageBox::information(nullptr, "Focal",
            QObject::tr("Your data file was damaged, so Focal started fresh.\n"
                        "A copy of the old file was kept at:\n%1").arg(store.backupPath()));
        break;
    }
    // Focal was closed unexpectedly during a focus block last time: keep the
    // time up to the last checkpoint (recorded once, by the block's id).
    if (store.recordActiveFocus(false))
        store.save();
    applyTheme(app, store);

    if (!store.settings.onboarded) {
        OnboardingDialog onboarding(&store);
        onboarding.exec();
        if (onboarding.guestRequested()) {   // "Try as a guest": nothing will be saved
            guest = true;
            startGuest();
            applyTheme(app, store);
        } else {
            store.settings.onboarded = true;   // don't ask again even if closed
            store.commit();
        }
    }

    // The timer lives outside the window so a running Pomodoro survives
    // the window being rebuilt after a palette/icon/pet change.
    PomodoroTimer timer(&store);
    // Optional Discord status; idle unless enabled in Settings and Discord is running.
    DiscordPresence discord(&store, &timer);
    // Optional account (groups, leaderboard, referrals); Focal works fully without it.
    SupabaseClient account(guest);
    SyncService sync(&store, &timer, &account);

    QPointer<MainWindow> window;
    std::function<void(bool)> buildWindow = [&](bool fromRewards) {
        QRect geometry;
        bool maximized = false, fullScreen = false, maximizedBeforeFullScreen = false;
        if (window) {
            geometry = window->normalGeometry();   // the size to return to, not the full-screen size
            maximized = window->isMaximized();
            fullScreen = window->isFullScreen();
            maximizedBeforeFullScreen = window->wasMaximizedBeforeFullScreen();
            window->hide();
            window->deleteLater();
        }
        applyTheme(app, store);
        window = new MainWindow(&store, &timer, &account, &sync);
        window->setMaximizedBeforeFullScreen(maximizedBeforeFullScreen);
        if (guest)
            window->setWindowTitle(QObject::tr("Focal — Guest session (nothing is saved)"));
        window->setAttribute(Qt::WA_DeleteOnClose);
        // Rebuild outside the click handler, once, and only for the window that asked.
        MainWindow* requester = window;
        QObject::connect(window, &MainWindow::appearanceChanged, window, [&, requester] {
            QTimer::singleShot(0, requester, [&, requester] {
                if (window == requester)
                    buildWindow(true);
            });
        });
        if (geometry.isValid())
            window->setGeometry(geometry);
        if (fromRewards)
            window->showRewards();
        if (fullScreen)
            window->showFullScreen();
        else if (maximized)
            window->showMaximized();
        else
            window->show();
    };
    buildWindow(false);
    QTimer::singleShot(450, window, &MainWindow::showTodayReminder);
    const int code = app.exec();
    timer.recordProgressOnQuit();   // closing Focal ends the focus block; its time counts
    sync.goOffline();
    return code;
}
