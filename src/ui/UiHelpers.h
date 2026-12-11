#pragma once

#include <QAbstractButton>
#include <QColor>
#include <QIcon>
#include <QString>

class QFrame;
class QHBoxLayout;
class QLabel;
class QLayout;
class QPainter;
class QPushButton;
class QWidget;

// Small factory helpers so every screen shares the same building blocks.
namespace Ui {

// Glyphs from the "Segoe MDL2 Assets" font that ships with Windows 10/11.
namespace Glyph {
constexpr ushort Home = 0xE80F, Study = 0xE7BE, Habits = 0xE930, Calendar = 0xE787,
                 Settings = 0xE713, Add = 0xE710, Edit = 0xE70F, Delete = 0xE74D,
                 Play = 0xE768, Pause = 0xE769, Reset = 0xE72C, Skip = 0xE893,
                 Left = 0xE76B, Right = 0xE76C, Import = 0xE8B5, Repeat = 0xE8EE,
                 Clock = 0xE823, Stopwatch = 0xE916, Check = 0xE73E, Back = 0xE72B,
                 Copy = 0xE8C8, Star = 0xE734, Calculator = 0xE8EF, People = 0xE716;
}

QFrame* card(QWidget* parent = nullptr);                 // rounded panel with soft shadow
QFrame* divider(QWidget* parent = nullptr);              // 1 px separator line
QLabel* label(const QString& text, const char* role = nullptr, QWidget* parent = nullptr);
QPushButton* button(const QString& text, const char* kind = nullptr, QWidget* parent = nullptr);
QPushButton* iconButton(ushort glyph, const QString& tooltip, QWidget* parent = nullptr);
// Icon from a font glyph. By default it includes a small transparent gap on
// its right so it doesn't touch the button text; pass gap = false for
// icon-only buttons.
constexpr int IconGap = 8;
QIcon glyphIcon(ushort glyph, const QColor& color, int px = 16, bool gap = true);
QLabel* colorDot(const QColor& color, int size = 10);
QIcon dotIcon(const QColor& color, int px = 14);         // small round color icon (menus, combos)
QLabel* pill(const QString& text, const QColor& color);  // soft tinted tag, e.g. a category

// List row that highlights on hover and reports double-clicks. Right-clicks
// arrive through QWidget::customContextMenuRequested.
class ClickableRow : public QWidget {
    Q_OBJECT
public:
    explicit ClickableRow(QWidget* parent = nullptr);

signals:
    void doubleClicked();

protected:
    void mouseDoubleClickEvent(QMouseEvent* event) override;
};

// Round check button (habit days, task completion), painted in a given color.
class CheckCircle : public QAbstractButton {
public:
    explicit CheckCircle(const QColor& color, int size = 34, QWidget* parent = nullptr);

protected:
    void paintEvent(QPaintEvent* event) override;
    void enterEvent(QEnterEvent* event) override;
    void leaveEvent(QEvent* event) override;

private:
    QColor m_color;
};

// Page header like "Today" + subtitle, with an optional action on the right.
// The candle app icon on a rounded square of the given color.
void paintAppIcon(QPainter& p, const QRectF& rect, const QColor& background);
QPixmap appIcon(const QString& iconId, int px);   // icon chosen in the Rewards shop

QHBoxLayout* pageHeader(QLabel* title, QLabel* subtitle, QWidget* action = nullptr);

void clearLayout(QLayout* layout);   // deletes all items and child widgets
void setRole(QWidget* w, const char* role);   // changes role and refreshes style
QString greeting(const QString& name);        // "Good evening, Ale"
QString longDate(const QDate& date);          // "Thursday, December 10"
QString minutesText(int minutes);             // "1 h 15 min"

} // namespace Ui
