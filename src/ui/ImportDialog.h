#pragma once

#include <QPair>

#include "Dialogs.h"

class QComboBox;
class QLabel;
class QTableWidget;

// Imports cards from a .txt/.csv file ("question;answer" or tab separated,
// as exported by Quizlet) with a preview before anything is saved.
class ImportDialog : public FocalDialog {
    Q_OBJECT
public:
    ImportDialog(DataStore* store, const QString& preferredDeckId, QWidget* parent = nullptr);

    // Parses text into (question, answer) pairs. A null separator = detect it.
    static QList<QPair<QString, QString>> parse(const QString& text, QChar separator = QChar());
    static QChar detectSeparator(const QString& text);

private:
    void chooseFile();
    void refreshPreview();
    void doImport();

    DataStore* m_store;
    QString m_fileText;
    QChar m_detected = '\t';   // separator detected when the file was loaded
    QString m_fileBaseName;
    QList<QPair<QString, QString>> m_cards;
    QLabel* m_fileLabel;
    QComboBox* m_separator;
    QComboBox* m_deck;
    QTableWidget* m_preview;
    QLabel* m_count;
    QPushButton* m_importButton;
};
