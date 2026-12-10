#include "UiHelpers.h"

#include <QDate>
#include <QFrame>
#include <QGraphicsDropShadowEffect>
#include <QHBoxLayout>
#include <QLabel>
#include <QLayout>
#include <QLocale>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QStyle>
#include <QTime>
#include <QVBoxLayout>

#include "Theme.h"

namespace Ui {

QFrame* card(QWidget* parent)
{
    auto* frame = new QFrame(parent);
    frame->setProperty("card", true);
    auto* shadow = new QGraphicsDropShadowEffect(frame);
    shadow->setBlurRadius(Theme::ShadowBlur);
    shadow->setOffset(0, 4);
    shadow->setColor(Theme::Shadow);
    frame->setGraphicsEffect(shadow);
    return frame;
}

QFrame* divider(QWidget* parent)
{
    auto* line = new QFrame(parent);
    line->setProperty("role", "divider");
    return line;
}

QLabel* label(const QString& text, const char* role, QWidget* parent)
{
    auto* l = new QLabel(text, parent);
    if (role)
        l->setProperty("role", role);
    return l;
}

QPushButton* button(const QString& text, const char* kind, QWidget* parent)
{
    auto* b = new QPushButton(text, parent);
    if (kind)
        b->setProperty("kind", kind);
    b->setCursor(Qt::PointingHandCursor);
    return b;
}

QPushButton* iconButton(ushort glyph, const QString& tooltip, QWidget* parent)
{
    auto* b = button(QString(), "icon", parent);
    b->setIcon(glyphIcon(glyph, Theme::TextMuted, 16, false));
    b->setToolTip(tooltip);
    b->setAccessibleName(tooltip);   // screen readers announce icon-only buttons
    return b;
}

QIcon glyphIcon(ushort glyph, const QColor& color, int px, bool gap)
{
    const qreal dpr = Theme::RenderScale;   // crisp up to 4K at 400% scaling
    const int w = gap ? px + IconGap : px;
    QPixmap pm(int(w * dpr), int(px * dpr));
    pm.setDevicePixelRatio(dpr);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::TextAntialiasing);
    QFont font(Theme::IconFamily);
    font.setPixelSize(px);
    p.setFont(font);
    p.setPen(color);
    p.drawText(QRectF(0, 0, px, px), Qt::AlignCenter, QString(QChar(glyph)));
    return QIcon(pm);
}

QIcon dotIcon(const QColor& color, int px)
{
    QPixmap pm(int(px * Theme::RenderScale), int(px * Theme::RenderScale));
    pm.setDevicePixelRatio(Theme::RenderScale);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    p.setBrush(color);
    p.drawEllipse(QRectF(px * 0.12, px * 0.12, px * 0.76, px * 0.76));
    return QIcon(pm);
}

QLabel* colorDot(const QColor& color, int size)
{
    auto* dot = new QLabel;
    dot->setFixedSize(size, size);
    dot->setStyleSheet(QString("background:%1; border-radius:%2px;").arg(color.name()).arg(size / 2));
    return dot;
}

QLabel* pill(const QString& text, const QColor& color)
{
    auto* l = new QLabel(text);
    l->setStyleSheet(QString("background:%1; color:%2; border-radius:9px; padding:3px 10px; font-size:9pt;")
                         .arg(Theme::mix(color, Theme::Surface, 0.78).name(),
                              Theme::mix(color, Theme::Text, 0.55).name()));
    return l;
}

ClickableRow::ClickableRow(QWidget* parent) : QWidget(parent)
{
    setObjectName("TaskRow");
    setAttribute(Qt::WA_StyledBackground);   // lets the :hover style sheet paint
    setContextMenuPolicy(Qt::CustomContextMenu);
    setToolTip(QObject::tr("Double-click to edit · Right-click for more options"));
}

void ClickableRow::mouseDoubleClickEvent(QMouseEvent*)
{
    emit doubleClicked();
}

CheckCircle::CheckCircle(const QColor& color, int size, QWidget* parent)
    : QAbstractButton(parent), m_color(color)
{
    setCheckable(true);
    setFixedSize(size, size);
    setCursor(Qt::PointingHandCursor);
}

void CheckCircle::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QRectF r = QRectF(rect()).adjusted(3, 3, -3, -3);
    const double s = r.width() / 28.0;   // scale the check mark with the size
    if (isChecked()) {
        p.setPen(Qt::NoPen);
        p.setBrush(m_color);
        p.drawEllipse(r);
        p.setPen(QPen(Theme::Surface, 2.4 * s, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        const QPointF c = r.center();
        p.drawPolyline(QPolygonF({c + QPointF(-6 * s, 0), c + QPointF(-2 * s, 4 * s), c + QPointF(6 * s, -4 * s)}));
    } else {
        const QColor ring = isEnabled() ? Theme::mix(Theme::SurfaceAlt, m_color, underMouse() ? 0.7 : 0.35)
                                        : Theme::SurfaceAlt;
        p.setPen(QPen(ring, 2));
        p.setBrush(isEnabled() ? Theme::Surface : Theme::Background);
        p.drawEllipse(r.adjusted(1, 1, -1, -1));
    }
}

void CheckCircle::enterEvent(QEnterEvent*) { update(); }
void CheckCircle::leaveEvent(QEvent*) { update(); }

void paintAppIcon(QPainter& p, const QRectF& rect, const QColor& background)
{
    // Same design as tools/generate_assets.py, in 256x256 design units.
    p.save();
    p.setRenderHint(QPainter::Antialiasing);
    p.translate(rect.topLeft());
    p.scale(rect.width() / 256.0, rect.height() / 256.0);
    p.setPen(Qt::NoPen);
    p.setBrush(background);
    p.drawRoundedRect(QRectF(0, 0, 256, 256), 56, 56);
    p.setBrush(Theme::mix(background, Theme::TextOnDark, 0.75));
    p.drawRoundedRect(QRectF(70, 204, 116, 18), 9, 9);             // plate
    p.setBrush(QColor("#F6F8F7"));
    p.drawRoundedRect(QRectF(96, 122, 64, 92), 12, 12);            // candle
    p.setBrush(Theme::Ink);
    p.drawRoundedRect(QRectF(124, 96, 8, 30), 3, 3);               // wick

    auto flame = [&p](double tipY, double baseY, double r, const QColor& c) {
        QPainterPath path(QPointF(128, tipY));
        path.cubicTo(128 + r * 0.25, tipY + (baseY - tipY) * 0.45, 128 + r, baseY - r * 0.6, 128 + r, baseY);
        path.arcTo(QRectF(128 - r, baseY - r, 2 * r, 2 * r), 0, -180);
        path.cubicTo(128 - r, baseY - r * 0.6, 128 - r * 0.25, tipY + (baseY - tipY) * 0.45, 128, tipY);
        p.setBrush(c);
        p.drawPath(path);
    };
    flame(30, 88, 24, QColor("#E0A040"));
    flame(66, 104, 11, QColor("#F8D58A"));
    p.restore();
}

QPixmap appIcon(const QString& iconId, int px)
{
    if (iconId.isEmpty() || iconId == "icon.classic")
        return QIcon(":/icons/focal.png").pixmap(px, px);
    QPixmap pm(int(px * Theme::RenderScale), int(px * Theme::RenderScale));
    pm.setDevicePixelRatio(Theme::RenderScale);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    paintAppIcon(p, QRectF(0, 0, px, px), Theme::iconColor(iconId));
    return pm;
}

QHBoxLayout* pageHeader(QLabel* title, QLabel* subtitle, QWidget* action)
{
    auto* row = new QHBoxLayout;
    auto* texts = new QVBoxLayout;
    texts->setSpacing(2);
    texts->addWidget(title);
    texts->addWidget(subtitle);
    row->addLayout(texts);
    row->addStretch();
    if (action)
        row->addWidget(action, 0, Qt::AlignTop);
    return row;
}

void clearLayout(QLayout* layout)
{
    while (QLayoutItem* item = layout->takeAt(0)) {
        if (QWidget* w = item->widget()) {
            w->hide();
            w->deleteLater();
        } else if (QLayout* child = item->layout()) {
            clearLayout(child);
        }
        delete item;
    }
}

void setRole(QWidget* w, const char* role)
{
    w->setProperty("role", role);
    w->style()->unpolish(w);
    w->style()->polish(w);
}

QString greeting(const QString& name)
{
    int hour = QTime::currentTime().hour();
    QString part = hour < 12 ? "Good morning" : hour < 18 ? "Good afternoon" : "Good evening";
    return name.trimmed().isEmpty() ? part : QString("%1, %2").arg(part, name.trimmed());
}

QString longDate(const QDate& date)
{
    return QLocale(QLocale::English).toString(date, "dddd, MMMM d");
}

QString minutesText(int minutes)
{
    if (minutes < 60)
        return QString("%1 min").arg(minutes);
    return minutes % 60 ? QString("%1 h %2 min").arg(minutes / 60).arg(minutes % 60)
                        : QString("%1 h").arg(minutes / 60);
}

} // namespace Ui
