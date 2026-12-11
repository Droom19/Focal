#include "MainWindow.h"

#include <QButtonGroup>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QStackedWidget>
#include <QVBoxLayout>

#include <QCloseEvent>
#include <QFileDialog>
#include <QCoreApplication>
#include <QProcess>
#include <QScreen>
#include <QScrollArea>
#include <QShortcut>
#include <QTimer>

#include "AvatarWidget.h"
#include "BannerWidget.h"
#include "Dialogs.h"
#include "HabitsPage.h"
#include "RoamingPet.h"
#include "PlannerPage.h"
#include "ProfileCard.h"
#include "ProfileDialog.h"
#include "RewardsPage.h"
#include "StudyPage.h"
#include "Theme.h"
#include "CalculatorPage.h"
#include "SocialPage.h"
#include "CompanionStage.h"
#include "models/CompanionPack.h"
#include "TodayPage.h"
#include "UiHelpers.h"
#include "data/DataStore.h"
#include "models/PomodoroTimer.h"

namespace {
enum Page { TodayIndex, StudyIndex, HabitsIndex, PlannerIndex, CalculatorIndex, GroupsIndex, RewardsIndex };

QPushButton* navButton(const QString& text, ushort glyph)
{
    auto* b = new QPushButton(text);
    b->setProperty("nav", true);
    b->setIcon(Ui::glyphIcon(glyph, Theme::PrimaryDark, 18));
    b->setIconSize(QSize(18 + Ui::IconGap, 18));
    b->setCursor(Qt::PointingHandCursor);
    return b;
}
} // namespace

MainWindow::MainWindow(DataStore* store, PomodoroTimer* timer, SupabaseClient* account, SyncService* sync,
                       QWidget* parent)
    : QMainWindow(parent), m_store(store), m_timer(timer)
{
    setWindowTitle("Focal");
    // Resizable from small laptops up to 4K; opens at a size that fits the screen.
    // The minimum never exceeds the screen (e.g. a big interface size on a laptop):
    // pages scroll instead.
    const QRect available = screen() ? screen()->availableGeometry() : QRect(0, 0, 1366, 728);
    setMinimumSize(qMin(Theme::MinWindowWidth, available.width()),
                   qMin(Theme::MinWindowHeight, available.height() - 40));
    resize(qMin(1320, int(available.width() * 0.92)), qMin(860, int(available.height() * 0.92)));

    // F11 toggles full screen; Esc leaves it. Leaving restores maximized/normal.
    auto* fullScreen = new QShortcut(QKeySequence(Qt::Key_F11), this);
    connect(fullScreen, &QShortcut::activated, this, [this] {
        if (isFullScreen()) {
            leaveFullScreen();
        } else {
            m_wasMaximized = isMaximized();
            showFullScreen();
        }
    });
    // Left open past midnight: refresh every date-based view ("Today", due
    // cards, streak...) once the date changes.
    auto* dayWatch = new QTimer(this);
    dayWatch->setInterval(30 * 1000);
    connect(dayWatch, &QTimer::timeout, this, [this] {
        if (QDate::currentDate() != m_shownDate) {
            m_shownDate = QDate::currentDate();
            emit m_store->changed();
        }
    });
    dayWatch->start();

    auto* escape = new QShortcut(QKeySequence(Qt::Key_Escape), this);
    connect(escape, &QShortcut::activated, this, [this] {
        if (isFullScreen())
            leaveFullScreen();
    });

    // Ctrl+Shift+C opens the calculator from anywhere in Focal.
    auto* calculator = new QShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_C), this);
    connect(calculator, &QShortcut::activated, this, [this] { navigate(CalculatorIndex); });

    auto* central = new QWidget;
    central->setObjectName("Content");
    auto* root = new QHBoxLayout(central);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    // ---- Sidebar ------------------------------------------------------------------
    auto* sidebar = new QFrame;
    sidebar->setObjectName("Sidebar");
    sidebar->setFixedWidth(Theme::SidebarWidth);
    // The sidebar scrolls when the window is too short for it (e.g. a big
    // interface size on a laptop), so Settings always stays reachable.
    auto* sideScroll = new QScrollArea;
    sideScroll->setWidgetResizable(true);
    sideScroll->setFrameShape(QFrame::NoFrame);
    sideScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto* sideContent = new QWidget;
    sideScroll->setWidget(sideContent);
    auto* sideFrame = new QVBoxLayout(sidebar);
    sideFrame->setContentsMargins(0, 0, 0, 0);
    sideFrame->addWidget(sideScroll);
    auto* side = new QVBoxLayout(sideContent);
    side->setContentsMargins(16, 28, 16, 20);
    side->setSpacing(6);

    auto* brand = new QHBoxLayout;
    brand->setContentsMargins(8, 0, 0, 0);
    auto* logo = new QLabel;
    logo->setPixmap(Ui::appIcon(store->rewards.icon, 34));
    brand->addWidget(logo);
    brand->addSpacing(6);
    brand->addWidget(Ui::label("Focal", "brand"));
    brand->addStretch();
    side->addLayout(brand);
    side->addSpacing(10);

    // Groovy mode: a "profile hero" (banner + avatar + name) tops the sidebar.
    if (Theme::Groovy) {
        auto* hero = new QPushButton;
        hero->setObjectName("Hero");
        hero->setFixedSize(Theme::SidebarWidth - 32, 132);
        hero->setCursor(Qt::PointingHandCursor);
        hero->setStyleSheet(QString("#Hero{background:%1;border:1px solid %2;border-radius:14px;padding:0;}"
                                    "#Hero:hover{border:1px solid %3;}")
                                .arg(Theme::Input.name(), Theme::Divider.name(), Theme::Accent.name()));
        auto* heroBanner = new BannerWidget(hero);
        heroBanner->setRoundedBottom(false);
        heroBanner->setGeometry(0, 0, hero->width(), 70);
        auto* heroAvatar = new AvatarWidget(54, hero);
        heroAvatar->setRingColor(Theme::Input);
        heroAvatar->move(10, 42);
        auto* heroName = new QLabel(hero);
        heroName->setGeometry(70, 76, hero->width() - 76, 24);
        auto* heroNote = Ui::label(QString(), "caption");
        heroNote->setParent(hero);
        heroNote->setGeometry(70, 100, hero->width() - 76, 20);
        for (QWidget* w : {static_cast<QWidget*>(heroBanner), static_cast<QWidget*>(heroAvatar),
                           static_cast<QWidget*>(heroName), static_cast<QWidget*>(heroNote)})
            w->setAttribute(Qt::WA_TransparentForMouseEvents);
        auto updateHero = [=] {
            const Profile& p = m_store->profile;
            const QString name = m_store->settings.userName.isEmpty() ? tr("You") : m_store->settings.userName;
            heroBanner->setImagePath(m_store->mediaPath(p.bannerFile));
            heroAvatar->setImagePath(m_store->mediaPath(p.avatarFile));
            heroAvatar->setName(name, p.nameColor);
            heroAvatar->setPresence(p.presence);
            // Style first, so the eliding below measures the bold font.
            heroName->setStyleSheet(QString("font-weight:700; font-size:11pt; color:%1;").arg(p.nameColor.name()));
            heroName->ensurePolished();
            heroName->setText(heroName->fontMetrics().elidedText(name, Qt::ElideRight, heroName->width()));
            heroNote->setText(heroNote->fontMetrics().elidedText(p.note.isEmpty() ? presenceName(p.presence) : p.note,
                                                                Qt::ElideRight, heroNote->width()));
        };
        connect(m_store, &DataStore::changed, hero, updateHero);
        updateHero();
        connect(hero, &QPushButton::clicked, this, &MainWindow::showProfilePopup);
        side->addWidget(hero, 0, Qt::AlignHCenter);
        side->addSpacing(10);
    }

    // Star balance; opens the Rewards page.
    m_stars = Ui::button(QString(), "stars");
    m_stars->setToolTip(tr("Your stars. Spend them in Rewards."));
    side->addWidget(m_stars, 0, Qt::AlignLeft);
    if (store->ephemeral()) {   // make it obvious that this try-out won't be kept
        QLabel* guestBadge = Ui::pill(tr("Guest session · nothing is saved"), Theme::Accent);
        guestBadge->setToolTip(tr("Example data. Close Focal and everything here is gone."));
        side->addSpacing(6);
        side->addWidget(guestBadge, 0, Qt::AlignLeft);
    }
    side->addSpacing(18);

    m_nav = new QButtonGroup(this);
    const QList<QPair<QString, ushort>> items = {
        {tr("Today"), Ui::Glyph::Home},
        {tr("Study"), Ui::Glyph::Study},
        {tr("Habits && Deep Work"), Ui::Glyph::Habits},   // "&&" shows a literal "&"
        {tr("Planner"), Ui::Glyph::Calendar},
        {tr("Calculator"), Ui::Glyph::Calculator},
        {tr("Groups"), Ui::Glyph::People},
        {tr("Rewards"), Ui::Glyph::Star},
    };
    for (int i = 0; i < items.size(); ++i) {
        QPushButton* b = navButton(items[i].first, items[i].second);
        b->setCheckable(true);
        m_nav->addButton(b, i);
        side->addWidget(b);
    }
    // An animated companion (Rewards > Special companions) lives in the free
    // sidebar space between the menu and the profile bar; otherwise it stays empty.
    const QString equipped = store->rewards.pets.value(0);
    if (const CompanionPack* pack = CompanionPack::find(equipped); pack && equipped.startsWith("companion.")) {
        m_companion = new CompanionStage(store, m_timer, *pack);
        side->addWidget(m_companion, 1);
    } else {
        side->addStretch();
    }

    // User bar: avatar, name, username/status; opens the profile card.
    // It's a button so the whole bar is clickable; its children ignore the mouse.
    m_userBar = new QPushButton;
    m_userBar->setObjectName("UserBar");
    m_userBar->setFixedHeight(58);
    m_userBar->setCursor(Qt::PointingHandCursor);
    m_userBar->setToolTip(tr("Your profile"));
    auto* bar = new QHBoxLayout(m_userBar);
    bar->setContentsMargins(8, 6, 4, 6);
    bar->setSpacing(8);
    m_userAvatar = new AvatarWidget(40);
    m_userAvatar->setRingColor(Theme::Input);
    auto* names = new QVBoxLayout;
    names->setSpacing(0);
    m_userName = Ui::label(QString());
    m_userName->setStyleSheet("font-weight:600;");
    m_userHandle = Ui::label(QString(), "caption");
    // Long names never widen the bar (and push the Settings gear out of view).
    for (QLabel* l : {m_userName, m_userHandle}) {
        l->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        l->setMinimumWidth(0);
    }
    names->addWidget(m_userName);
    names->addWidget(m_userHandle);
    for (QWidget* w : {static_cast<QWidget*>(m_userAvatar), static_cast<QWidget*>(m_userName),
                       static_cast<QWidget*>(m_userHandle)})
        w->setAttribute(Qt::WA_TransparentForMouseEvents);
    QPushButton* settings = Ui::iconButton(Ui::Glyph::Settings, tr("Settings"));
    bar->addWidget(m_userAvatar);
    bar->addLayout(names, 1);
    bar->addWidget(settings);
    side->addWidget(m_userBar);
    root->addWidget(sidebar);

    // ---- Pages ------------------------------------------------------------------------
    m_pages = new QStackedWidget;
    auto* today = new TodayPage(store, m_timer);
    m_study = new StudyPage(store, m_timer);
    m_planner = new PlannerPage(store);
    m_calculator = new CalculatorPage;
    auto* rewards = new RewardsPage(store);
    // Each page sits in a scroll area: on big screens it fills all the space,
    // on small ones (laptops) it scrolls instead of being cut off.
    auto scrollable = [](QWidget* page) {
        auto* area = new QScrollArea;
        area->setWidgetResizable(true);
        area->setFrameShape(QFrame::NoFrame);
        area->setWidget(page);
        return area;
    };
    m_pages->addWidget(scrollable(today));
    m_pages->addWidget(scrollable(m_study));
    m_pages->addWidget(scrollable(new HabitsPage(store)));
    m_pages->addWidget(scrollable(m_planner));
    m_pages->addWidget(scrollable(m_calculator));
    auto* social = new SocialPage(store, account, sync, m_timer);
    connect(social, &SocialPage::editTaskRequested, m_planner, &PlannerPage::editTask);
    m_pages->addWidget(social);
    m_pages->addWidget(scrollable(rewards));
    // With a pet, reserve a free lane under the pages for it to walk in.
    auto* pageArea = new QWidget;
    auto* pageCol = new QVBoxLayout(pageArea);
    // An animal pet from the shop walks in its own lane at the bottom of the
    // page area (pages get extra bottom space so it never covers content).
    const RewardItem* animal = findReward(equipped);
    const bool showAnimal = animal && animal->kind == RewardKind::Pet && store->settings.companionVisible;
    pageCol->setContentsMargins(0, 0, 0, showAnimal ? Theme::PetLane : 0);
    pageCol->addWidget(m_pages);
    root->addWidget(pageArea, 1);
    setCentralWidget(central);
    if (showAnimal)
        m_pets << new RoamingPet(animal->id, animal->name, central, Theme::SidebarWidth);

    connect(m_nav, &QButtonGroup::idClicked, this, &MainWindow::navigate);
    connect(settings, &QPushButton::clicked, this, &MainWindow::openSettings);
    connect(m_stars, &QPushButton::clicked, this, &MainWindow::showRewards);
    connect(m_userBar, &QPushButton::clicked, this, &MainWindow::showProfilePopup);
    connect(today, &TodayPage::editProfileRequested, this, &MainWindow::editProfile);
    connect(rewards, &RewardsPage::appearanceChanged, this, &MainWindow::appearanceChanged);
    connect(today, &TodayPage::newTaskRequested, this, [this](bool scheduled) {
        // Agenda items get the next full hour as a starting time (editable in the form).
        const QTime nextHour((QTime::currentTime().hour() + 1) % 24, 0);
        m_planner->addTask(QDate::currentDate(), scheduled ? nextHour : QTime());
    });
    connect(today, &TodayPage::editTaskRequested, m_planner, &PlannerPage::editTask);
    connect(today, &TodayPage::deleteTaskRequested, m_planner, &PlannerPage::deleteTask);
    connect(today, &TodayPage::taskMenuRequested, m_planner, &PlannerPage::showTaskMenu);
    connect(today, &TodayPage::openPlanner, this, [this](const QDate& d) {
        m_planner->selectDate(d);
        navigate(PlannerIndex);
    });
    connect(today, &TodayPage::openPomodoro, this, [this] {
        m_study->showPomodoro();
        navigate(StudyIndex);
    });

    auto updateSidebar = [this] {
        m_stars->setText(QString("★  %1").arg(m_store->rewards.stars));
        const Profile& p = m_store->profile;
        const QString name = m_store->settings.userName.isEmpty() ? tr("You") : m_store->settings.userName;
        m_userName->setText(fontMetrics().elidedText(name, Qt::ElideRight, 100));
        const QString second = p.note.isEmpty() ? (p.handle.isEmpty() ? presenceName(p.presence) : p.handle)
                                                : p.note;
        m_userHandle->setText(fontMetrics().elidedText(second, Qt::ElideRight, 100));
        m_userAvatar->setImagePath(m_store->mediaPath(p.avatarFile));
        m_userAvatar->setName(name, p.nameColor);
        m_userAvatar->setPresence(p.presence);
    };
    connect(m_store, &DataStore::changed, this, updateSidebar);
    updateSidebar();
    connect(m_store, &DataStore::starsEarned, this, [this](int delta, const QString& reason) {
        if (delta > 0) {
            for (RoamingPet* pet : m_pets)
                pet->celebrate(tr("+%1 ★  %2").arg(delta).arg(reason));
            if (m_companion)   // a task, habit, candle or review was completed
                m_companion->celebrate();
        }
    });
    // Reaching the daily focus goal gets the companion's special move.
    // Remembered per day, so the first goal after midnight is celebrated too.
    auto goalMetToday = [this] {
        return m_store->focusMinutesOn(QDate::currentDate()) >= m_store->settings.dailyGoalMinutes;
    };
    if (goalMetToday())
        m_goalDay = QDate::currentDate();
    connect(m_store, &DataStore::changed, this, [this, goalMetToday] {
        if (goalMetToday() && m_goalDay != QDate::currentDate()) {
            m_goalDay = QDate::currentDate();
            if (m_companion)
                m_companion->celebrateGoal();
        }
    });
    // Shown on the next event-loop turn (queued), so whoever was saving can roll
    // back first; a blocking dialog right here could let another save run in between.
    connect(m_store, &DataStore::saveFailed, this, [this](const QString& path) {
        QMessageBox::warning(this, tr("Could not save"),
                             tr("Focal couldn't save your data to:\n%1\n\nCheck that the folder is "
                                "writable and there is free disk space.").arg(path));
    }, Qt::QueuedConnection);
    navigate(TodayIndex);
}

void MainWindow::navigate(int index)
{
    m_pages->setCurrentIndex(index);
    if (QAbstractButton* b = m_nav->button(index))
        b->setChecked(true);
    if (index == CalculatorIndex)
        m_calculator->focusInput();   // ready to type
}

void MainWindow::showRewards()
{
    navigate(RewardsIndex);
}

bool MainWindow::okToQuit()
{
    // Last chance for changes that couldn't be saved yet.
    while (m_store->hasUnsavedChanges() && !m_store->save(false)) {
        // When the data file couldn't be read at startup, Focal protects it and
        // never writes to it, so retrying can't help; only a copy can.
        const bool canRetry = !m_store->savingDisabled();
        const QString why = canRetry
            ? tr("Focal can't save your latest changes to:\n%1\n\n"
                 "Free some disk space or check the folder and retry, or save a copy somewhere else.")
            : tr("Your data file couldn't be read when Focal started, so Focal is protecting it and "
                 "won't write to it:\n%1\n\nSave a copy of this session somewhere else to keep it.");
        QMessageBox box(QMessageBox::Warning, tr("Unsaved changes"), why.arg(m_store->filePath()),
                        QMessageBox::NoButton, this);
        QPushButton* retry = canRetry ? box.addButton(tr("Retry"), QMessageBox::AcceptRole) : nullptr;
        QPushButton* copy = box.addButton(tr("Save a copy..."), QMessageBox::ActionRole);
        QPushButton* discard = box.addButton(tr("Quit without saving"), QMessageBox::DestructiveRole);
        box.addButton(tr("Keep Focal open"), QMessageBox::RejectRole);
        box.setDefaultButton(retry ? retry : copy);
        box.exec();
        if (retry && box.clickedButton() == retry)
            continue;   // try saving again
        if (box.clickedButton() == discard)
            return true;
        if (box.clickedButton() == copy) {
            const QString parent = QFileDialog::getExistingDirectory(
                this, tr("Choose where to save a copy of your Focal data"));
            if (parent.isEmpty())
                continue;
            const int exportedRevision = m_store->revision();
            const QString folder = m_store->exportBackup(parent);
            if (!folder.isEmpty()) {
                QMessageBox::information(this, tr("Copy saved"), tr("Your data was saved to:\n%1").arg(folder));
                // Something new may have happened while that message was open
                // (e.g. a Pomodoro finished): then ask again.
                if (m_store->revision() == exportedRevision)
                    return true;   // rescued
                continue;
            }
            QMessageBox::warning(this, tr("Copy failed"),
                                 tr("Focal couldn't write a copy inside:\n%1\n\nTry another folder.").arg(parent));
            continue;
        }
        return false;   // keep Focal open
    }
    return true;
}

void MainWindow::closeEvent(QCloseEvent* event)
{
    if (!okToQuit()) {
        event->ignore();   // keep Focal open so nothing is lost
        return;
    }
    QMainWindow::closeEvent(event);
}

void MainWindow::leaveFullScreen()
{
    m_wasMaximized ? showMaximized() : showNormal();
}

void MainWindow::showProfilePopup()
{
    auto* popup = new ProfilePopup(m_store, this);
    connect(popup->card(), &ProfileCard::editProfileRequested, this, &MainWindow::editProfile);
    connect(popup->card(), &ProfileCard::rewardsRequested, this, &MainWindow::showRewards);
    connect(popup->card(), &ProfileCard::settingsRequested, this, &MainWindow::openSettings);
    popup->adjustSize();
    // Open just above the user bar, kept inside the screen.
    const QPoint barTop = m_userBar->mapToGlobal(QPoint(-14, 0));
    QPoint pos(barTop.x(), barTop.y() - popup->height() + 10);
    if (const QScreen* screen = this->screen())
        pos.setY(qMax(screen->availableGeometry().top(), pos.y()));
    popup->move(pos);
    popup->show();
}

void MainWindow::editProfile()
{
    ProfileDialog dlg(m_store, this);
    dlg.exec();
}

void MainWindow::openSettings()
{
    SettingsDialog dlg(m_store, this);
    // The app style, or a reset/erase (palette, icon, pet), needs a rebuild.
    const Rewards before = m_store->rewards;
    const QString modeBefore = m_store->settings.uiMode;
    const int scaleBefore = m_store->settings.interfaceScale;
    dlg.exec();
    const Rewards& after = m_store->rewards;

    // A new interface size is applied when Focal starts: offer to restart now.
    if (scaleBefore != m_store->settings.interfaceScale
        && QMessageBox::question(this, tr("Interface size"),
                                 tr("Restart Focal now to apply the new interface size?\n\n"
                                    "A running Pomodoro or Deep Work timer will stop. "
                                    "Everything else is already saved."))
               == QMessageBox::Yes) {
        // Same unsaved-changes check as closing; then quit only if the new
        // instance really started ("--restarted" waits for our lock).
        if (!okToQuit())
            return;
        if (QProcess::startDetached(QCoreApplication::applicationFilePath(), {"--restarted"})) {
            QCoreApplication::quit();
            return;
        }
        QMessageBox::warning(this, tr("Interface size"),
                             tr("Focal couldn't restart itself. Close and open it again to apply the new size."));
        // fall through: still apply any other appearance change
    }
    if (before.palette != after.palette || before.icon != after.icon || before.pets != after.pets
        || modeBefore != m_store->settings.uiMode)
        emit appearanceChanged();
}

void MainWindow::showTodayReminder()
{
    if (m_store->pendingTasksOn(QDate::currentDate()) == 0)
        return;
    TodayReminderDialog dlg(m_store, this);
    dlg.exec();
    if (dlg.openPlannerRequested()) {
        m_planner->selectDate(QDate::currentDate());
        navigate(PlannerIndex);
    }
}

