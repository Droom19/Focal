#include "StreakPage.h"

#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QVBoxLayout>

#include "HeatmapWidget.h"
#include "ProgressRing.h"
#include "Theme.h"
#include "UiHelpers.h"
#include "data/DataStore.h"

namespace {

// Card with a big number and a caption, e.g. "6 days / Current streak".
QFrame* statCard(const QString& caption, QLabel*& value)
{
    QFrame* card = Ui::card();
    auto* col = new QVBoxLayout(card);
    col->setContentsMargins(Theme::CardPadding, Theme::CardPadding, Theme::CardPadding, Theme::CardPadding);
    col->addWidget(Ui::label(caption, "muted"));
    value = Ui::label(QString(), "big");
    col->addWidget(value);
    col->addStretch();
    return card;
}

} // namespace

StreakPage::StreakPage(DataStore* store, QWidget* parent) : QWidget(parent), m_store(store)
{
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(Theme::Gap);

    auto* top = new QHBoxLayout;
    top->setSpacing(Theme::Gap);

    // Today vs. goal.
    QFrame* today = Ui::card();
    auto* todayRow = new QHBoxLayout(today);
    todayRow->setContentsMargins(Theme::CardPadding, Theme::CardPadding, Theme::CardPadding, Theme::CardPadding);
    todayRow->setSpacing(Theme::Gap);
    m_ring = new ProgressRing;
    m_ring->setFixedSize(150, 150);
    todayRow->addWidget(m_ring);
    auto* todayText = new QVBoxLayout;
    todayText->addStretch();
    todayText->addWidget(Ui::label(tr("Today's goal"), "section"));
    m_goalText = Ui::label(QString(), "muted");
    m_goalText->setWordWrap(true);
    todayText->addWidget(m_goalText);
    todayText->addStretch();
    todayRow->addLayout(todayText, 1);
    top->addWidget(today, 2);

    top->addWidget(statCard(tr("Current streak"), m_current), 1);
    top->addWidget(statCard(tr("Best streak"), m_best), 1);
    root->addLayout(top);

    // Heatmap.
    QFrame* heat = Ui::card();
    auto* heatCol = new QVBoxLayout(heat);
    heatCol->setContentsMargins(Theme::CardPadding, Theme::CardPadding, Theme::CardPadding, Theme::CardPadding);
    heatCol->addWidget(Ui::label(tr("Last 3 months"), "section"));
    heatCol->addWidget(Ui::label(tr("A day counts toward your streak when you reach your daily focus goal "
                                    "(Pomodoro + Deep Work)."), "caption"));
    heatCol->addSpacing(8);
    heatCol->addWidget(new HeatmapWidget(store), 1);
    root->addWidget(heat, 1);

    connect(m_store, &DataStore::changed, this, &StreakPage::refresh);
    refresh();
}

void StreakPage::refresh()
{
    const int minutes = m_store->focusMinutesOn(QDate::currentDate());
    const int goal = m_store->settings.dailyGoalMinutes;
    m_ring->setValue(double(minutes) / goal);
    m_ring->setText(QString("%1%").arg(qMin(999, minutes * 100 / goal)), tr("of goal"));

    if (minutes >= goal)
        m_goalText->setText(tr("%1 of %2 min. Goal reached, your streak is safe today!").arg(minutes).arg(goal));
    else
        m_goalText->setText(tr("%1 of %2 min. %3 min to go to keep your streak.")
                                .arg(minutes).arg(goal).arg(goal - minutes));

    auto days = [](int n) { return n == 1 ? QObject::tr("1 day") : QObject::tr("%1 days").arg(n); };
    m_current->setText(days(m_store->currentStreak()));
    m_best->setText(days(qMax(m_store->bestStreak(), m_store->currentStreak())));
}
