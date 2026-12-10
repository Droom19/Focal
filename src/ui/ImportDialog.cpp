#include "ImportDialog.h"

#include <QComboBox>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QTableWidget>
#include <QTextStream>
#include <QVBoxLayout>

#include "Theme.h"
#include "UiHelpers.h"
#include "data/DataStore.h"

namespace {

QString unquote(QString s)
{
    s = s.trimmed();
    if (s.size() >= 2 && s.startsWith('"') && s.endsWith('"'))
        s = s.mid(1, s.size() - 2).replace("\"\"", "\"");
    return s;
}

// Position of the separator that ends the first field, or -1.
// Tab-separated lines (Quizlet) are plain: the first tab, quotes are literal.
// Otherwise CSV rules: only a field that STARTS with a quote is quoted, and
// separators inside it don't count ("Paris, France",Capital stays intact).
int separatorIndex(const QString& line, QChar separator)
{
    if (separator == '\t')
        return line.indexOf('\t');
    int i = 0;
    while (i < line.size() && line[i].isSpace() && line[i] != separator)
        ++i;
    if (i < line.size() && line[i] == '"') {   // quoted field: find its closing quote
        for (++i; i < line.size(); ++i) {
            if (line[i] == '"') {
                if (i + 1 < line.size() && line[i + 1] == '"')
                    ++i;   // "" is an escaped quote
                else
                    break;
            }
        }
    }
    return line.indexOf(separator, i);
}

} // namespace

ImportDialog::ImportDialog(DataStore* store, const QString& preferredDeckId, QWidget* parent)
    : FocalDialog(tr("Import cards"), parent), m_store(store)
{
    setMinimumSize(620, 520);
    QLabel* help = Ui::label(tr("Choose a .txt or .csv file with one card per line:  question;answer  "
                                "or question[Tab]answer (Quizlet's export format)."), "muted");
    help->setWordWrap(true);
    body()->addWidget(help);

    auto* fileRow = new QHBoxLayout;
    QPushButton* choose = Ui::button(tr("Choose file..."), "secondary");
    choose->setIcon(Ui::glyphIcon(Ui::Glyph::Import, Theme::TextOnDark));
    m_fileLabel = Ui::label(tr("No file selected"), "caption");
    fileRow->addWidget(choose);
    fileRow->addWidget(m_fileLabel, 1);
    body()->addLayout(fileRow);

    auto* options = new QHBoxLayout;
    m_separator = new QComboBox;
    m_separator->addItem(tr("Detect automatically"), QString());
    m_separator->addItem(tr("Semicolon  ;"), ";");
    m_separator->addItem(tr("Tab"), "\t");
    m_separator->addItem(tr("Comma  ,"), ",");
    m_deck = new QComboBox;
    for (const Deck& d : store->decks)
        m_deck->addItem(d.name, d.id);
    m_deck->addItem(tr("+ New deck (named after the file)"), QString());
    m_deck->setCurrentIndex(qMax(0, m_deck->findData(preferredDeckId)));
    auto* c1 = new QVBoxLayout;
    c1->addWidget(Ui::label(tr("Separator"), "muted"));
    c1->addWidget(m_separator);
    auto* c2 = new QVBoxLayout;
    c2->addWidget(Ui::label(tr("Add to deck"), "muted"));
    c2->addWidget(m_deck);
    options->addLayout(c1, 1);
    options->addSpacing(12);
    options->addLayout(c2, 1);
    body()->addLayout(options);

    m_preview = new QTableWidget(0, 2);
    m_preview->setHorizontalHeaderLabels({tr("Question"), tr("Answer")});
    m_preview->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    m_preview->verticalHeader()->hide();
    m_preview->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_preview->setSelectionMode(QAbstractItemView::NoSelection);
    body()->addWidget(m_preview, 1);
    m_count = Ui::label(QString(), "caption");
    body()->addWidget(m_count);

    connect(choose, &QPushButton::clicked, this, &ImportDialog::chooseFile);
    connect(m_separator, &QComboBox::currentIndexChanged, this, &ImportDialog::refreshPreview);

    m_importButton = addButtons(tr("Import"));
    m_importButton->setEnabled(false);
    connect(m_importButton, &QPushButton::clicked, this, &ImportDialog::doImport);
}

namespace {

// Splits one line into (question, answer) at `separator`, or returns false
// if it isn't a clean two-field row.
bool splitRow(const QString& line, QChar separator, QPair<QString, QString>& row)
{
    const int at = separatorIndex(line, separator);
    if (at <= 0)
        return false;
    QString q = line.left(at).trimmed(), a = line.mid(at + 1).trimmed();
    if (separator != '\t') {
        // CSV: a quote may only wrap a whole field; anything else means this
        // separator cut through quoted text, so it's the wrong separator.
        auto wellQuoted = [](const QString& f) {
            if (!f.contains('"'))
                return true;
            // "..." with any interior quote doubled ("") is the only valid form.
            if (f.size() < 2 || !f.startsWith('"') || !f.endsWith('"'))
                return false;
            const QString inner = f.mid(1, f.size() - 2);
            return QString(inner).remove("\"\"").count('"') == 0;
        };
        if (!wellQuoted(q) || !wellQuoted(a))
            return false;
        // Exactly two fields: an unquoted answer can't contain another separator.
        if (!a.startsWith('"') && a.contains(separator))
            return false;
        q = unquote(q);
        a = unquote(a);
    }   // TSV (Quizlet): fields are literal, quotes included
    if (q.isEmpty() || a.isEmpty())
        return false;
    row = {q, a};
    return true;
}

} // namespace

QChar ImportDialog::detectSeparator(const QString& text)
{
    // The separator that cleanly splits the most lines wins (ties: tab, ; then ,).
    QChar best = '\t';
    int bestCount = -1;
    const QStringList lines = text.split('\n');
    for (QChar sep : {QChar('\t'), QChar(';'), QChar(',')}) {
        int count = 0;
        QPair<QString, QString> row;
        for (QString line : lines)
            count += splitRow(line.remove('\r'), sep, row);
        if (count > bestCount) {
            best = sep;
            bestCount = count;
        }
    }
    return best;
}

QList<QPair<QString, QString>> ImportDialog::parse(const QString& text, QChar separator)
{
    if (separator.isNull())
        separator = detectSeparator(text);   // decided once for the whole file
    QList<QPair<QString, QString>> cards;
    QPair<QString, QString> row;
    for (QString line : text.split('\n'))
        if (splitRow(line.remove('\r'), separator, row))
            cards.append(row);
    return cards;
}

void ImportDialog::chooseFile()
{
    const QString path = QFileDialog::getOpenFileName(this, tr("Import flashcards"), QString(),
                                                      tr("Text files (*.txt *.csv *.tsv);;All files (*)"));
    if (path.isEmpty())
        return;
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        QMessageBox::warning(this, windowTitle(), tr("Could not open that file."));
        return;
    }
    m_fileText = QTextStream(&file).readAll();
    m_detected = detectSeparator(m_fileText);
    m_fileBaseName = QFileInfo(path).completeBaseName();
    m_fileLabel->setText(QFileInfo(path).fileName());
    refreshPreview();
}

void ImportDialog::refreshPreview()
{
    const QString chosen = m_separator->currentData().toString();
    const QChar sep = chosen.isEmpty() ? m_detected : chosen.at(0);   // detected once per file
    m_cards = parse(m_fileText, sep);
    const QString sepName = sep == '\t' ? tr("tab") : sep == ';' ? tr("semicolon") : tr("comma");

    m_preview->setRowCount(int(m_cards.size()));
    for (int i = 0; i < m_cards.size(); ++i) {
        m_preview->setItem(i, 0, new QTableWidgetItem(m_cards[i].first));
        m_preview->setItem(i, 1, new QTableWidgetItem(m_cards[i].second));
    }
    if (m_fileText.isEmpty())
        m_count->clear();
    else if (m_cards.isEmpty())
        m_count->setText(tr("No cards found. Check the separator."));
    else
        m_count->setText(tr("%1 cards ready to import (separator: %2)").arg(m_cards.size()).arg(sepName));
    m_importButton->setEnabled(!m_cards.isEmpty());
    m_importButton->setText(m_cards.isEmpty() ? tr("Import") : tr("Import %1 cards").arg(m_cards.size()));
}

void ImportDialog::doImport()
{
    const QList<Deck> decksBefore = m_store->decks;   // to undo if saving fails
    const bool wasUnsaved = m_store->hasUnsavedChanges();
    QString deckId = m_deck->currentData().toString();
    if (deckId.isEmpty()) {
        Deck deck;
        deck.id = DataStore::newId();
        deck.name = m_fileBaseName.isEmpty() ? tr("Imported deck") : m_fileBaseName;
        m_store->decks.append(deck);
        deckId = deck.id;
    }
    for (Deck& deck : m_store->decks) {
        if (deck.id != deckId)
            continue;
        for (const auto& pair : m_cards) {
            Flashcard card;
            card.id = DataStore::newId();
            card.question = pair.first;
            card.answer = pair.second;
            deck.cards.append(card);
        }
    }
    if (!m_store->save()) {   // not saved: undo, keep the dialog open to retry
        m_store->decks = decksBefore;
        m_store->restoreUnsavedState(wasUnsaved);
        return;
    }
    emit m_store->changed();
    accept();
}
