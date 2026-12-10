#include "StudyPage.h"

#include <QStackedWidget>
#include <QVBoxLayout>

#include "FlashcardsPage.h"
#include "PomodoroPage.h"
#include "SegmentedControl.h"
#include "StreakPage.h"
#include "Theme.h"
#include "UiHelpers.h"

StudyPage::StudyPage(DataStore* store, PomodoroTimer* timer, QWidget* parent) : QWidget(parent)
{
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(Theme::PagePadding, Theme::PagePadding, Theme::PagePadding, Theme::PagePadding);
    root->setSpacing(Theme::Gap);

    m_tabs = new SegmentedControl;
    m_tabs->addSegment(tr("Pomodoro"));
    m_tabs->addSegment(tr("Streak"));
    m_tabs->addSegment(tr("Flashcards"));

    root->addLayout(Ui::pageHeader(Ui::label(tr("Study"), "title"),
                                   Ui::label(tr("Focus with the candle, keep your streak, review your cards."),
                                             "subtitle"),
                                   m_tabs));

    auto* stack = new QStackedWidget;
    stack->addWidget(new PomodoroPage(store, timer));
    stack->addWidget(new StreakPage(store));
    stack->addWidget(new FlashcardsPage(store));
    root->addWidget(stack, 1);
    connect(m_tabs, &SegmentedControl::currentChanged, stack, &QStackedWidget::setCurrentIndex);
}

void StudyPage::showPomodoro()
{
    m_tabs->setCurrentIndex(0);
}
