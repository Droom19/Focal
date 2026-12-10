#include "FlashcardsPage.h"

#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QShortcut>
#include <QSet>
#include <QStackedWidget>
#include <QVBoxLayout>

#include "Dialogs.h"
#include "FlipCard.h"
#include "ImportDialog.h"
#include "Theme.h"
#include "UiHelpers.h"
#include "data/DataStore.h"

namespace {

QVBoxLayout* paddedColumn(QWidget* card)
{
    auto* col = new QVBoxLayout(card);
    col->setContentsMargins(Theme::CardPadding, Theme::CardPadding, Theme::CardPadding, Theme::CardPadding);
    col->setSpacing(12);
    return col;
}

} // namespace

FlashcardsPage::FlashcardsPage(DataStore* store, QWidget* parent) : QWidget(parent), m_store(store)
{
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    m_stack = new QStackedWidget;
    m_stack->addWidget(buildLibrary());
    m_stack->addWidget(buildStudy());
    root->addWidget(m_stack);

    connect(m_store, &DataStore::changed, this, [this] {
        if (m_stack->currentIndex() == 0) {
            refreshLibrary();
            return;
        }
        // Studying while the data changed elsewhere (e.g. Reset to demo data).
        Deck* deck = currentDeck();
        if (!deck) {   // the deck is gone: back to the library
            backToLibrary();
            return;
        }
        const QString front = m_queue.isEmpty() ? QString() : m_queue.first();
        QSet<QString> existing;   // one pass over the deck, then fast lookups
        existing.reserve(deck->cards.size());
        for (const Flashcard& c : deck->cards)
            existing.insert(c.id);
        m_queue.removeIf([&existing](const QString& id) { return !existing.contains(id); });
        if (!front.isEmpty() && (m_queue.isEmpty() || m_queue.first() != front))
            showNextCard();   // the card on screen was deleted
    });
    if (!m_store->decks.isEmpty())
        m_deckId = m_store->decks.first().id;
    refreshLibrary();
}

// ------------------------------------------------------------------ library
QWidget* FlashcardsPage::buildLibrary()
{
    auto* page = new QWidget;
    auto* row = new QHBoxLayout(page);
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(Theme::Gap);

    // Deck list.
    QFrame* decksCard = Ui::card();
    decksCard->setFixedWidth(300);
    QVBoxLayout* left = paddedColumn(decksCard);
    auto* head = new QHBoxLayout;
    head->addWidget(Ui::label(tr("Decks"), "section"));
    head->addStretch();
    QPushButton* add = Ui::iconButton(Ui::Glyph::Add, tr("New deck"));
    head->addWidget(add);
    left->addLayout(head);
    m_decks = new QListWidget;
    left->addWidget(m_decks, 1);
    QPushButton* import = Ui::button(tr("Import cards..."), "secondary");
    import->setIcon(Ui::glyphIcon(Ui::Glyph::Import, Theme::TextOnDark));
    left->addWidget(import);
    auto* deckButtons = new QHBoxLayout;
    QPushButton* rename = Ui::button(tr("Rename"), "ghost");
    QPushButton* remove = Ui::button(tr("Delete"), "danger");
    deckButtons->addWidget(rename);
    deckButtons->addStretch();
    deckButtons->addWidget(remove);
    left->addLayout(deckButtons);
    row->addWidget(decksCard);

    // Selected deck: header, study button and card list.
    QFrame* deckCard = Ui::card();
    m_deckPanel = deckCard;
    QVBoxLayout* right = paddedColumn(deckCard);
    auto* titleRow = new QHBoxLayout;
    auto* titles = new QVBoxLayout;
    titles->setSpacing(2);
    m_deckTitle = Ui::label(QString(), "section");
    m_deckInfo = Ui::label(QString(), "muted");
    titles->addWidget(m_deckTitle);
    titles->addWidget(m_deckInfo);
    titleRow->addLayout(titles, 1);
    m_studyButton = Ui::button(tr("Study now"), "primary");
    m_studyButton->setIcon(Ui::glyphIcon(Ui::Glyph::Play, Theme::OnAccent));
    m_studyButton->setMinimumHeight(42);
    titleRow->addWidget(m_studyButton, 0, Qt::AlignTop);
    right->addLayout(titleRow);
    right->addWidget(Ui::divider());

    m_cards = new QListWidget;
    m_cards->setWordWrap(true);
    right->addWidget(m_cards, 1);
    auto* cardButtons = new QHBoxLayout;
    QPushButton* addCardButton = Ui::button(tr("Add card"));
    addCardButton->setIcon(Ui::glyphIcon(Ui::Glyph::Add, Theme::Text));
    QPushButton* editCardButton = Ui::button(tr("Edit"), "ghost");
    QPushButton* deleteCardButton = Ui::button(tr("Delete"), "danger");
    cardButtons->addWidget(addCardButton);
    cardButtons->addWidget(editCardButton);
    cardButtons->addStretch();
    cardButtons->addWidget(deleteCardButton);
    right->addLayout(cardButtons);
    row->addWidget(deckCard, 1);

    connect(add, &QPushButton::clicked, this, &FlashcardsPage::newDeck);
    connect(import, &QPushButton::clicked, this, &FlashcardsPage::importCards);
    connect(rename, &QPushButton::clicked, this, &FlashcardsPage::renameDeck);
    connect(remove, &QPushButton::clicked, this, &FlashcardsPage::deleteDeck);
    connect(m_studyButton, &QPushButton::clicked, this, &FlashcardsPage::startStudy);
    connect(addCardButton, &QPushButton::clicked, this, &FlashcardsPage::addCard);
    connect(editCardButton, &QPushButton::clicked, this, &FlashcardsPage::editCard);
    connect(deleteCardButton, &QPushButton::clicked, this, &FlashcardsPage::deleteCard);
    connect(m_cards, &QListWidget::itemDoubleClicked, this, &FlashcardsPage::editCard);
    connect(m_decks, &QListWidget::currentRowChanged, this, [this](int row) {
        if (row >= 0 && row < m_store->decks.size() && m_store->decks[row].id != m_deckId) {
            m_deckId = m_store->decks[row].id;
            refreshLibrary();
        }
    });
    return page;
}

Deck* FlashcardsPage::currentDeck()
{
    for (Deck& d : m_store->decks)
        if (d.id == m_deckId)
            return &d;
    return nullptr;
}

void FlashcardsPage::refreshLibrary()
{
    const QDate today = QDate::currentDate();
    if (!currentDeck() && !m_store->decks.isEmpty())
        m_deckId = m_store->decks.first().id;

    m_decks->blockSignals(true);
    m_decks->clear();
    for (const Deck& d : m_store->decks) {
        const int due = d.dueCount(today);
        auto* item = new QListWidgetItem(QString("%1\n%2 due  ·  %3 cards").arg(d.name).arg(due).arg(d.cards.size()));
        m_decks->addItem(item);
        if (d.id == m_deckId)
            m_decks->setCurrentItem(item);
    }
    m_decks->blockSignals(false);

    Deck* deck = currentDeck();
    m_deckPanel->setEnabled(deck != nullptr);
    m_cards->clear();
    if (!deck) {
        m_deckTitle->setText(tr("No decks yet"));
        m_deckInfo->setText(tr("Create a deck with + or import cards from a file."));
        m_studyButton->setEnabled(false);
        return;
    }
    const int due = deck->dueCount(today);
    m_deckTitle->setText(deck->name);
    m_deckInfo->setText(due == 0 ? tr("%1 cards  ·  nothing due today, nice!").arg(deck->cards.size())
                                 : tr("%1 cards  ·  %2 due today").arg(deck->cards.size()).arg(due));
    m_studyButton->setEnabled(due > 0);
    m_studyButton->setText(due > 0 ? tr("Study %1 cards").arg(due) : tr("All caught up"));

    for (const Flashcard& c : deck->cards) {
        QString when = c.isDue(today) ? tr("due today")
                                      : tr("next review %1").arg(QLocale(QLocale::English).toString(c.due, "MMM d"));
        auto* item = new QListWidgetItem(QString("%1\n%2   ·   %3").arg(c.question, c.answer, when));
        item->setToolTip(c.answer);
        m_cards->addItem(item);
    }
}

void FlashcardsPage::newDeck()
{
    bool ok = false;
    const QString name = QInputDialog::getText(this, tr("New deck"), tr("Deck name"), QLineEdit::Normal,
                                               QString(), &ok).trimmed();
    if (!ok || name.isEmpty())
        return;
    Deck deck;
    deck.id = DataStore::newId();
    deck.name = name;
    m_store->decks.append(deck);
    m_deckId = deck.id;
    m_store->commit();
}

void FlashcardsPage::renameDeck()
{
    Deck* deck = currentDeck();
    if (!deck)
        return;
    bool ok = false;
    const QString name = QInputDialog::getText(this, tr("Rename deck"), tr("Deck name"), QLineEdit::Normal,
                                               deck->name, &ok).trimmed();
    if (ok && !name.isEmpty()) {
        deck->name = name;
        m_store->commit();
    }
}

void FlashcardsPage::deleteDeck()
{
    Deck* deck = currentDeck();
    if (!deck)
        return;
    if (QMessageBox::question(this, tr("Delete deck"),
                              tr("Delete \"%1\" and its %2 cards? This cannot be undone.")
                                  .arg(deck->name).arg(deck->cards.size()))
        != QMessageBox::Yes)
        return;
    m_store->decks.removeIf([this](const Deck& d) { return d.id == m_deckId; });
    m_deckId.clear();
    m_store->commit();
}

void FlashcardsPage::importCards()
{
    ImportDialog dlg(m_store, m_deckId, this);
    const int decksBefore = int(m_store->decks.size());
    if (dlg.exec() == QDialog::Accepted && m_store->decks.size() > decksBefore) {
        m_deckId = m_store->decks.last().id;   // jump to the newly created deck
        refreshLibrary();
    }
}

void FlashcardsPage::addCard()
{
    Deck* deck = currentDeck();
    if (!deck)
        return;
    CardDialog dlg(tr("New card"), QString(), QString(), this);
    if (dlg.exec() != QDialog::Accepted || !(deck = currentDeck()))
        return;
    Flashcard card;
    card.id = DataStore::newId();
    card.question = dlg.question();
    card.answer = dlg.answer();
    deck->cards.append(card);
    m_store->commit();
}

void FlashcardsPage::editCard()
{
    Deck* deck = currentDeck();
    const int row = m_cards->currentRow();
    if (!deck || row < 0 || row >= deck->cards.size())
        return;
    // Copy what the dialog needs; the deck list may change while it is open.
    const QString cardId = deck->cards[row].id;
    CardDialog dlg(tr("Edit card"), deck->cards[row].question, deck->cards[row].answer, this);
    if (dlg.exec() != QDialog::Accepted || !(deck = currentDeck()))
        return;
    for (Flashcard& card : deck->cards) {
        if (card.id == cardId) {
            card.question = dlg.question();
            card.answer = dlg.answer();
            m_store->commit();
            return;
        }
    }
}

void FlashcardsPage::deleteCard()
{
    Deck* deck = currentDeck();
    const int row = m_cards->currentRow();
    if (!deck || row < 0 || row >= deck->cards.size())
        return;
    if (QMessageBox::question(this, tr("Delete card"), tr("Delete this card?")) == QMessageBox::Yes) {
        deck->cards.removeAt(row);
        m_store->commit();
    }
}

// ------------------------------------------------------------------ study mode
QWidget* FlashcardsPage::buildStudy()
{
    auto* page = new QWidget;
    auto* col = new QVBoxLayout(page);
    col->setContentsMargins(0, 0, 0, 0);
    col->setSpacing(16);

    auto* top = new QHBoxLayout;
    QPushButton* back = Ui::button(tr("Back to decks"), "ghost");
    back->setIcon(Ui::glyphIcon(Ui::Glyph::Back, Theme::PrimaryDark));
    m_studyTitle = Ui::label(QString(), "section");
    m_studyProgress = Ui::label(QString(), "pill");
    top->addWidget(back);
    top->addSpacing(8);
    top->addWidget(m_studyTitle);
    top->addStretch();
    top->addWidget(m_studyProgress);
    col->addLayout(top);

    m_card = new FlipCard;
    m_card->setMaximumWidth(720);
    col->addWidget(m_card, 1, Qt::AlignHCenter);
    m_card->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);

    m_showButton = Ui::button(tr("Show answer"), "primary");
    m_showButton->setMinimumSize(220, 46);
    col->addWidget(m_showButton, 0, Qt::AlignHCenter);

    m_ratingRow = new QWidget;
    auto* ratings = new QHBoxLayout(m_ratingRow);
    ratings->setContentsMargins(0, 0, 0, 0);
    ratings->setSpacing(12);
    ratings->addStretch();
    const char* kinds[] = {"hard", nullptr, "secondary"};
    for (int i = 0; i < 3; ++i) {
        m_rateButtons[i] = Ui::button(QString(), kinds[i]);
        m_rateButtons[i]->setMinimumSize(150, 56);
        ratings->addWidget(m_rateButtons[i]);
        connect(m_rateButtons[i], &QPushButton::clicked, this, [this, i] { rate(i); });
    }
    ratings->addStretch();
    col->addWidget(m_ratingRow);

    m_doneButton = Ui::button(tr("Back to decks"), "primary");
    m_doneButton->setMinimumSize(220, 46);
    col->addWidget(m_doneButton, 0, Qt::AlignHCenter);
    col->addWidget(Ui::label(tr("Shortcuts: Space shows the answer, 1 / 2 / 3 rate Hard / Good / Easy."),
                             "caption"), 0, Qt::AlignHCenter);

    connect(back, &QPushButton::clicked, this, &FlashcardsPage::backToLibrary);
    connect(m_doneButton, &QPushButton::clicked, this, &FlashcardsPage::backToLibrary);
    connect(m_showButton, &QPushButton::clicked, this, &FlashcardsPage::revealAnswer);
    connect(m_card, &FlipCard::answerShown, m_ratingRow, &QWidget::show);

    // Keyboard shortcuts only act while the study view is visible.
    auto shortcut = [page](const QKeySequence& key, auto slot) {
        auto* s = new QShortcut(key, page);
        s->setContext(Qt::WidgetWithChildrenShortcut);
        QObject::connect(s, &QShortcut::activated, page, slot);
    };
    shortcut(Qt::Key_Space, [this] { if (m_showButton->isVisible()) revealAnswer(); });
    for (int i = 0; i < 3; ++i)
        shortcut(QKeySequence(Qt::Key_1 + i), [this, i] { if (m_ratingRow->isVisible()) rate(i); });
    return page;
}

void FlashcardsPage::startStudy()
{
    Deck* deck = currentDeck();
    if (!deck)
        return;
    m_queue.clear();
    const QDate today = QDate::currentDate();
    for (const Flashcard& c : deck->cards)
        if (c.isDue(today))
            m_queue.append(c.id);
    m_reviewed = 0;
    m_studyTitle->setText(deck->name);
    m_stack->setCurrentIndex(1);
    m_stack->currentWidget()->setFocus();
    showNextCard();
}

void FlashcardsPage::showNextCard()
{
    Deck* deck = currentDeck();
    if (!deck || m_queue.isEmpty()) {
        m_card->showCard(tr("All done for today!"),
                         QString());
        m_studyProgress->setText(tr("%1 reviews").arg(m_reviewed));
        m_showButton->hide();
        m_ratingRow->hide();
        m_doneButton->show();
        return;
    }
    for (const Flashcard& c : deck->cards) {
        if (c.id == m_queue.first()) {
            m_card->showCard(c.question, c.answer);
            m_rateButtons[0]->setText(tr("Hard\n%1").arg(c.previewInterval(Rating::Hard)));
            m_rateButtons[1]->setText(tr("Good\n%1").arg(c.previewInterval(Rating::Good)));
            m_rateButtons[2]->setText(tr("Easy\n%1").arg(c.previewInterval(Rating::Easy)));
            break;
        }
    }
    m_studyProgress->setText(m_queue.size() == 1 ? tr("1 card left") : tr("%1 cards left").arg(m_queue.size()));
    m_showButton->show();
    m_ratingRow->hide();
    m_doneButton->hide();
}

void FlashcardsPage::revealAnswer()
{
    m_showButton->hide();
    m_card->flipToAnswer();   // rating buttons appear on FlipCard::answerShown
}

void FlashcardsPage::rate(int rating)
{
    Deck* deck = currentDeck();
    if (!deck || m_queue.isEmpty())
        return;
    const QString id = m_queue.takeFirst();
    for (Flashcard& c : deck->cards) {
        if (c.id == id) {
            c.review(Rating(rating), QDate::currentDate());
            if (c.isDue(QDate::currentDate()))
                m_queue.append(id);   // "Hard": comes back later in this session
            break;
        }
    }
    ++m_reviewed;
    // Finished every due card: one review bonus per day.
    if (m_queue.isEmpty() && m_store->rewards.lastReviewBonus != QDate::currentDate()) {
        m_store->rewards.lastReviewBonus = QDate::currentDate();
        m_store->addStars(StarsPerAction, tr("Flashcards reviewed"));
    }
    m_store->commit();
    showNextCard();
}

void FlashcardsPage::backToLibrary()
{
    m_stack->setCurrentIndex(0);
    refreshLibrary();
}
