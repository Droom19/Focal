#include "PomodoroPage.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>

#include "CandleWidget.h"
#include "ProgressRing.h"
#include "Theme.h"
#include "UiHelpers.h"
#include "data/DataStore.h"
#include "models/PomodoroTimer.h"

using Stage = PomodoroTimer::Stage;
using State = PomodoroTimer::State;

PomodoroPage::PomodoroPage(DataStore* store, PomodoroTimer* timer, QWidget* parent)
    : QWidget(parent), m_store(store), m_timer(timer)
{
    auto* root = new QHBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(Theme::Gap);

    // ---- Candle card ----------------------------------------------------------
    QFrame* candleCard = Ui::card();
    auto* col = new QVBoxLayout(candleCard);
    col->setContentsMargins(Theme::CardPadding, Theme::CardPadding, Theme::CardPadding, Theme::CardPadding);
    col->setSpacing(10);

    m_stage = Ui::label(QString(), "pill");
    m_candle = new CandleWidget;
    m_time = Ui::label(QString(), "timer");
    m_time->setAlignment(Qt::AlignCenter);

    m_intention = new QLineEdit;
    m_intention->setPlaceholderText(tr("What are you working on?"));
    m_intention->setFixedWidth(360);
    m_intention->setAlignment(Qt::AlignCenter);
    m_intention->setText(m_timer->intention());   // keeps it after a window rebuild
    connect(m_intention, &QLineEdit::textChanged, m_timer, &PomodoroTimer::setIntention);

    m_resetButton = Ui::button(tr("Reset"), "ghost");
    m_resetButton->setIcon(Ui::glyphIcon(Ui::Glyph::Reset, Theme::PrimaryDark));
    m_startButton = Ui::button(tr("Start"), "primary");
    m_startButton->setMinimumWidth(170);
    m_startButton->setMinimumHeight(44);
    m_skipButton = Ui::button(tr("Skip") + "  ", "ghost");
    m_skipButton->setIcon(Ui::glyphIcon(Ui::Glyph::Skip, Theme::PrimaryDark, 16, false));
    m_skipButton->setLayoutDirection(Qt::RightToLeft);   // icon after the text

    connect(m_startButton, &QPushButton::clicked, m_timer, &PomodoroTimer::startOrPause);
    connect(m_resetButton, &QPushButton::clicked, m_timer, &PomodoroTimer::reset);
    connect(m_skipButton, &QPushButton::clicked, m_timer, &PomodoroTimer::skip);

    auto* buttons = new QHBoxLayout;
    buttons->addStretch();
    buttons->addWidget(m_resetButton);
    buttons->addSpacing(8);
    buttons->addWidget(m_startButton);
    buttons->addSpacing(8);
    buttons->addWidget(m_skipButton);
    buttons->addStretch();

    col->addWidget(m_stage, 0, Qt::AlignHCenter);
    col->addWidget(m_candle, 1);
    col->addWidget(m_time);
    col->addWidget(m_intention, 0, Qt::AlignHCenter);
    col->addSpacing(6);
    col->addLayout(buttons);
    root->addWidget(candleCard, 3);

    // ---- Today summary card ---------------------------------------------------------
    QFrame* summary = Ui::card();
    summary->setMinimumWidth(280);
    summary->setMaximumWidth(360);
    auto* side = new QVBoxLayout(summary);
    side->setContentsMargins(Theme::CardPadding, Theme::CardPadding, Theme::CardPadding, Theme::CardPadding);
    side->setSpacing(12);
    side->addWidget(Ui::label(tr("Today's focus"), "section"));
    m_ring = new ProgressRing;
    m_ring->setFixedSize(170, 170);
    side->addWidget(m_ring, 0, Qt::AlignHCenter);
    side->addWidget(Ui::divider());
    side->addWidget(Ui::label(tr("Today's sessions"), "muted"));
    m_sessionList = new QVBoxLayout;
    m_sessionList->setSpacing(8);
    side->addLayout(m_sessionList);
    side->addStretch();
    root->addWidget(summary, 1);

    connect(m_timer, &PomodoroTimer::ticked, this, &PomodoroPage::refreshTimer);
    connect(m_timer, &PomodoroTimer::stateChanged, this, &PomodoroPage::refreshTimer);
    connect(m_store, &DataStore::changed, this, &PomodoroPage::refreshSummary);
    refreshTimer();
    refreshSummary();
}

void PomodoroPage::refreshTimer()
{
    // Keep the field in sync if the timer's intention was cleared (data reset).
    if (m_intention->text() != m_timer->intention() && m_timer->intention().isEmpty())
        m_intention->clear();
    const State state = m_timer->state();
    const bool focus = m_timer->stage() == Stage::Focus;

    QString stage = m_timer->stageName();
    if (focus)
        stage += tr("  ·  Session %1 of %2").arg(m_timer->sessionInCycle())
                     .arg(m_store->settings.sessionsBeforeLongBreak);
    m_stage->setText(stage);
    m_time->setText(m_timer->remainingText());

    m_candle->setRemaining(m_timer->remainingFraction());
    if (state == State::Idle)
        m_candle->setMode(CandleWidget::Mode::Unlit);
    else if (state == State::Paused)
        m_candle->setMode(CandleWidget::Mode::Paused);
    else
        m_candle->setMode(focus ? CandleWidget::Mode::Burning : CandleWidget::Mode::Break);

    const QColor iconColor = Theme::OnAccent;
    if (state == State::Running) {
        m_startButton->setText(tr("Pause"));
        m_startButton->setIcon(Ui::glyphIcon(Ui::Glyph::Pause, iconColor));
    } else {
        m_startButton->setText(state == State::Paused ? tr("Resume")
                               : focus ? tr("Start focus") : tr("Start break"));
        m_startButton->setIcon(Ui::glyphIcon(Ui::Glyph::Play, iconColor));
    }
    m_resetButton->setEnabled(state != State::Idle);
}

void PomodoroPage::refreshSummary()
{
    const QDate today = QDate::currentDate();
    const int minutes = m_store->focusMinutesOn(today);
    const int goal = m_store->settings.dailyGoalMinutes;
    m_ring->setValue(double(minutes) / goal);
    m_ring->setText(QString::number(minutes), tr("of %1 min goal").arg(goal));

    Ui::clearLayout(m_sessionList);
    int shown = 0;
    for (auto it = m_store->focusSessions.crbegin(); it != m_store->focusSessions.crend(); ++it) {
        if (it->end.date() != today)
            continue;
        auto* row = new QHBoxLayout;
        row->addWidget(Ui::colorDot(it->completed ? Theme::Accent : Theme::TextMuted, 8));
        auto* name = Ui::label(it->completed
            ? it->label
            : tr("%1 (ended early, %2)").arg(it->label, Ui::minutesText(it->minutes())));
        name->setWordWrap(true);
        row->addWidget(name, 1);
        row->addWidget(Ui::label(it->end.time().toString("HH:mm"), "caption"));
        m_sessionList->addLayout(row);
        if (++shown == 6)
            break;
    }
    if (shown == 0)
        m_sessionList->addWidget(Ui::label(tr("No sessions yet. Light the candle!"), "caption"));
}
