#include "DeepWorkView.h"

#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QLocale>
#include <QMessageBox>
#include <QPushButton>
#include <QScrollArea>
#include <QStackedWidget>
#include <QVBoxLayout>

#include "Dialogs.h"
#include "Theme.h"
#include "UiHelpers.h"
#include "data/DataStore.h"

namespace {

QVBoxLayout* padded(QWidget* w)
{
    auto* col = new QVBoxLayout(w);
    col->setContentsMargins(Theme::CardPadding, Theme::CardPadding, Theme::CardPadding, Theme::CardPadding);
    col->setSpacing(10);
    return col;
}

QString stars(int rating)
{
    return QString(rating, QChar(0x2605)) + QString(5 - rating, QChar(0x2606));
}

} // namespace

DeepWorkView::DeepWorkView(DataStore* store, QWidget* parent) : QWidget(parent), m_store(store)
{
    auto* root = new QHBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(Theme::Gap);

    // ---- Left column: timer card + weekly stats -------------------------------
    auto* left = new QVBoxLayout;
    left->setSpacing(Theme::Gap);

    QFrame* timerCard = Ui::card();
    timerCard->setProperty("card", "dark");
    QVBoxLayout* timerCol = padded(timerCard);
    m_state = new QStackedWidget;

    auto* idle = new QWidget;
    auto* idleCol = new QVBoxLayout(idle);
    idleCol->setContentsMargins(0, 0, 0, 0);
    idleCol->setSpacing(10);
    QLabel* idleTitle = Ui::label(tr("Deep work"), "section");
    idleTitle->setStyleSheet(QString("color:%1;").arg(Theme::TextOnDark.name()));
    QLabel* idleText = Ui::label(tr("Silence notifications, pick one meaningful task and work on it "
                                    "without switching. The timer runs until you finish."), "onDark");
    idleText->setWordWrap(true);
    QPushButton* startButton = Ui::button(tr("Start deep work"), "primary");
    startButton->setIcon(Ui::glyphIcon(Ui::Glyph::Play, Theme::OnAccent));
    startButton->setMinimumHeight(44);
    idleCol->addWidget(idleTitle);
    idleCol->addWidget(idleText);
    idleCol->addStretch();
    idleCol->addWidget(startButton);
    m_state->addWidget(idle);

    auto* running = new QWidget;
    auto* runCol = new QVBoxLayout(running);
    runCol->setContentsMargins(0, 0, 0, 0);
    runCol->setSpacing(6);
    QLabel* now = Ui::label(tr("WORKING ON"), "caption");
    now->setStyleSheet(QString("color:%1;").arg(Theme::mix(Theme::TextOnDark, Theme::PrimaryDeep, 0.3).name()));
    m_runningIntention = Ui::label(QString(), "section");
    m_runningIntention->setStyleSheet(QString("color:%1;").arg(Theme::TextOnDark.name()));
    m_runningIntention->setWordWrap(true);
    m_elapsed = Ui::label("00:00:00", "timer");
    m_elapsed->setStyleSheet(QString("color:%1;").arg(Theme::TextOnDark.name()));
    auto* runButtons = new QHBoxLayout;
    QPushButton* cancelButton = Ui::button(tr("Discard"), "ghost");
    cancelButton->setStyleSheet(QString("color:%1;").arg(Theme::mix(Theme::TextOnDark, Theme::PrimaryDeep, 0.3).name()));
    QPushButton* finishButton = Ui::button(tr("Finish session"), "primary");
    finishButton->setMinimumHeight(44);
    runButtons->addWidget(cancelButton);
    runButtons->addStretch();
    runButtons->addWidget(finishButton);
    runCol->addWidget(now);
    runCol->addWidget(m_runningIntention);
    runCol->addWidget(m_elapsed);
    runCol->addStretch();
    runCol->addLayout(runButtons);
    m_state->addWidget(running);

    timerCol->addWidget(m_state);
    timerCard->setMinimumHeight(260);
    left->addWidget(timerCard);

    QFrame* statsCard = Ui::card();
    QVBoxLayout* statsCol = padded(statsCard);
    statsCol->addWidget(Ui::label(tr("This week"), "section"));
    auto* statsRow = new QHBoxLayout;
    auto stat = [statsRow](const QString& caption, QLabel*& value) {
        auto* c = new QVBoxLayout;
        value = Ui::label(QString(), "big");
        c->addWidget(value);
        c->addWidget(Ui::label(caption, "caption"));
        statsRow->addLayout(c, 1);
    };
    stat(tr("sessions"), m_weekSessions);
    stat(tr("focused"), m_weekTime);
    stat(tr("avg. rating"), m_weekRating);
    statsCol->addLayout(statsRow);
    left->addWidget(statsCard);
    left->addStretch();
    root->addLayout(left, 2);

    // ---- Right column: history ------------------------------------------------------
    QFrame* historyCard = Ui::card();
    QVBoxLayout* historyCol = padded(historyCard);
    historyCol->addWidget(Ui::label(tr("Recent sessions"), "section"));
    historyCol->addWidget(Ui::divider());
    auto* scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    auto* inner = new QWidget;
    m_history = new QVBoxLayout(inner);
    m_history->setContentsMargins(0, 0, 8, 0);
    m_history->setSpacing(4);
    scroll->setWidget(inner);
    historyCol->addWidget(scroll, 1);
    root->addWidget(historyCard, 3);

    m_clock.setInterval(1000);
    connect(&m_clock, &QTimer::timeout, this, &DeepWorkView::updateClock);
    connect(startButton, &QPushButton::clicked, this, &DeepWorkView::start);
    connect(finishButton, &QPushButton::clicked, this, &DeepWorkView::finish);
    connect(cancelButton, &QPushButton::clicked, this, &DeepWorkView::cancel);
    connect(m_store, &DataStore::changed, this, &DeepWorkView::refresh);
    refresh();
    if (m_store->activeDeepWork)   // a session was running before the window was rebuilt
        showRunning();
}

void DeepWorkView::start()
{
    bool ok = false;
    const QString intention = QInputDialog::getText(this, tr("Start deep work"),
                                                    tr("What will you work on?"), QLineEdit::Normal,
                                                    QString(), &ok).trimmed();
    if (!ok)
        return;
    DataStore::ActiveDeepWork session;
    session.start = QDateTime::currentDateTime();
    session.elapsed.start();
    session.intention = intention.isEmpty() ? tr("Deep work") : intention;
    m_store->activeDeepWork = session;
    showRunning();
}

void DeepWorkView::showRunning()
{
    m_runningIntention->setText(m_store->activeDeepWork->intention);
    updateClock();
    m_state->setCurrentIndex(1);
    m_clock.start();
}

void DeepWorkView::updateClock()
{
    if (!m_store->activeDeepWork)
        return;
    const qint64 secs = m_store->activeDeepWork->elapsed.elapsed() / 1000;
    m_elapsed->setText(QString("%1:%2:%3")
                           .arg(secs / 3600, 2, 10, QChar('0'))
                           .arg(secs / 60 % 60, 2, 10, QChar('0'))
                           .arg(secs % 60, 2, 10, QChar('0')));
}

void DeepWorkView::finish()
{
    if (!m_store->activeDeepWork)
        return;
    const DataStore::ActiveDeepWork session = *m_store->activeDeepWork;
    const int minutes = qMax(1, int(session.elapsed.elapsed() / 60000));
    RatingDialog dlg(session.intention, minutes, this);
    if (dlg.exec() != QDialog::Accepted)
        return;   // keep the timer running; the user can finish again
    m_clock.stop();
    m_store->activeDeepWork.reset();
    m_store->deepWork.append({session.start, minutes, session.intention, dlg.rating(), dlg.note()});
    m_store->addStars(StarsPerAction, tr("Deep work session saved"));
    m_state->setCurrentIndex(0);
    m_store->commit();
}

void DeepWorkView::cancel()
{
    if (QMessageBox::question(this, tr("Discard session"),
                              tr("Stop the timer without saving this session?")) != QMessageBox::Yes)
        return;
    m_clock.stop();
    m_store->activeDeepWork.reset();
    m_state->setCurrentIndex(0);
}

void DeepWorkView::refresh()
{
    // The session was cleared elsewhere (Erase / Reset to demo): back to idle.
    if (!m_store->activeDeepWork && m_state->currentIndex() == 1) {
        m_clock.stop();
        m_state->setCurrentIndex(0);
    }

    const QDate today = QDate::currentDate();
    const QDate monday = today.addDays(1 - today.dayOfWeek());
    int count = 0, minutes = 0, ratingSum = 0;
    for (const DeepWorkSession& s : m_store->deepWork) {
        if (s.start.date() >= monday) {
            ++count;
            minutes += s.minutes;
            ratingSum += s.rating;
        }
    }
    m_weekSessions->setText(QString::number(count));
    m_weekTime->setText(Ui::minutesText(minutes));
    m_weekRating->setText(count ? QString::number(double(ratingSum) / count, 'f', 1) : "–");

    Ui::clearLayout(m_history);
    QList<DeepWorkSession> sorted = m_store->deepWork;
    std::sort(sorted.begin(), sorted.end(),
              [](const DeepWorkSession& a, const DeepWorkSession& b) { return a.start > b.start; });
    const QLocale en(QLocale::English);
    for (int i = 0; i < qMin(30, int(sorted.size())); ++i) {
        const DeepWorkSession& s = sorted[i];
        auto* row = new QWidget;
        auto* layout = new QHBoxLayout(row);
        layout->setContentsMargins(0, 8, 0, 8);
        layout->setSpacing(14);

        QLabel* when = Ui::label(en.toString(s.start, "ddd d MMM\nHH:mm"), "caption");
        when->setFixedWidth(80);
        layout->addWidget(when);

        auto* text = new QVBoxLayout;
        text->setSpacing(2);
        QLabel* title = Ui::label(s.intention);
        title->setStyleSheet("font-weight:600;");
        text->addWidget(title);
        if (!s.note.isEmpty()) {
            QLabel* note = Ui::label(s.note, "muted");
            note->setWordWrap(true);
            text->addWidget(note);
        }
        layout->addLayout(text, 1);

        auto* right = new QVBoxLayout;
        right->setSpacing(2);
        QLabel* rating = Ui::label(stars(s.rating));
        rating->setStyleSheet(QString("color:%1; font-size:12pt;").arg(Theme::Accent.name()));
        rating->setAlignment(Qt::AlignRight);
        QLabel* duration = Ui::label(Ui::minutesText(s.minutes), "pill");
        right->addWidget(rating);
        right->addWidget(duration, 0, Qt::AlignRight);
        layout->addLayout(right);

        m_history->addWidget(row);
        m_history->addWidget(Ui::divider());
    }
    if (sorted.isEmpty())
        m_history->addWidget(Ui::label(tr("Your finished sessions will appear here."), "muted"));
    m_history->addStretch();
}
