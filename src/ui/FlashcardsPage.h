#pragma once

#include <QStringList>
#include <QWidget>

class DataStore;
class FlipCard;
class QLabel;
class QListWidget;
class QPushButton;
class QStackedWidget;
struct Deck;

// Study > Flashcards: deck library (create/rename/delete/import, edit cards)
// and a study mode with Hard / Good / Easy spaced repetition.
class FlashcardsPage : public QWidget {
    Q_OBJECT
public:
    explicit FlashcardsPage(DataStore* store, QWidget* parent = nullptr);

private:
    QWidget* buildLibrary();
    QWidget* buildStudy();
    void refreshLibrary();
    Deck* currentDeck();

    // Library actions.
    void newDeck();
    void renameDeck();
    void deleteDeck();
    void importCards();
    void addCard();
    void editCard();
    void deleteCard();

    // Study mode.
    void startStudy();
    void showNextCard();
    void revealAnswer();
    void rate(int rating);   // 0 = Hard, 1 = Good, 2 = Easy
    void backToLibrary();

    DataStore* m_store;
    QStackedWidget* m_stack;
    QString m_deckId;

    // Library widgets.
    QListWidget* m_decks;
    QListWidget* m_cards;
    QLabel* m_deckTitle;
    QLabel* m_deckInfo;
    QPushButton* m_studyButton;
    QWidget* m_deckPanel;

    // Study widgets and session queue (card ids still to review today).
    QStringList m_queue;
    int m_reviewed = 0;
    QLabel* m_studyTitle;
    QLabel* m_studyProgress;
    FlipCard* m_card;
    QPushButton* m_showButton;
    QWidget* m_ratingRow;
    QPushButton* m_rateButtons[3];
    QPushButton* m_doneButton;
};
