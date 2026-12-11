#include "TodayPage.h"

#include <QButtonGroup>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLocale>
#include <QPushButton>
#include <QScrollArea>
#include <QVBoxLayout>

#include "BannerWidget.h"
#include "ProgressRing.h"
#include "SegmentedControl.h"
#include "Theme.h"
#include "UiHelpers.h"
#include "data/DataStore.h"
#include "models/PomodoroTimer.h"

using State = PomodoroTimer::State;

namespace {

QVBoxLayout* padded(QWidget* w, int spacing = 10)
{
    auto* col = new QVBoxLayout(w);
    col->setContentsMargins(Theme::CardPadding, Theme::CardPadding, Theme::CardPadding, Theme::CardPadding);
    col->setSpacing(spacing);
    return col;
}

QString timeRange(const PlannerTask* t)
{
    QString text = t->time.toString("HH:mm");
    if (t->minutes > 0)
        text += " – " + t->time.addSecs(t->minutes * 60).toString("HH:mm");
    return text;
}

} // namespace

TodayPage::TodayPage(DataStore* store, PomodoroTimer* timer, QWidget* parent)
    : QWidget(parent), m_store(store), m_timer(timer)
{
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(Theme::PagePadding, Theme::PagePadding, Theme::PagePadding, Theme::PagePadding);
    root->setSpacing(Theme::Gap);

    auto newTaskButton = [this] {
        QPushButton* b = Ui::button(tr("New task"), "primary");
        b->setIcon(Ui::glyphIcon(Ui::Glyph::Add, Theme::OnAccent));
        b->setMinimumHeight(42);
        connect(b, &QPushButton::clicked, this, [this] { emit newTaskRequested(false); });
        return b;
    };

    // Plain header (no banner): title, subtitle, "Add banner" and "New task".
    m_plainHeader = new QWidget;
    auto* headerActions = new QWidget;
    auto* actionsRow = new QHBoxLayout(headerActions);
    actionsRow->setContentsMargins(0, 0, 0, 0);
    QPushButton* addBanner = Ui::button(tr("Add banner"), "ghost");
    addBanner->setIcon(Ui::glyphIcon(Ui::Glyph::Edit, Theme::PrimaryDark));
    connect(addBanner, &QPushButton::clicked, this, &TodayPage::editProfileRequested);
    actionsRow->addWidget(addBanner);
    actionsRow->addWidget(newTaskButton());
    m_subtitle = Ui::label(QString(), "subtitle");
    QHBoxLayout* plain = Ui::pageHeader(Ui::label(tr("Today"), "title"), m_subtitle, headerActions);
    plain->setContentsMargins(0, 0, 0, 0);
    m_plainHeader->setLayout(plain);
    root->addWidget(m_plainHeader);

    // Banner header: the user's (possibly animated) image drawn behind the top
    // of the page, fading into the background. A spacer keeps room for it.
    m_banner = new BannerWidget(this);
    m_banner->setHeroMode(true);
    m_banner->lower();
    auto* bannerButtons = new QHBoxLayout(m_banner);
    bannerButtons->setContentsMargins(Theme::PagePadding, Theme::PagePadding, Theme::PagePadding, 0);
    bannerButtons->setAlignment(Qt::AlignTop);
    bannerButtons->addStretch();
    QPushButton* editBanner = Ui::button(tr("Edit banner"));
    editBanner->setIcon(Ui::glyphIcon(Ui::Glyph::Edit, Qt::white));
    editBanner->setStyleSheet("QPushButton{background:rgba(255,255,255,0.20);color:white;}"
                              "QPushButton:hover{background:rgba(255,255,255,0.32);}");
    connect(editBanner, &QPushButton::clicked, this, &TodayPage::editProfileRequested);
    bannerButtons->addWidget(editBanner, 0, Qt::AlignTop);
    bannerButtons->addWidget(newTaskButton(), 0, Qt::AlignTop);
    m_bannerSpace = new QWidget;
    m_bannerSpace->setFixedHeight(Theme::BannerHeight - Theme::BannerOverlap - Theme::PagePadding - Theme::Gap);
    m_bannerSpace->setAttribute(Qt::WA_TransparentForMouseEvents);
    root->addWidget(m_bannerSpace);

    auto* body = new QHBoxLayout;
    body->setSpacing(Theme::Gap);

    // ---- Left: priorities + agenda ---------------------------------------------------
    auto* left = new QVBoxLayout;
    left->setSpacing(Theme::Gap);
    left->addWidget(listCard(tr("Priorities"), m_priorityCount, m_priorities, false), 1);
    left->addWidget(listCard(tr("Agenda"), m_agendaCount, m_agenda, true), 1);
    body->addLayout(left, 1);

    // ---- Right: focus card + week calendar ------------------------------------------
    auto* right = new QVBoxLayout;
    right->setSpacing(Theme::Gap);

    QFrame* focus = Ui::card();
    focus->setProperty("card", "dark");
    focus->setMinimumWidth(270);
    focus->setMaximumWidth(380);
    QVBoxLayout* focusCol = padded(focus, 14);
    auto* focusHead = new QHBoxLayout;
    auto* target = new QLabel;
    target->setPixmap(Ui::glyphIcon(Ui::Glyph::Stopwatch, Theme::Accent, 22, false).pixmap(22, 22));
    QLabel* focusTitle = Ui::label(tr("Focus mode"), "section");
    focusTitle->setStyleSheet(QString("color:%1;").arg(Theme::TextOnDark.name()));
    QPushButton* candle = Ui::button(tr("Candle view"), "ghost");
    candle->setStyleSheet(QString("QPushButton{color:%1;} QPushButton:hover{background:%2;}")
                              .arg(Theme::mix(Theme::TextOnDark, Theme::PrimaryDeep, 0.3).name(), Theme::mix(Theme::PrimaryDeep, Theme::Primary, 0.6).name()));
    connect(candle, &QPushButton::clicked, this, &TodayPage::openPomodoro);
    focusHead->addWidget(target);
    focusHead->addWidget(focusTitle);
    focusHead->addStretch();
    focusHead->addWidget(candle);
    focusCol->addLayout(focusHead);

    m_ring = new ProgressRing;
    m_ring->setMinimumSize(140, 140);   // shrinks on small windows, up to 220 px
    m_ring->setMaximumSize(220, 220);
    m_ring->setThickness(12);
    m_ring->setBigPointSize(34);
    m_ring->setColors(Theme::mix(Theme::PrimaryDeep, Theme::Surface, 0.22), Theme::Accent,
                      Theme::TextOnDark, Theme::mix(Theme::TextOnDark, Theme::PrimaryDeep, 0.3));
    focusCol->addWidget(m_ring, 0, Qt::AlignHCenter);

    m_focusButton = Ui::button(QString(), "primary");
    m_focusButton->setMinimumHeight(46);
    connect(m_focusButton, &QPushButton::clicked, m_timer, &PomodoroTimer::startOrPause);
    focusCol->addWidget(m_focusButton);
    m_goalLabel = Ui::label(QString(), "caption");
    m_goalLabel->setStyleSheet(QString("color:%1;").arg(Theme::mix(Theme::TextOnDark, Theme::PrimaryDeep, 0.3).name()));
    m_goalLabel->setAlignment(Qt::AlignCenter);
    focusCol->addWidget(m_goalLabel);
    right->addWidget(focus);

    QFrame* week = Ui::card();
    week->setMinimumWidth(270);
    week->setMaximumWidth(380);
    QVBoxLayout* weekCol = padded(week, 12);
    auto* weekHead = new QHBoxLayout;
    m_weekLabel = Ui::label(QString(), "section");
    QPushButton* prev = Ui::iconButton(Ui::Glyph::Left, tr("Previous week"));
    QPushButton* next = Ui::iconButton(Ui::Glyph::Right, tr("Next week"));
    weekHead->addWidget(m_weekLabel);
    weekHead->addStretch();
    weekHead->addWidget(prev);
    weekHead->addWidget(next);
    weekCol->addLayout(weekHead);
    weekCol->addWidget(Ui::divider());
    auto* days = new QGridLayout;
    days->setHorizontalSpacing(4);
    const QLocale en(QLocale::English);
    for (int d = 0; d < 7; ++d) {
        QLabel* name = Ui::label(en.dayName(d + 1, QLocale::ShortFormat), "caption");
        name->setAlignment(Qt::AlignCenter);
        days->addWidget(name, 0, d);
        QPushButton* b = Ui::button(QString(), "day");
        b->setCheckable(true);
        b->setFixedSize(42, 42);
        connect(b, &QPushButton::clicked, this, [this, d] {
            emit openPlanner(m_weekMonday.addDays(d));
            refreshWeek();   // keep "today" as the highlighted day here
        });
        m_dayButtons.append(b);
        days->addWidget(b, 1, d, Qt::AlignCenter);
    }
    weekCol->addLayout(days);
    right->addWidget(week);
    right->addStretch();
    body->addLayout(right);
    root->addLayout(body, 1);

    const QDate today = QDate::currentDate();
    m_weekMonday = today.addDays(1 - today.dayOfWeek());
    // The strip follows the current week (also across midnight) until the user
    // browses to another week; coming back to this week follows it again.
    auto browse = [this](int days) {
        m_weekMonday = m_weekMonday.addDays(days);
        const QDate now = QDate::currentDate();
        m_followWeek = m_weekMonday == now.addDays(1 - now.dayOfWeek());
        refreshWeek();
    };
    connect(prev, &QPushButton::clicked, this, [browse] { browse(-7); });
    connect(next, &QPushButton::clicked, this, [browse] { browse(7); });
    connect(m_timer, &PomodoroTimer::ticked, this, &TodayPage::refreshTimer);
    connect(m_timer, &PomodoroTimer::stateChanged, this, &TodayPage::refreshTimer);
    connect(m_store, &DataStore::changed, this, &TodayPage::refresh);
    refresh();
}

QFrame* TodayPage::listCard(const QString& title, QLabel*& counter, QVBoxLayout*& list, bool scheduled)
{
    QFrame* card = Ui::card();
    QVBoxLayout* col = padded(card);
    auto* head = new QHBoxLayout;
    head->addWidget(Ui::label(title, "section"));
    head->addStretch();
    if (scheduled) {   // Agenda: today's timeline, or everything still pending
        m_agendaMode = new SegmentedControl;
        m_agendaMode->addSegment(tr("Today"));
        m_agendaMode->addSegment(tr("Pending"));
        m_agendaMode->setCurrentIndex(0);
        m_agendaMode->setToolTip(tr("Pending: unfinished activities, overdue and for the next 7 days"));
        connect(m_agendaMode, &SegmentedControl::currentChanged, this, &TodayPage::refresh);
        head->addWidget(m_agendaMode);
        head->addSpacing(8);
    }
    counter = Ui::label(QString(), "caption");
    head->addWidget(counter);
    // Each list has its own "Add": the Agenda one presets a time, so the new
    // task shows up right here (untimed tasks go to Priorities).
    QPushButton* add = Ui::button(tr("Add"), "ghost");
    add->setIcon(Ui::glyphIcon(Ui::Glyph::Add, Theme::PrimaryDark));
    add->setToolTip(scheduled ? tr("Add something at a specific time today")
                              : tr("Add a task for today"));
    connect(add, &QPushButton::clicked, this, [this, scheduled] { emit newTaskRequested(scheduled); });
    head->addWidget(add);
    col->addLayout(head);
    col->addWidget(Ui::divider());

    auto* scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    auto* inner = new QWidget;
    list = new QVBoxLayout(inner);
    list->setContentsMargins(0, 0, 6, 0);
    list->setSpacing(0);
    scroll->setWidget(inner);
    col->addWidget(scroll, 1);
    return card;
}

void TodayPage::refresh()
{
    const QDate today = QDate::currentDate();
    const QString subtitle = Ui::longDate(today) + "   ·   " + Ui::greeting(m_store->settings.userName);
    m_subtitle->setText(subtitle);

    // Show the banner header when the profile has a banner image.
    m_banner->setImagePath(m_store->mediaPath(m_store->profile.bannerFile));
    m_banner->setTexts(tr("Today"), subtitle);
    m_banner->setVisible(m_banner->hasImage());
    m_bannerSpace->setVisible(m_banner->hasImage());
    m_plainHeader->setVisible(!m_banner->hasImage());

    Ui::clearLayout(m_priorities);
    Ui::clearLayout(m_agenda);
    int priorities = 0, prioritiesDone = 0, agenda = 0, agendaDone = 0;
    const bool pendingView = m_agendaMode->currentIndex() == 1;

    // Agenda and Planner share DataStore::tasks, so every change made here
    // (or there) shows up in both through DataStore::changed.
    for (const PlannerTask* t : m_store->tasksOn(today)) {
        const bool done = t->isDoneOn(today);
        QVBoxLayout* list = nullptr;
        if (!t->time.isValid()) {
            ++priorities;
            prioritiesDone += done;
            list = m_priorities;
        } else {
            ++agenda;
            agendaDone += done;
            if (!pendingView)
                list = m_agenda;
        }
        if (list) {
            list->addWidget(taskRow(t, today));
            list->addWidget(Ui::divider());
        }
    }

    if (priorities == 0)
        m_priorities->addWidget(Ui::label(tr("No priorities for today. Add one with \"New task\"."), "muted"));
    m_priorities->addStretch();
    m_priorityCount->setText(priorities ? tr("%1 of %2 done").arg(prioritiesDone).arg(priorities) : QString());

    if (pendingView) {
        fillPending();
    } else {
        if (agenda == 0)
            m_agenda->addWidget(Ui::label(
                tr("Nothing scheduled today. Use \"Add\" to plan something at a specific time."), "muted"));
        m_agenda->addStretch();
        m_agendaCount->setText(agenda ? tr("%1 of %2 done").arg(agendaDone).arg(agenda) : QString());
    }

    const int minutes = m_store->focusMinutesOn(today);
    m_goalLabel->setText(tr("%1 of %2 focus minutes today").arg(minutes).arg(m_store->settings.dailyGoalMinutes));
    refreshTimer();
    refreshWeek();
}

QWidget* TodayPage::taskRow(const PlannerTask* t, const QDate& day)
{
    const Category cat = m_store->categoryById(t->categoryId);
    const bool done = t->isDoneOn(day);
    const QString id = t->id;

    auto* row = new Ui::ClickableRow;
    auto* layout = new QHBoxLayout(row);
    layout->setContentsMargins(6, 10, 6, 10);
    layout->setSpacing(14);
    connect(row, &Ui::ClickableRow::doubleClicked, this, [this, id] { emit editTaskRequested(id); });
    connect(row, &QWidget::customContextMenuRequested, this, [this, row, id, day](const QPoint& pos) {
        emit taskMenuRequested(id, day, row->mapToGlobal(pos));
    });

    auto* check = new Ui::CheckCircle(cat.color, 28);
    check->setChecked(done);
    check->setToolTip(done ? tr("Mark as not done") : tr("Mark as done"));
    connect(check, &QAbstractButton::clicked, this,
            [this, id, day](bool checked) { m_store->setTaskDone(id, day, checked); });
    layout->addWidget(check);

    if (t->time.isValid())
        layout->addWidget(Ui::label(timeRange(t), "timepill"));

    QLabel* title = Ui::label(t->title);
    title->setToolTip(t->title);
    // Long titles may be cut when the window is narrow instead of forcing it wider.
    title->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    title->setMinimumWidth(60);
    title->setStyleSheet(done ? QString("font-size:11pt; color:%1; text-decoration: line-through;")
                                    .arg(Theme::TextMuted.name())
                              : QString("font-size:11pt;"));
    layout->addWidget(title, 1);
    if (!cat.id.isEmpty())
        layout->addWidget(Ui::pill(cat.name, cat.color));
    if (!t->time.isValid()) {   // timed rows already show their duration in the time slot
        QLabel* minutes = Ui::label(t->minutes > 0 ? Ui::minutesText(t->minutes) : QString(), "muted");
        minutes->setMinimumWidth(56);
        minutes->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        layout->addWidget(minutes);
    }

    // Visible edit / delete actions (double-click and right-click also work).
    QPushButton* edit = Ui::iconButton(Ui::Glyph::Edit, tr("Edit task"));
    QPushButton* remove = Ui::iconButton(Ui::Glyph::Delete, tr("Delete task"));
    connect(edit, &QPushButton::clicked, this, [this, id] { emit editTaskRequested(id); });
    connect(remove, &QPushButton::clicked, this, [this, id] { emit deleteTaskRequested(id); });
    layout->addWidget(edit);
    layout->addWidget(remove);
    return row;
}

void TodayPage::fillPending()
{
    const QDate today = QDate::currentDate();
    const QList<DataStore::Occurrence> pending = m_store->pendingOccurrences(today);
    QString lastHeading;
    for (const DataStore::Occurrence& o : pending) {
        const QString heading = o.day < today             ? tr("Overdue")
                              : o.day == today            ? tr("Today")
                              : o.day == today.addDays(1) ? tr("Tomorrow")
                                                          : Ui::longDate(o.day);
        if (heading != lastHeading) {
            QLabel* h = Ui::label(heading, "caption");
            if (o.day < today)
                h->setStyleSheet(QString("color:%1; font-weight:600;").arg(Theme::Danger.name()));
            h->setContentsMargins(6, lastHeading.isEmpty() ? 4 : 14, 0, 2);
            m_agenda->addWidget(h);
            lastHeading = heading;
        }
        QWidget* row = taskRow(o.task, o.day);
        if (o.day < today)   // say which day it was due
            row->setToolTip(tr("Due %1").arg(Ui::longDate(o.day)));
        m_agenda->addWidget(row);
        m_agenda->addWidget(Ui::divider());
    }
    if (pending.isEmpty())
        m_agenda->addWidget(Ui::label(tr("All caught up. Nothing pending for the next 7 days."), "muted"));
    m_agenda->addStretch();
    m_agendaCount->setText(pending.isEmpty() ? QString() : tr("%1 pending").arg(pending.size()));
}

void TodayPage::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    m_banner->setGeometry(0, 0, width(), Theme::BannerHeight);   // full width, behind the page
}

void TodayPage::refreshTimer()
{
    m_ring->setValue(m_timer->remainingFraction());
    m_ring->setText(m_timer->remainingText(), m_timer->stageName());
    switch (m_timer->state()) {
    case State::Running:
        m_focusButton->setText(tr("Pause"));
        m_focusButton->setIcon(Ui::glyphIcon(Ui::Glyph::Pause, Theme::OnAccent));
        break;
    case State::Paused:
        m_focusButton->setText(tr("Resume"));
        m_focusButton->setIcon(Ui::glyphIcon(Ui::Glyph::Play, Theme::OnAccent));
        break;
    case State::Idle:
        m_focusButton->setText(m_timer->stage() == PomodoroTimer::Stage::Focus ? tr("Start session")
                                                                               : tr("Start break"));
        m_focusButton->setIcon(Ui::glyphIcon(Ui::Glyph::Play, Theme::OnAccent));
        break;
    }
}

void TodayPage::refreshWeek()
{
    if (m_followWeek) {
        const QDate now = QDate::currentDate();
        m_weekMonday = now.addDays(1 - now.dayOfWeek());
    }
    const QDate today = QDate::currentDate();
    m_weekLabel->setText(QLocale(QLocale::English).toString(m_weekMonday.addDays(3), "MMMM"));
    for (int d = 0; d < 7; ++d) {
        const QDate day = m_weekMonday.addDays(d);
        QPushButton* b = m_dayButtons[d];
        b->setText(QString::number(day.day()));
        b->setChecked(day == today);
        const int count = m_store->pendingTasksOn(day);
        b->setToolTip(count ? tr("%1 pending tasks - click to open the planner").arg(count)
                            : tr("Open in planner"));
    }
}
