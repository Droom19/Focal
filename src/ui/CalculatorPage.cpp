#include "CalculatorPage.h"

#include <QClipboard>
#include <QGridLayout>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>

#include "SegmentedControl.h"
#include "Theme.h"
#include "UiHelpers.h"
#include "models/Calculator.h"

namespace {

struct Entry {
    QString expression;
    QString result;
};

// Kept for the whole run, so it survives the window being rebuilt.
QList<Entry>& history()
{
    static QList<Entry> entries;
    return entries;
}

double& lastAnswer()
{
    static double ans = 0.0;
    return ans;
}

constexpr int MaxHistory = 50;

} // namespace

CalculatorPage::CalculatorPage(QWidget* parent) : QWidget(parent)
{
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(Theme::PagePadding, Theme::PagePadding, Theme::PagePadding, Theme::PagePadding);
    root->setSpacing(Theme::Gap);

    m_angle = new SegmentedControl;
    m_angle->addSegment(tr("Degrees"));
    m_angle->addSegment(tr("Radians"));
    m_angle->setCurrentIndex(0);
    m_angle->setToolTip(tr("Angle unit for sin, cos, tan and their inverses"));
    connect(m_angle, &SegmentedControl::currentChanged, this, &CalculatorPage::updatePreview);
    root->addLayout(Ui::pageHeader(
        Ui::label(tr("Calculator"), "title"),
        Ui::label(tr("Type an expression or use the keypad. Enter shows the result."), "subtitle"),
        m_angle));

    auto* body = new QHBoxLayout;
    body->setSpacing(Theme::Gap);

    // ---- Display + keypad ----------------------------------------------------------
    QFrame* calc = Ui::card();
    calc->setMinimumWidth(420);
    auto* col = new QVBoxLayout(calc);
    col->setContentsMargins(Theme::CardPadding, Theme::CardPadding, Theme::CardPadding, Theme::CardPadding);
    col->setSpacing(10);

    m_input = new QLineEdit;
    m_input->setObjectName("CalcInput");
    m_input->setPlaceholderText("0");
    m_input->setAlignment(Qt::AlignRight);
    m_input->setMinimumHeight(56);
    m_input->setStyleSheet("font-size:20pt;");
    m_input->setClearButtonEnabled(false);
    connect(m_input, &QLineEdit::textChanged, this, &CalculatorPage::updatePreview);
    connect(m_input, &QLineEdit::returnPressed, this, &CalculatorPage::evaluate);
    col->addWidget(m_input);

    m_preview = Ui::label(QString(), "muted");
    m_preview->setAlignment(Qt::AlignRight);
    m_preview->setMinimumHeight(24);
    m_preview->setTextInteractionFlags(Qt::TextSelectableByMouse);
    col->addWidget(m_preview);

    // Label shown on the key, text inserted (empty = special action).
    struct Key { QString label, insert, kind, tip; };
    const QList<QList<Key>> rows = {
        {{"sin", "sin(", "", ""}, {"cos", "cos(", "", ""}, {"tan", "tan(", "", ""},
         {"ln", "ln(", "", tr("Natural logarithm")}, {"log", "log(", "", tr("log(x) base 10, log(b, x) base b")}},
        {{"sin⁻¹", "asin(", "", ""}, {"cos⁻¹", "acos(", "", ""}, {"tan⁻¹", "atan(", "", ""},
         {"√", "sqrt(", "op", tr("Square root")}, {"xʸ", "^", "", tr("Power")}},
        {{"ⁿ√", "root(", "", tr("root(n, x): nth root")}, {"³√", "cbrt(", "", tr("Cube root")},
         {"|x|", "abs(", "", tr("Absolute value")}, {"x!", "!", "", tr("Factorial")}, {",", ",", "", ""}},
        {{"(", "(", "", ""}, {")", ")", "", ""}, {"%", "%", "", tr("Percent")},
         {"π", "pi", "", ""}, {"e", "e", "", tr("Euler's number")}},
        {{"7", "7", "num", ""}, {"8", "8", "num", ""}, {"9", "9", "num", ""},
         {"÷", "/", "op", ""}, {"⌫", "", "", tr("Backspace")}},
        {{"4", "4", "num", ""}, {"5", "5", "num", ""}, {"6", "6", "num", ""},
         {"×", "*", "op", ""}, {"AC", "", "", tr("Clear")}},
        {{"1", "1", "num", ""}, {"2", "2", "num", ""}, {"3", "3", "num", ""},
         {"−", "-", "op", ""}, {"Ans", "ans", "", tr("Last result")}},
        {{"0", "0", "num", ""}, {".", ".", "num", ""}, {"EXP", "E", "", tr("Scientific notation, e.g. 1.5E3")},
         {"+", "+", "op", ""}, {"=", "", "primary", tr("Result (Enter)")}},
    };
    auto* grid = new QGridLayout;
    grid->setSpacing(8);
    for (int r = 0; r < rows.size(); ++r) {
        for (int c = 0; c < rows[r].size(); ++c) {
            const Key& k = rows[r][c];
            QPushButton* b = Ui::button(k.label, k.kind == "primary" ? "primary" : nullptr);
            b->setMinimumHeight(44);
            b->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
            b->setFocusPolicy(Qt::NoFocus);   // typing keeps going to the expression
            if (!k.tip.isEmpty())
                b->setToolTip(k.tip);
            if (k.kind == "num")   // digits: light slate, between functions and operators
                b->setStyleSheet(QString("QPushButton { background:%1; color:%2; border:none; font-size:14pt;"
                                         " font-weight:700; border-radius:%3px; }"
                                         "QPushButton:hover { background:%4; }"
                                         "QPushButton:pressed { background:%5; color:%6; }")
                                     .arg(Theme::PrimarySoft.name(), Theme::PrimaryDeep.name())
                                     .arg(Theme::RadiusControl)
                                     .arg(Theme::PrimarySoft.darker(108).name(), Theme::Primary.name(),
                                          Theme::TextOnDark.name()));
            else if (k.kind == "op")   // main operations stand out: filled slate keys
                b->setStyleSheet(QString("QPushButton { background:%1; color:%2; border:none; font-size:15pt;"
                                         " font-weight:600; border-radius:%3px; }"
                                         "QPushButton:hover { background:%4; }"
                                         "QPushButton:pressed { background:%5; }")
                                     .arg(Theme::Primary.name(), Theme::TextOnDark.name())
                                     .arg(Theme::RadiusControl)
                                     .arg(Theme::PrimaryDark.name(), Theme::PrimaryDeep.name()));
            else if (k.kind == "primary")
                b->setStyleSheet("font-size:16pt; font-weight:700;");
            if (k.label == "⌫")
                connect(b, &QPushButton::clicked, this, [this] { m_input->backspace(); m_input->setFocus(); });
            else if (k.label == "AC")
                connect(b, &QPushButton::clicked, this, [this] { m_input->clear(); m_input->setFocus(); });
            else if (k.label == "=")
                connect(b, &QPushButton::clicked, this, &CalculatorPage::evaluate);
            else
                connect(b, &QPushButton::clicked, this, [this, text = k.insert] { insert(text); });
            grid->addWidget(b, r, c);
        }
    }
    col->addLayout(grid, 1);
    body->addWidget(calc, 3);

    // ---- History ---------------------------------------------------------------------
    QFrame* side = Ui::card();
    side->setMinimumWidth(260);
    side->setMaximumWidth(380);
    auto* sideCol = new QVBoxLayout(side);
    sideCol->setContentsMargins(Theme::CardPadding, Theme::CardPadding, Theme::CardPadding, Theme::CardPadding);
    sideCol->setSpacing(10);
    auto* sideHead = new QHBoxLayout;
    sideHead->addWidget(Ui::label(tr("History"), "section"), 1);
    QPushButton* copy = Ui::iconButton(Ui::Glyph::Copy, tr("Copy the last result"));
    connect(copy, &QPushButton::clicked, this, [] {
        if (!history().isEmpty())
            QGuiApplication::clipboard()->setText(history().last().result);
    });
    QPushButton* clear = Ui::iconButton(Ui::Glyph::Delete, tr("Clear history"));
    connect(clear, &QPushButton::clicked, this, [this] { history().clear(); refreshHistory(); });
    sideHead->addWidget(copy);
    sideHead->addWidget(clear);
    sideCol->addLayout(sideHead);
    sideCol->addWidget(Ui::divider());
    m_history = new QVBoxLayout;
    m_history->setSpacing(4);
    sideCol->addLayout(m_history);
    sideCol->addStretch();
    body->addWidget(side, 2);

    root->addLayout(body, 1);
    refreshHistory();
}

void CalculatorPage::focusInput()
{
    m_input->setFocus();
}

void CalculatorPage::insert(const QString& text)
{
    m_input->insert(text);
    m_input->setFocus();
}

void CalculatorPage::updatePreview()
{
    const QString expr = m_input->text().trimmed();
    m_preview->setStyleSheet(QString());
    if (expr.isEmpty()) {
        m_preview->clear();
        return;
    }
    const auto mode = m_angle->currentIndex() == 0 ? AngleMode::Degrees : AngleMode::Radians;
    const CalcResult r = Calculator::evaluate(expr, mode, lastAnswer());
    // While typing, half-written input isn't an error yet: just no preview.
    m_preview->setText(r.ok ? "= " + Calculator::format(r.value) : QString());
}

void CalculatorPage::evaluate()
{
    const QString expr = m_input->text().trimmed();
    if (expr.isEmpty())
        return;
    const auto mode = m_angle->currentIndex() == 0 ? AngleMode::Degrees : AngleMode::Radians;
    const CalcResult r = Calculator::evaluate(expr, mode, lastAnswer());
    if (!r.ok) {
        m_preview->setText(r.error);
        m_preview->setStyleSheet(QString("color:%1; font-weight:600;").arg(Theme::Danger.name()));
        m_input->setFocus();
        return;
    }
    const QString result = Calculator::format(r.value);
    lastAnswer() = r.value;
    history().append({expr, result});
    while (history().size() > MaxHistory)
        history().removeFirst();
    refreshHistory();
    m_input->setText(result);   // keep calculating from the result (AC starts over)
    m_input->end(false);        // no selection: an operator key must not replace it
    m_preview->setText(tr("Saved as Ans"));
    m_input->setFocus();
}

void CalculatorPage::refreshHistory()
{
    Ui::clearLayout(m_history);
    if (history().isEmpty()) {
        m_history->addWidget(Ui::label(tr("Your results will appear here."), "caption"));
        return;
    }
    // Newest first; double-click a line to reuse its expression.
    for (int i = history().size() - 1; i >= 0; --i) {
        const Entry e = history()[i];
        auto* row = new Ui::ClickableRow;
        row->setToolTip(tr("Double-click to use this expression again"));
        auto* line = new QVBoxLayout(row);
        line->setContentsMargins(6, 6, 6, 6);
        line->setSpacing(0);
        QLabel* expr = Ui::label(e.expression, "caption");
        expr->setWordWrap(true);
        expr->setAlignment(Qt::AlignRight);
        QLabel* result = Ui::label("= " + e.result);
        result->setAlignment(Qt::AlignRight);
        result->setStyleSheet("font-size:13pt; font-weight:600;");
        line->addWidget(expr);
        line->addWidget(result);
        connect(row, &Ui::ClickableRow::doubleClicked, this, [this, e] {
            m_input->setText(e.expression);
            m_input->setFocus();
        });
        m_history->addWidget(row);
    }
}
