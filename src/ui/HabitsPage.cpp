#include "HabitsPage.h"

#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLocale>
#include <QMessageBox>
#include <QProgressBar>
#include <QPushButton>
#include <QScrollArea>
#include <QStackedWidget>
#include <QVBoxLayout>

#include "DeepWorkView.h"
#include "Dialogs.h"
#include "SegmentedControl.h"
#include "Theme.h"
#include "UiHelpers.h"
#include "data/DataStore.h"

namespace {

QDate mondayOf(const QDate& d) { return d.addDays(1 - d.dayOfWeek()); }

} // namespace

HabitsPage::HabitsPage(DataStore* store, QWidget* parent) : QWidget(parent), m_store(store)
{
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(Theme::PagePadding, Theme::PagePadding, Theme::PagePadding, Theme::PagePadding);
    root->setSpacing(Theme::Gap);

    auto* tabs = new SegmentedControl;
    tabs->addSegment(tr("Habits"));
    tabs->addSegment(tr("Deep Work"));
    root->addLayout(Ui::pageHeader(Ui::label(tr("Habits & Deep Work"), "title"),
                                   Ui::label(tr("Small daily wins and focused, meaningful work."), "subtitle"),
                                   tabs));

    auto* stack = new QStackedWidget;
    stack->addWidget(buildHabitsView());
    stack->addWidget(new DeepWorkView(store));
    root->addWidget(stack, 1);
    connect(tabs, &SegmentedControl::currentChanged, stack, &QStackedWidget::setCurrentIndex);

    connect(m_store, &DataStore::changed, this, &HabitsPage::refreshHabits);
    refreshHabits();
}

QWidget* HabitsPage::buildHabitsView()
{
    QFrame* card = Ui::card();
    auto* col = new QVBoxLayout(card);
    col->setContentsMargins(Theme::CardPadding, Theme::CardPadding, Theme::CardPadding, Theme::CardPadding);
    col->setSpacing(14);

    auto* head = new QHBoxLayout;
    auto* titles = new QVBoxLayout;
    titles->setSpacing(2);
    titles->addWidget(Ui::label(tr("This week"), "section"));
    m_weekLabel = Ui::label(QString(), "muted");
    titles->addWidget(m_weekLabel);
    head->addLayout(titles);
    head->addStretch();
    QPushButton* add = Ui::button(tr("New habit"), "primary");
    add->setIcon(Ui::glyphIcon(Ui::Glyph::Add, Theme::OnAccent));
    connect(add, &QPushButton::clicked, this, &HabitsPage::addHabit);
    head->addWidget(add, 0, Qt::AlignTop);
    col->addLayout(head);
    col->addWidget(Ui::divider());

    auto* scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    auto* inner = new QWidget;
    auto* innerCol = new QVBoxLayout(inner);
    innerCol->setContentsMargins(0, 0, 8, 0);
    m_grid = new QGridLayout;
    m_grid->setHorizontalSpacing(10);
    m_grid->setVerticalSpacing(12);
    innerCol->addLayout(m_grid);
    innerCol->addStretch();
    scroll->setWidget(inner);
    col->addWidget(scroll, 1);
    return card;
}

void HabitsPage::refreshHabits()
{
    Ui::clearLayout(m_grid);
    const QDate today = QDate::currentDate();
    const QDate monday = mondayOf(today);
    const QLocale en(QLocale::English);
    m_weekLabel->setText(QString("%1 – %2").arg(en.toString(monday, "MMM d"),
                                                en.toString(monday.addDays(6), "MMM d")));

    // Header row: weekday + date; today highlighted.
    for (int d = 0; d < 7; ++d) {
        const QDate day = monday.addDays(d);
        QLabel* head = Ui::label(QString("%1\n%2").arg(en.dayName(d + 1, QLocale::ShortFormat)).arg(day.day()),
                                 day == today ? "timepill" : "caption");
        head->setAlignment(Qt::AlignCenter);
        m_grid->addWidget(head, 0, d + 1, Qt::AlignCenter);
    }
    m_grid->addWidget(Ui::label(tr("This week"), "caption"), 0, 8, Qt::AlignCenter);
    m_grid->setColumnStretch(0, 1);

    if (m_store->habits.isEmpty()) {
        m_grid->addWidget(Ui::label(tr("No habits yet. Add one, like \"Drink water\" or \"Read 20 minutes\"."),
                                    "muted"), 1, 0, 1, 10);
        return;
    }

    int row = 1;
    for (const Habit& h : m_store->habits) {
        auto* nameBox = new QWidget;
        auto* nameRow = new QHBoxLayout(nameBox);
        nameRow->setContentsMargins(0, 0, 0, 0);
        nameRow->addWidget(Ui::colorDot(h.color, 10));
        QLabel* name = Ui::label(h.emoji.isEmpty() ? h.name : h.emoji + "  " + h.name);
        name->setStyleSheet("font-size: 11pt;");
        nameRow->addWidget(name, 1);
        m_grid->addWidget(nameBox, row, 0);

        int done = 0;
        for (int d = 0; d < 7; ++d) {
            const QDate day = monday.addDays(d);
            auto* toggle = new Ui::CheckCircle(h.color);
            toggle->setEnabled(day <= today);   // future days can't be checked yet
            toggle->setChecked(h.isDone(day));
            toggle->setToolTip(en.toString(day, "dddd, MMM d"));
            done += h.isDone(day);
            const QString id = h.id;
            connect(toggle, &QAbstractButton::clicked, this,
                    [this, id, day] { m_store->toggleHabit(id, day); });
            m_grid->addWidget(toggle, row, d + 1, Qt::AlignCenter);
        }

        // Weekly completion: bar + percentage.
        auto* progressBox = new QWidget;
        progressBox->setFixedWidth(130);
        auto* progressRow = new QHBoxLayout(progressBox);
        progressRow->setContentsMargins(8, 0, 0, 0);
        auto* bar = new QProgressBar;
        bar->setRange(0, 7);
        bar->setValue(done);
        bar->setTextVisible(false);
        bar->setStyleSheet(QString("QProgressBar::chunk{background:%1;}").arg(h.color.name()));
        progressRow->addWidget(bar, 1);
        progressRow->addWidget(Ui::label(QString("%1%").arg(done * 100 / 7), "muted"));
        m_grid->addWidget(progressBox, row, 8);

        QPushButton* edit = Ui::iconButton(Ui::Glyph::Edit, tr("Edit habit"));
        QPushButton* remove = Ui::iconButton(Ui::Glyph::Delete, tr("Delete habit"));
        const QString id = h.id;
        connect(edit, &QPushButton::clicked, this, [this, id] { editHabit(id); });
        connect(remove, &QPushButton::clicked, this, [this, id] { deleteHabit(id); });
        m_grid->addWidget(edit, row, 9);
        m_grid->addWidget(remove, row, 10);
        ++row;
    }
}

void HabitsPage::addHabit()
{
    NameColorDialog dlg(tr("New habit"), QString(), Theme::Swatches[int(m_store->habits.size()) % Theme::Swatches.size()],
                        true, {}, this);
    if (dlg.exec() != QDialog::Accepted)
        return;
    m_store->habits.append({DataStore::newId(), dlg.name(), dlg.emoji(), dlg.color(), {}});
    m_store->commit();
}

void HabitsPage::editHabit(const QString& id)
{
    for (const Habit& h : m_store->habits) {
        if (h.id != id)
            continue;
        NameColorDialog dlg(tr("Edit habit"), h.name, h.color, true, h.emoji, this);
        if (dlg.exec() != QDialog::Accepted)
            return;
        for (Habit& target : m_store->habits) {   // look it up again after the dialog
            if (target.id == id) {
                target.name = dlg.name();
                target.emoji = dlg.emoji();
                target.color = dlg.color();
            }
        }
        m_store->commit();
        return;
    }
}

void HabitsPage::deleteHabit(const QString& id)
{
    for (const Habit& h : m_store->habits) {
        if (h.id != id)
            continue;
        if (QMessageBox::question(this, tr("Delete habit"),
                                  tr("Delete \"%1\" and its history?").arg(h.name)) == QMessageBox::Yes) {
            m_store->habits.removeIf([&id](const Habit& x) { return x.id == id; });
            m_store->commit();
        }
        return;
    }
}
