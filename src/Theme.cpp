#include "Theme.h"

#include <QMap>

namespace Theme {

QColor mix(const QColor& a, const QColor& b, double t)
{
    auto lerp = [t](int x, int y) { return int(x + (y - x) * t); };
    return QColor(lerp(a.red(), b.red()), lerp(a.green(), b.green()),
                  lerp(a.blue(), b.blue()), lerp(a.alpha(), b.alpha()));
}

const QList<Palette>& palettes()
{
    // Moderate saturation only, so every palette keeps the calm 60-30-10 feel.
    static const QList<Palette> list = {
        {"palette.sage",       QColor("#E9EFEC"), QColor("#F6F8F7"), QColor("#5B7A99"), QColor("#E0A040")},
        {"palette.lavender",   QColor("#ECEAF2"), QColor("#F7F6FA"), QColor("#77709A"), QColor("#D9A05B")},
        {"palette.forest",     QColor("#E5ECE6"), QColor("#F4F7F4"), QColor("#4F7A63"), QColor("#D8A24A")},
        {"palette.ocean",      QColor("#E6EEF1"), QColor("#F5F8FA"), QColor("#3F7A8C"), QColor("#E0956A")},
        {"palette.terracotta", QColor("#ECEBE9"), QColor("#F7F6F5"), QColor("#647C8C"), QColor("#CC7F57")},
    };
    return list;
}

namespace {

const Palette& paletteById(const QString& id)
{
    for (const Palette& candidate : palettes())
        if (candidate.id == id)
            return candidate;
    return palettes().first();
}

// Minimal mode: light base derived from the palette.
void applyLight(const Palette* p)
{
    Text = QColor("#2E3A40"); TextMuted = QColor("#6C7B82"); TextOnDark = QColor("#F6F8F7");
    OnAccent = QColor("#2E3A40"); Danger = QColor("#C4685C"); DangerSoft = QColor("#F1DCD8");
    Shadow = QColor(46, 58, 64, 22);

    if (p == &palettes().first()) {   // default palette: exact hand-picked values
        Background = QColor("#E9EFEC"); Surface = QColor("#F6F8F7"); SurfaceAlt = QColor("#E1E8E5");
        Input = QColor("#EEF3F1"); Divider = QColor("#DCE4E0");
        Primary = QColor("#5B7A99"); PrimaryDark = QColor("#435D78");
        PrimarySoft = QColor("#D5DFE8"); PrimaryDeep = QColor("#3E5468");
        Accent = QColor("#E0A040"); AccentHover = QColor("#D6943A"); AccentSoft = QColor("#F3E2C2");
        return;
    }
    Background = p->background;
    Surface = p->surface;
    SurfaceAlt = mix(p->background, p->primary, 0.07);
    Input = mix(p->background, p->surface, 0.5);
    Divider = mix(p->background, p->primary, 0.10);
    Primary = p->primary;
    PrimaryDark = p->primary.darker(135);
    PrimarySoft = mix(p->primary, p->surface, 0.75);
    PrimaryDeep = p->primary.darker(147);
    Accent = p->accent;
    AccentHover = p->accent.darker(107);
    AccentSoft = mix(p->accent, p->surface, 0.68);
}

// Groovy mode: deep night base, brighter "blurple" + coral accents.
void applyGroovy(const Palette* p)
{
    const bool isDefault = p == &palettes().first();
    const QColor primary = isDefault ? QColor("#8E86F0") : p->primary.lighter(160);
    const QColor accent = isDefault ? QColor("#F28AA6") : p->accent.lighter(112);

    Background = QColor("#191B26"); Surface = QColor("#232635"); SurfaceAlt = QColor("#2D3044");
    Input = QColor("#1E2130"); Divider = QColor("#343852");
    Primary = primary;
    PrimaryDark = primary.lighter(135);        // used for headings: light on dark
    PrimarySoft = mix(primary, Surface, 0.72);
    PrimaryDeep = mix(primary, Background, 0.68);
    Accent = accent;
    AccentHover = accent.lighter(110);
    AccentSoft = mix(accent, Surface, 0.7);

    Text = QColor("#ECEBF4"); TextMuted = QColor("#9C9BB3"); TextOnDark = QColor("#F7F6FF");
    OnAccent = QColor("#1B1626"); Danger = QColor("#E8837A"); DangerSoft = mix(QColor("#E8837A"), Surface, 0.75);
    Shadow = QColor(0, 0, 0, 90);
}

} // namespace

void applyMode(bool groovy, const QString& paletteId)
{
    Groovy = groovy;
    groovy ? applyGroovy(&paletteById(paletteId)) : applyLight(&paletteById(paletteId));
}

QColor iconColor(const QString& iconId)
{
    if (iconId == "icon.midnight") return QColor("#33415C");
    if (iconId == "icon.sage")     return QColor("#6E9A82");
    if (iconId == "icon.rose")     return QColor("#B98290");
    if (iconId == "icon.ocean")    return QColor("#3F7A8C");
    return QColor("#5B7A99");   // icon.classic
}

QColor presenceColor(int presence)
{
    switch (presence) {
    case 1:  return Accent;               // Focusing
    case 2:  return QColor("#A3ADB2");    // Away
    case 3:  return Danger;               // Do not disturb
    default: return QColor("#6FAE84");    // Online
    }
}

QString styleSheet()
{
    QString qss = R"(
* { font-family: "{font}"; font-size: {fs}pt; color: {text}; }
QMainWindow, QDialog, #Content, #Page { background: {bg}; }
QLabel { background: transparent; }
QToolTip { background: {text}; color: {surface}; border: none; padding: 6px 9px; }

/* ---- Sidebar ---- */
#Sidebar { background: {surface}; border-right: 1px solid {divider}; }
QLabel[role="brand"] { font-size: 19pt; font-weight: 600; color: {primaryDark}; }
QPushButton[nav="true"] {
    background: transparent; color: {text}; text-align: left;
    padding: 11px 14px; border-radius: {rc}px; font-size: 11pt; }
QPushButton[nav="true"]:hover { background: {surfaceAlt}; }
QPushButton[nav="true"]:checked { background: {primarySoft}; color: {primaryDark}; font-weight: 600; }

/* ---- Text roles ---- */
QLabel[role="title"] { font-family: "{titleFont}"; font-size: {ts}pt; font-weight: 600; color: {text}; }
QLabel[role="subtitle"] { font-size: 12pt; color: {muted}; }
QLabel[role="section"] { font-size: {ss}pt; font-weight: 600; color: {primaryDark}; }
QLabel[role="muted"] { color: {muted}; }
QLabel[role="caption"] { color: {muted}; font-size: 9pt; }
QLabel[role="big"] { font-size: 26pt; font-weight: 600; color: {primaryDark}; }
QLabel[role="timer"] { font-size: {timer}pt; font-weight: 300; color: {text}; }
QLabel[role="pill"] { background: {surfaceAlt}; color: {primaryDark}; border-radius: 9px; padding: 3px 10px; font-size: 9pt; }
QLabel[role="timepill"] { background: {primarySoft}; color: {primaryDark}; border-radius: 8px; padding: 5px 10px; font-weight: 600; }
QLabel[role="onDark"] { color: {onDark}; }

/* ---- Cards ---- */
QFrame[card="true"] { background: {surface}; border-radius: {rcard}px; }
QFrame[card="dark"] { background: {deep}; border-radius: {rcard}px; }
#TaskRow { border-radius: 8px; }
#TaskRow:hover { background: {input}; }
QFrame[role="divider"] { background: {divider}; max-height: 1px; min-height: 1px; border: none; }

/* ---- Buttons ---- */
QPushButton {
    background: {surfaceAlt}; color: {text}; border: none;
    border-radius: {rc}px; padding: 9px 18px; font-weight: 600; }
QPushButton:hover { background: {primarySoft}; }
QPushButton:disabled { color: {muted}; background: {surfaceAlt}; }
QPushButton[kind="primary"] { background: {accent}; color: {onAccent}; }
QPushButton[kind="primary"]:hover { background: {accentHover}; }
QPushButton[kind="primary"]:disabled { background: {accentSoft}; color: {muted}; }
QPushButton[kind="secondary"] { background: {primary}; color: {onDark}; }
QPushButton[kind="secondary"]:hover { background: {primaryDark}; }
QPushButton[kind="ghost"] { background: transparent; color: {primaryDark}; }
QPushButton[kind="ghost"]:hover { background: {surfaceAlt}; }
QPushButton[kind="danger"] { background: transparent; color: {danger}; }
QPushButton[kind="danger"]:hover { background: {dangerSoft}; }
QPushButton[kind="hard"] { background: {dangerSoft}; color: {danger}; }
QPushButton[kind="hard"]:hover { background: {danger}; color: {onDark}; }
QPushButton[kind="menu"] { background: transparent; text-align: left; padding: 9px 10px; font-weight: 500; border-radius: 8px; }
QPushButton[kind="menu"]:hover { background: {surfaceAlt}; }
#ProfileStats { background: {input}; border-radius: 12px; }
#Badge { background: {input}; border-radius: 8px; padding: 2px 6px; font-size: 12pt; }
#UserBar { background: {input}; border-radius: 12px; }
#UserBar:hover { background: {surfaceAlt}; }
QPushButton[kind="stars"] { background: {accentSoft}; color: {text}; border-radius: 13px; padding: 5px 14px; margin-left: 8px; }
QPushButton[kind="stars"]:hover { background: {accent}; }
QLabel[role="bubble"] { background: {input}; color: {text}; border-radius: 12px; padding: 8px 10px; font-size: 9pt; }
QPushButton[kind="icon"] { background: transparent; padding: 6px; border-radius: 8px; }
QPushButton[kind="icon"]:hover { background: {surfaceAlt}; }
QPushButton[kind="day"] { background: transparent; border-radius: 10px; padding: 6px; font-weight: 500; font-size: 11pt; }
QPushButton[kind="day"]:hover { background: {surfaceAlt}; }
QPushButton[kind="day"]:checked { background: {primary}; color: {onDark}; font-weight: 600; }

/* ---- Segmented control ---- */
#Segmented { background: {surfaceAlt}; border-radius: 12px; }
QPushButton[segment="true"] { background: transparent; color: {muted}; padding: 8px 22px; border-radius: 9px; }
QPushButton[segment="true"]:hover { color: {text}; }
QPushButton[segment="true"]:checked { background: {primary}; color: {onDark}; }

/* ---- Inputs ---- */
QLineEdit, QPlainTextEdit, QSpinBox, QComboBox, QDateEdit, QTimeEdit {
    background: {input}; border: 1px solid {divider}; border-radius: {ri}px;
    padding: 7px 10px; selection-background-color: {primary}; selection-color: {onDark}; }
QLineEdit:focus, QPlainTextEdit:focus, QSpinBox:focus, QComboBox:focus, QDateEdit:focus, QTimeEdit:focus {
    border: 1px solid {primary}; }
QComboBox::drop-down, QDateEdit::drop-down { border: none; width: 26px; }
QComboBox QAbstractItemView { background: {surface}; border: 1px solid {divider};
    selection-background-color: {primarySoft}; selection-color: {text}; outline: 0; padding: 4px; }
QSpinBox::up-button, QSpinBox::down-button, QTimeEdit::up-button, QTimeEdit::down-button {
    border: none; background: transparent; width: 18px; }
QCheckBox { spacing: 8px; background: transparent; }
QCheckBox::indicator { width: 18px; height: 18px; border-radius: 5px; background: {input}; border: 1px solid {divider}; }
QCheckBox::indicator:checked { background: {primary}; border: 1px solid {primary}; image: url(:/icons/check.png); }

/* ---- Lists, tables, scrolling ---- */
QScrollArea { background: transparent; border: none; }
QScrollArea > QWidget > QWidget { background: transparent; }
QListWidget { background: transparent; border: none; outline: 0; }
QListWidget::item { padding: 9px 10px; border-radius: 8px; margin: 1px 0; color: {text}; }
QListWidget::item:hover:!selected { background: {surfaceAlt}; }
QListWidget::item:selected { background: {primarySoft}; color: {text}; }
QTableWidget { background: {input}; border: none; border-radius: {ri}px; gridline-color: {divider}; }
QHeaderView::section { background: {surfaceAlt}; border: none; padding: 6px; font-weight: 600; color: {primaryDark}; }
QScrollBar:vertical { background: transparent; width: 10px; margin: 2px; }
QScrollBar::handle:vertical { background: {scroll}; border-radius: 4px; min-height: 30px; }
QScrollBar:horizontal { background: transparent; height: 10px; margin: 2px; }
QScrollBar::handle:horizontal { background: {scroll}; border-radius: 4px; min-width: 30px; }
QScrollBar::add-line, QScrollBar::sub-line { width: 0; height: 0; }
QScrollBar::add-page, QScrollBar::sub-page { background: none; }
QProgressBar { background: {surfaceAlt}; border: none; border-radius: 4px; max-height: 8px; min-height: 8px; }
QProgressBar::chunk { background: {primary}; border-radius: 4px; }

/* ---- Calendar popup of QDateEdit ---- */
QCalendarWidget QWidget#qt_calendar_navigationbar { background: {primary}; }
QCalendarWidget QToolButton { color: {onDark}; background: transparent; font-weight: 600; }
QCalendarWidget QAbstractItemView { background: {surface}; selection-background-color: {primary}; selection-color: {onDark}; }
QMenu { background: {surface}; border: 1px solid {divider}; }
QMenu::item:selected { background: {primarySoft}; color: {text}; }
)";

    const QMap<QString, QString> tokens = {
        {"{font}", FontFamily},          {"{titleFont}", TitleFamily},
        {"{fs}", QString::number(FontSize)}, {"{ts}", QString::number(TitleSize)},
        {"{ss}", QString::number(SectionSize)}, {"{timer}", QString::number(TimerSize)},
        {"{rcard}", QString::number(RadiusCard)}, {"{rc}", QString::number(RadiusControl)},
        {"{ri}", QString::number(RadiusInput)},
        {"{bg}", Background.name()},     {"{surface}", Surface.name()},
        {"{surfaceAlt}", SurfaceAlt.name()}, {"{input}", Input.name()},
        {"{divider}", Divider.name()},   {"{primary}", Primary.name()},
        {"{primaryDark}", PrimaryDark.name()}, {"{primarySoft}", PrimarySoft.name()},
        {"{deep}", PrimaryDeep.name()},  {"{accent}", Accent.name()},
        {"{accentHover}", AccentHover.name()}, {"{accentSoft}", AccentSoft.name()},
        {"{text}", Text.name()},         {"{muted}", TextMuted.name()},
        {"{onDark}", TextOnDark.name()}, {"{danger}", Danger.name()},
        {"{dangerSoft}", DangerSoft.name()},
        {"{scroll}", mix(SurfaceAlt, Primary, 0.35).name()},
        {"{onAccent}", OnAccent.name()},
        {"{bg2}", mix(Background, Primary, 0.14).name()},
        {"{primaryLight}", Primary.lighter(115).name()},
    };

    // Groovy mode: gradients, soft borders and a glowing accent on top of the base.
    if (Groovy) {
        qss += R"(
#Content { background: qlineargradient(x1:0, y1:0, x2:1, y2:1, stop:0 {bg}, stop:1 {bg2}); }
#Sidebar { background: {surface}; border-right: 1px solid {divider}; }
QFrame[card="true"] { border: 1px solid {divider}; }
QFrame[card="dark"] { background: qlineargradient(x1:0, y1:0, x2:1, y2:1, stop:0 {deep}, stop:1 {surface}); border: 1px solid {divider}; }
QPushButton[kind="primary"] { background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 {accent}, stop:1 {primary}); color: {onAccent}; }
QPushButton[kind="primary"]:hover { background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 {accentHover}, stop:1 {primaryLight}); }
QPushButton[nav="true"]:checked { background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 {primarySoft}, stop:1 {surface}); border-left: 3px solid {accent}; color: {text}; }
QPushButton[nav="true"] { color: {muted}; }
QPushButton[nav="true"]:hover { color: {text}; }
QLabel[role="brand"] { color: {text}; }
QLabel[role="section"] { color: {text}; }
#Segmented { background: {input}; border: 1px solid {divider}; }
QPushButton[segment="true"]:checked { background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 {primary}, stop:1 {accent}); color: {onAccent}; }
QPushButton[kind="stars"] { background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 {accentSoft}, stop:1 {primarySoft}); }
)";
    }
    for (auto it = tokens.cbegin(); it != tokens.cend(); ++it)
        qss.replace(it.key(), it.value());
    return qss;
}

} // namespace Theme
