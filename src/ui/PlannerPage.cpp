#include "PlannerPage.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QLocale>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QScrollArea>
#include <QVBoxLayout>

#include "Dialogs.h"
#include "MonthGrid.h"
#include "Theme.h"
#include "UiHelpers.h"
#include "data/DataStore.h"

PlannerPage::PlannerPage(DataStore* store, QWidget* parent) : QWidget(parent), m_store(store)
{
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(Theme::PagePadding, Theme::PagePadding, Theme::PagePadding, Theme::PagePadding);
    root->setSpacing(Theme::Gap);

    QPushButton* newTask = Ui::button(tr("New task"), "primary");
    newTask->setIcon(Ui::glyphIcon(Ui::Glyph::Add, Theme::OnAccent));
    newTask->setMinimumHeight(42);
    root->addLayout(Ui::pageHeader(Ui::label(tr("Planner"), "title"),
                                   Ui::label(tr("Click a day to see its tasks. Double-click to add one."),
                                             "subtitle"),
                                   newTask));

    auto* body = new QHBoxLayout;
    body->setSpacing(Theme::Gap);

    // ---- Month card -------------------------------------------------------------
    QFrame* monthCard = Ui::card();
    auto* monthCol = new QVBoxLayout(monthCard);
    monthCol->setContentsMargins(Theme::CardPadding, Theme::CardPadding, Theme::CardPadding, Theme::CardPadding);
    monthCol->setSpacing(14);

    auto* toolbar = new QHBoxLayout;
    m_monthLabel = Ui::label(QString(), "section");
    m_monthLabel->setMinimumWidth(150);
    QPushButton* prev = Ui::iconButton(Ui::Glyph::Left, tr("Previous month"));
    QPushButton* next = Ui::iconButton(Ui::Glyph::Right, tr("Next month"));
    QPushButton* today = Ui::button(tr("Today"), "ghost");
    QPushButton* categories = Ui::button(tr("Categories"), "ghost");
    toolbar->addWidget(m_monthLabel);
    toolbar->addWidget(prev);
    toolbar->addWidget(next);
    toolbar->addWidget(today);
    toolbar->addStretch();
    toolbar->addWidget(categories);
    monthCol->addLayout(toolbar);

    m_grid = new MonthGrid(store);
    monthCol->addWidget(m_grid, 1);

    // Category legend + interaction hint under the grid.
    auto* footer = new QHBoxLayout;
    m_legend = new QHBoxLayout;
    m_legend->setSpacing(6);
    footer->addLayout(m_legend);
    footer->addStretch();
    footer->addWidget(Ui::label(tr("Double-click a task to edit it · right-click for more"), "caption"));
    monthCol->addLayout(footer);
    body->addWidget(monthCard, 1);

    // ---- Selected day card -----------------------------------------------------------
    QFrame* dayCard = Ui::card();
    dayCard->setMinimumWidth(230);
    dayCard->setMaximumWidth(360);
    auto* dayCol = new QVBoxLayout(dayCard);
    dayCol->setContentsMargins(Theme::CardPadding, Theme::CardPadding, Theme::CardPadding, Theme::CardPadding);
    dayCol->setSpacing(10);
    m_dayTitle = Ui::label(QString(), "section");
    m_dayTitle->setWordWrap(true);
    m_daySummary = Ui::label(QString(), "muted");
    dayCol->addWidget(m_dayTitle);
    dayCol->addWidget(m_daySummary);
    dayCol->addWidget(Ui::divider());
    auto* scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    auto* inner = new QWidget;
    m_dayTasks = new QVBoxLayout(inner);
    m_dayTasks->setContentsMargins(0, 0, 6, 0);
    m_dayTasks->setSpacing(2);
    scroll->setWidget(inner);
    dayCol->addWidget(scroll, 1);
    QPushButton* addHere = Ui::button(tr("Add task to this day"));
    addHere->setIcon(Ui::glyphIcon(Ui::Glyph::Add, Theme::Text));
    dayCol->addWidget(addHere);
    body->addWidget(dayCard);
    root->addLayout(body, 1);

    auto showMonth = [this](const QDate& month) {
        m_grid->setMonth(month);
        m_monthLabel->setText(QLocale(QLocale::English).toString(m_grid->month(), "MMMM yyyy"));
    };
    // Changing month also moves the selected day into it (same day number,
    // clamped to the month's length), so "New task" uses the visible month.
    auto moveMonth = [this](int months) {
        const QDate target = m_grid->month().addMonths(months);
        selectDate(QDate(target.year(), target.month(), qMin(m_selected.day(), target.daysInMonth())));
    };
    connect(prev, &QPushButton::clicked, this, [moveMonth] { moveMonth(-1); });
    connect(next, &QPushButton::clicked, this, [moveMonth] { moveMonth(1); });
    connect(today, &QPushButton::clicked, this, [this] { selectDate(QDate::currentDate()); });
    connect(categories, &QPushButton::clicked, this, [this] { CategoriesDialog(m_store, this).exec(); });
    connect(newTask, &QPushButton::clicked, this, [this] { addTask(m_selected); });
    connect(addHere, &QPushButton::clicked, this, [this] { addTask(m_selected); });
    // Clicking a gray day of the next/previous month selects it without flipping
    // the grid, so a double-click lands on the same day it started on.
    connect(m_grid, &MonthGrid::dateClicked, this, [this](const QDate& d) { selectDate(d, false); });
    connect(m_grid, &MonthGrid::dateDoubleClicked, this, [this](const QDate& d) { addTask(d); });
    connect(m_grid, &MonthGrid::taskDoubleClicked, this, &PlannerPage::editTask);
    connect(m_grid, &MonthGrid::taskMenuRequested, this, &PlannerPage::showTaskMenu);
    connect(m_store, &DataStore::changed, this, [this] { refreshDay(); refreshLegend(); });

    showMonth(QDate::currentDate());
    selectDate(QDate::currentDate());
    refreshLegend();
}

void PlannerPage::selectDate(const QDate& date, bool showItsMonth)
{
    m_selected = date;
    if (showItsMonth && (date.month() != m_grid->month().month() || date.year() != m_grid->month().year())) {
        m_grid->setMonth(date);
        m_monthLabel->setText(QLocale(QLocale::English).toString(m_grid->month(), "MMMM yyyy"));
    }
    m_grid->setSelectedDate(date);
    refreshDay();
}

void PlannerPage::refreshLegend()
{
    Ui::clearLayout(m_legend);
    for (const Category& c : m_store->categories) {
        m_legend->addWidget(Ui::colorDot(c.color, 9));
        m_legend->addWidget(Ui::label(c.name, "caption"));
        m_legend->addSpacing(6);
    }
}

void PlannerPage::refreshDay()
{
    const QDate day = m_selected;
    const bool isToday = day == QDate::currentDate();
    m_dayTitle->setText((isToday ? tr("Today · ") : QString()) + Ui::longDate(day));

    Ui::clearLayout(m_dayTasks);
    const QList<const PlannerTask*> tasks = m_store->tasksOn(day);
    int done = 0;
    for (const PlannerTask* t : tasks) {
        const bool isDone = t->isDoneOn(day);
        done += isDone;
        const Category cat = m_store->categoryById(t->categoryId);
        const QString id = t->id;

        auto* row = new Ui::ClickableRow;
        auto* layout = new QHBoxLayout(row);
        layout->setContentsMargins(4, 8, 0, 8);
        layout->setSpacing(10);
        connect(row, &Ui::ClickableRow::doubleClicked, this, [this, id] { editTask(id); });
        connect(row, &QWidget::customContextMenuRequested, this, [this, row, id, day](const QPoint& pos) {
            showTaskMenu(id, day, row->mapToGlobal(pos));
        });

        auto* check = new Ui::CheckCircle(cat.color, 28);
        check->setChecked(isDone);
        connect(check, &QAbstractButton::clicked, this,
                [this, id, day](bool checked) { setTaskDone(id, day, checked); });
        layout->addWidget(check, 0, Qt::AlignTop);

        auto* text = new QVBoxLayout;
        text->setSpacing(4);
        QLabel* title = Ui::label(t->title);
        title->setWordWrap(true);
        title->setStyleSheet(isDone ? QString("color:%1; text-decoration: line-through;").arg(Theme::TextMuted.name())
                                    : QString("font-weight:600;"));
        text->addWidget(title);

        QStringList meta;
        if (t->time.isValid())
            meta << t->time.toString("HH:mm");
        if (t->minutes > 0)
            meta << Ui::minutesText(t->minutes);
        if (t->repeat != Repeat::None)
            meta << t->repeatText();
        auto* metaRow = new QHBoxLayout;
        metaRow->setSpacing(8);
        if (!cat.id.isEmpty())
            metaRow->addWidget(Ui::pill(cat.name, cat.color));
        if (!meta.isEmpty()) {
            QLabel* info = Ui::label(meta.join("  ·  "), "caption");
            info->setWordWrap(true);
            metaRow->addWidget(info, 1);
        }
        metaRow->addStretch();
        text->addLayout(metaRow);
        layout->addLayout(text, 1);

        QPushButton* edit = Ui::iconButton(Ui::Glyph::Edit, tr("Edit task"));
        QPushButton* remove = Ui::iconButton(Ui::Glyph::Delete, tr("Delete task"));
        connect(edit, &QPushButton::clicked, this, [this, id] { editTask(id); });
        connect(remove, &QPushButton::clicked, this, [this, id] { deleteTask(id); });
        layout->addWidget(edit, 0, Qt::AlignTop);
        layout->addWidget(remove, 0, Qt::AlignTop);

        m_dayTasks->addWidget(row);
        m_dayTasks->addWidget(Ui::divider());
    }

    if (tasks.isEmpty()) {
        m_daySummary->setText(tr("Nothing planned."));
        QLabel* empty = Ui::label(tr("A free day! Use \"Add task\" or double-click a day in the calendar."),
                                  "muted");
        empty->setWordWrap(true);
        m_dayTasks->addWidget(empty);
    } else {
        m_daySummary->setText(tr("%1 of %2 done").arg(done).arg(tasks.size()));
    }
    m_dayTasks->addStretch();
}

void PlannerPage::addTask(const QDate& date, const QTime& time)
{
    PlannerTask t;
    t.id = DataStore::newId();
    t.date = date.isValid() ? date : QDate::currentDate();
    t.time = time;   // a valid time pre-checks "At a specific time"
    if (!m_store->categories.isEmpty())
        t.categoryId = m_store->categories.first().id;

    TaskDialog dlg(m_store, t, true, this);
    if (dlg.exec() != QDialog::Accepted)
        return;
    const PlannerTask created = dlg.task();
    m_store->tasks.append(created);
    m_store->commit();
    selectDate(created.date);
}

void PlannerPage::editTask(const QString& id)
{
    PlannerTask original;
    bool found = false;
    for (const PlannerTask& t : m_store->tasks) {
        if (t.id == id) {
            original = t;   // copy: the list may change while the dialog is open
            found = true;
        }
    }
    if (!found)
        return;

    TaskDialog dlg(m_store, original, false, this);
    if (dlg.exec() != QDialog::Accepted)
        return;
    if (dlg.deleteRequested()) {
        deleteTask(id);   // asks for confirmation
        return;
    }
    const PlannerTask edited = dlg.task();
    for (PlannerTask& target : m_store->tasks)   // look it up again after the dialog
        if (target.id == id)
            target = edited;
    m_store->commit();
}

void PlannerPage::duplicateTask(const QString& id)
{
    for (const PlannerTask& t : m_store->tasks) {
        if (t.id != id)
            continue;
        PlannerTask copy = t;
        copy.id = DataStore::newId();
        copy.completed.clear();
        TaskDialog dlg(m_store, copy, true, this);   // let the user adjust the copy first
        if (dlg.exec() == QDialog::Accepted) {
            m_store->tasks.append(dlg.task());
            m_store->commit();
        }
        return;
    }
}

void PlannerPage::setTaskDone(const QString& id, const QDate& day, bool done)
{
    m_store->setTaskDone(id, day, done);   // also awards / removes stars
}

void PlannerPage::showTaskMenu(const QString& id, const QDate& day, const QPoint& globalPos)
{
    bool found = false, done = false;
    for (const PlannerTask& t : m_store->tasks) {
        if (t.id == id) {
            found = true;
            done = t.isDoneOn(day);
        }
    }
    if (!found)
        return;

    QMenu menu(this);
    QAction* edit = menu.addAction(Ui::glyphIcon(Ui::Glyph::Edit, Theme::Text), tr("Edit..."));
    QAction* toggle = menu.addAction(Ui::glyphIcon(Ui::Glyph::Check, Theme::Text),
                                     done ? tr("Mark as not done") : tr("Mark as done"));
    QAction* duplicate = menu.addAction(Ui::glyphIcon(Ui::Glyph::Copy, Theme::Text), tr("Duplicate..."));
    menu.addSeparator();
    QAction* remove = menu.addAction(Ui::glyphIcon(Ui::Glyph::Delete, Theme::Danger), tr("Delete"));

    // Act only after the menu has closed; each action looks the task up by id.
    QAction* chosen = menu.exec(globalPos);
    if (chosen == edit)
        editTask(id);
    else if (chosen == toggle)
        setTaskDone(id, day, !done);
    else if (chosen == duplicate)
        duplicateTask(id);
    else if (chosen == remove)
        deleteTask(id);
}

void PlannerPage::deleteTask(const QString& id)
{
    for (const PlannerTask& t : m_store->tasks) {
        if (t.id != id)
            continue;
        const QString text = t.repeat == Repeat::None
            ? tr("Delete \"%1\"?").arg(t.title)
            : tr("\"%1\" repeats (%2). Deleting it removes every repetition.").arg(t.title, t.repeatText());
        if (QMessageBox::question(this, tr("Delete task"), text) == QMessageBox::Yes) {
            m_store->tasks.removeIf([&id](const PlannerTask& x) { return x.id == id; });
            m_store->commit();
        }
        return;
    }
}
