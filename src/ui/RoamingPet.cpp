#include "RoamingPet.h"

#include <QCursor>
#include <QEvent>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QRandomGenerator>
#include <QtMath>
#include <cmath>

#include "Theme.h"

namespace {

constexpr int PetW = 80;
constexpr int PetH = 68;
constexpr int MaxHop = 10;   // keeps hops and jumps inside the lane

double rnd() { return QRandomGenerator::global()->generateDouble(); }
int rndInt(int lo, int hi) { return lo + QRandomGenerator::global()->bounded(qMax(1, hi - lo + 1)); }

} // namespace

RoamingPet::Personality RoamingPet::personalityFor(const QString& petId)
{
    if (petId == "pet.cat")
        return {80, 0.15, 0.45, 0.8, false,
                {"I'll supervise.", "Wake me when you finish.", "Hmph. Acceptable work.",
                 "Your keyboard looks warm."}};
    if (petId == "pet.bear")
        return {48, 0.3, 0.0, 1.0, false,
                {"Slow and steady...", "Is it snack time?", "One task, then honey.",
                 "Take a deep breath."}};
    if (petId == "pet.bunny")
        return {120, 0.2, 0.55, 0.35, true,
                {"Hop to it!", "Ooh, what's next?", "Tiny steps count too!",
                 "Carrot break after this one?"}};
    return {130, 0.7, 0.0, 0.3, false,   // dog
            {"Let's go! Let's go!", "Can we do a Pomodoro? Please?", "You're the best human!",
             "Woof! That task smells done."}};
}

RoamingPet::RoamingPet(const QString& petId, const QString& petName, QWidget* area, int laneLeft)
    : QWidget(area), m_area(area), m_laneLeft(laneLeft), m_petId(petId), m_traits(personalityFor(petId))
{
    setFixedSize(PetW, PetH);
    setAttribute(Qt::WA_TranslucentBackground);
    setCursor(Qt::OpenHandCursor);
    setToolTip(tr("%1 · click me, or drag me along the bottom").arg(petName));

    m_bubble = new QLabel(area);
    m_bubble->setProperty("role", "bubble");
    m_bubble->setAlignment(Qt::AlignCenter);
    m_bubble->setAttribute(Qt::WA_TransparentForMouseEvents);
    m_bubble->hide();

    area->installEventFilter(this);
    window()->installEventFilter(this);   // to sleep the timer while minimized
    m_clock.start();
    m_nextTip = 60000;
    moveToX(minX() + (maxX() - minX()) * (0.4 + 0.5 * rnd()));
    raise();
    m_timer.setInterval(33);   // ~30 fps
    connect(&m_timer, &QTimer::timeout, this, &RoamingPet::tick);
    m_timer.start();
    say(tr("Hi! I'm %1. I'll keep you company down here!").arg(petName));
}

// ---- The lane ------------------------------------------------------------------------
double RoamingPet::minX() const { return m_laneLeft + 8; }
double RoamingPet::maxX() const { return qMax(minX(), double(m_area->width() - PetW - 8)); }
double RoamingPet::laneY() const { return m_area->height() - PetH - 2; }

void RoamingPet::moveToX(double x)
{
    m_x = qBound(minX(), x, maxX());
    move(int(m_x), int(laneY() - m_lift));
    placeBubble();
}

void RoamingPet::say(const QString& text, int durationMs)
{
    // One line that always fits beside the pet, however narrow the window is.
    const int maxWidth = qMax(80, (m_area->width() - m_laneLeft) / 2 - PetW);
    m_bubble->setText(m_bubble->fontMetrics().elidedText(text, Qt::ElideRight, maxWidth));
    m_bubble->adjustSize();
    m_bubble->show();
    m_bubble->raise();
    raise();
    m_bubbleUntil = m_clock.elapsed() + durationMs;
    placeBubble();
}

void RoamingPet::placeBubble()
{
    if (!m_bubble->isVisible())
        return;
    // Beside the pet, inside the lane: on whichever side has more room.
    const bool leftSide = m_x - minX() > maxX() - m_x;
    int x = leftSide ? int(m_x) - m_bubble->width() - 6 : int(m_x) + PetW + 6;
    x = qMax(m_laneLeft + 4, qMin(x, m_area->width() - m_bubble->width() - 4));
    const int y = int(laneY() + PetH / 2 - m_bubble->height() / 2);
    m_bubble->move(x, y);
}

QString RoamingPet::randomLine() const
{
    return m_traits.lines.at(rndInt(0, int(m_traits.lines.size()) - 1));
}

// ---- Behaviour ---------------------------------------------------------------------
void RoamingPet::celebrate(const QString& text)
{
    if (m_state == State::Held)
        return;
    enter(State::Jump);
    m_happyUntil = m_clock.elapsed() + 2500;
    m_cheerUntil = m_clock.elapsed() + 2200;   // arms up!
    say(text);
}

void RoamingPet::enter(State state, int minMs, int maxMs)
{
    m_state = state;
    const qint64 now = m_clock.elapsed();
    m_stateEnds = now + (maxMs > 0 ? rndInt(minMs, maxMs) : minMs);
    if (state == State::Jump)
        m_jumpStart = now;
    if (state == State::Walk) {
        m_targetX = minX() + rnd() * (maxX() - minX());
        m_stateEnds = now + 20000;   // a walk ends on arrival; this is only a safety limit
    }
    if (state == State::Sleep)
        say(tr("Zzz..."), 2500);
    if (state == State::Stretch)
        m_stateEnds = now + 1500;   // a big yawn, then the nap
    if (state == State::Wave)
        m_stateEnds = now + 1600;
    setCursor(state == State::Held ? Qt::ClosedHandCursor : Qt::OpenHandCursor);
}

void RoamingPet::chooseNextState()
{
    // Weighted random choice shaped by personality.
    const double sleepy = m_traits.sleepy;
    const double weights[] = {0.25, 0.5, 0.12 + sleepy * 0.15, sleepy * 0.18};   // idle, walk, sit, sleep
    double roll = rnd() * (weights[0] + weights[1] + weights[2] + weights[3]);
    if ((roll -= weights[0]) < 0)
        enter(State::Idle, 1200, 3500);
    else if ((roll -= weights[1]) < 0)
        enter(State::Walk);
    else if ((roll -= weights[2]) < 0)
        enter(State::Sit, 3000, 7000);
    else
        enter(State::Stretch);   // yawns first, then sleeps
}

void RoamingPet::reactToCursor(double cursorX)
{
    const qint64 now = m_clock.elapsed();
    if (now < m_reactCooldown)
        return;
    m_reactCooldown = now + 7000;
    const double roll = rnd();
    if (rnd() < 0.35) {   // say hello with a little wave
        enter(State::Wave);
        say(tr("Hi!"), 1600);
        return;
    }
    if (roll < m_traits.chase) {
        m_state = State::Chase;
        m_stateEnds = now + 6000;
        if (rnd() < 0.5)
            say(m_petId == "pet.dog" ? tr("Ooh! A hand! Pet me!") : tr("Hi there!"), 2500);
    } else if (roll < m_traits.chase + m_traits.flee) {
        const double away = (m_x + PetW / 2.0 < cursorX) ? -240 : 240;
        m_targetX = qBound(minX(), m_x + away, maxX());
        m_state = State::Flee;
        m_stateEnds = now + 4000;
        if (rnd() < 0.4)
            say(m_petId == "pet.cat" ? tr("Personal space, please.") : tr("Eep!"), 2000);
    }
}

void RoamingPet::tick()
{
    const qint64 now = m_clock.elapsed();
    // Do nothing (no CPU) while the window is minimized or the pet is hidden.
    if (window()->isMinimized() || !isVisible()) {
        m_lastTick = now;
        return;
    }
    const double dt = qMin(0.1, (now - m_lastTick) / 1000.0);
    m_lastTick = now;
    const double t = now / 1000.0;

    m_pose.time = t;
    if (m_bubble->isVisible() && now > m_bubbleUntil)
        m_bubble->hide();

    // The cursor only matters when it comes down near the lane.
    const QPointF cursor = m_area->mapFromGlobal(QCursor::pos());
    const bool cursorNear = m_area->rect().contains(cursor.toPoint()) && cursor.y() > laneY() - 40
                            && cursor.x() > m_laneLeft;
    if (cursorNear && (m_state == State::Idle || m_state == State::Walk || m_state == State::Sit)
        && std::abs(cursor.x() - (m_x + PetW / 2.0)) < 140)
        reactToCursor(cursor.x());

    if (now > m_nextTip && m_state != State::Sleep && m_state != State::Held) {
        say(randomLine());
        m_nextTip = now + rndInt(70000, 110000);
    }

    m_lift = 0;
    bool moving = false;
    switch (m_state) {
    case State::Walk:
    case State::Chase:
    case State::Flee: {
        if (m_state == State::Chase) {
            if (!cursorNear) { enter(State::Idle, 1000, 2000); break; }
            m_targetX = cursor.x() - PetW / 2.0;
        }
        const double speed = m_traits.speed * (m_state == State::Walk ? 1.0 : 1.6);
        const double delta = m_targetX - m_x;
        if (std::abs(delta) < 3 || now > m_stateEnds) {
            if (m_state == State::Chase) {
                enter(State::Sit, 2000, 3000);
                m_happyUntil = now + 2000;
            } else {
                enter(State::Idle, 800, 2500);
            }
            break;
        }
        moving = true;
        m_facingRight = delta > 0;
        m_x += std::copysign(qMin(std::abs(delta), speed * dt), delta);
        m_pose.walkPhase += dt * (m_traits.hops ? 9.0 : 12.0) * (speed / 100.0);
        if (m_traits.hops)
            m_lift = std::abs(qSin(m_pose.walkPhase)) * MaxHop;
        break;
    }
    case State::Jump: {
        const double jt = (now - m_jumpStart) / 600.0;
        if (jt >= 1.0)
            enter(State::Idle, 800, 1600);
        else
            m_lift = 4 * MaxHop * jt * (1 - jt);   // small parabola, stays in the lane
        break;
    }
    case State::Held:
        break;
    default:   // Idle, Sit, Sleep, Wave, Stretch
        if (now > m_stateEnds) {
            if (m_state == State::Stretch)
                enter(State::Sleep, 9000, 18000);
            else
                chooseNextState();
        }
        break;
    }

    // ---- Body language ---------------------------------------------------------------
    m_pose.walking = moving;
    m_pose.sitting = m_state == State::Sit;
    m_pose.sleeping = m_state == State::Sleep;
    m_pose.held = m_state == State::Held;
    m_pose.waving = m_state == State::Wave;
    m_pose.stretching = m_state == State::Stretch;
    m_pose.cheering = now < m_cheerUntil;
    // Curious head tilt while standing around.
    m_pose.headTilt = (m_state == State::Idle || m_state == State::Sit) ? qSin(t * 0.8) * 7 : 0;

    // ---- Face ------------------------------------------------------------------------
    PetArt::Face& face = m_pose.face;
    face.happy = now < m_happyUntil || m_pose.cheering;
    face.blush = now < m_blushUntil;
    face.eyeOpen = (m_pose.sleeping || std::fmod(t, 4.3) < 0.13) ? 0.1 : 1.0;   // sleep / blink
    face.mouthOpen = m_pose.held ? 0.7 : m_pose.stretching ? qSin(qMin(1.0, (now - (m_stateEnds - 1500)) / 1500.0) * M_PI) : 0.0;
    // Eyes follow the cursor (the painter is mirrored when facing left).
    const QPointF eyes = mapToParent(QPoint(PetW / 2, PetH / 3));
    const double dx = qBound(-1.0, (cursor.x() - eyes.x()) / 150.0, 1.0);
    face.lookX = m_facingRight ? dx : -dx;
    face.lookY = qBound(-1.0, (cursor.y() - eyes.y()) / 150.0, 1.0);
    // Ears twitch every few seconds.
    if (t > m_earTwitchAt + 0.35)
        face.earWiggle = 0;
    else if (t > m_earTwitchAt)
        face.earWiggle = qSin((t - m_earTwitchAt) * 40) * 12;
    if (t > m_earTwitchAt + 0.35 && rnd() < 0.01)
        m_earTwitchAt = t;

    moveToX(m_x);
    update();
}

void RoamingPet::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    if (!m_facingRight) {   // mirror to face left
        p.translate(width(), 0);
        p.scale(-1, 1);
    }
    PetArt::paintFull(p, QRectF(2, 0, PetW - 4, PetH), m_petId, m_pose);

    if (m_state == State::Sleep) {   // floating "z"s
        p.resetTransform();
        const double t = m_clock.elapsed() / 1000.0;
        QFont f = font();
        f.setBold(true);
        for (int i = 0; i < 2; ++i) {
            const double phase = std::fmod(t * 0.6 + i * 0.5, 1.0);
            f.setPointSizeF(7 + i * 2);
            p.setFont(f);
            QColor c(110, 125, 140);
            c.setAlphaF(1.0 - phase);
            p.setPen(c);
            const double x = m_facingRight ? PetW * 0.72 : PetW * 0.14;
            p.drawText(QPointF(x + i * 7, 20 - phase * 12 - i * 4), "z");
        }
    }
}

// ---- Mouse: click to play, drag along the lane -----------------------------------
void RoamingPet::mousePressEvent(QMouseEvent* event)
{
    m_pressed = true;
    m_pressGlobal = event->globalPosition().toPoint();
    m_grabOffsetX = event->position().x();
}

void RoamingPet::mouseMoveEvent(QMouseEvent* event)
{
    if (!m_pressed)
        return;
    if (m_state != State::Held && (event->globalPosition().toPoint() - m_pressGlobal).manhattanLength() > 5) {
        enter(State::Held);
        say(m_petId == "pet.cat" ? tr("Hey! Put me down!") : tr("Wheee!"), 2000);
    }
    if (m_state == State::Held)
        moveToX(m_area->mapFromGlobal(event->globalPosition()).x() - m_grabOffsetX);
}

void RoamingPet::mouseReleaseEvent(QMouseEvent*)
{
    m_pressed = false;
    if (m_state != State::Held) {   // a simple click: happy, blushing hop and a line (wakes it up too)
        m_happyUntil = m_clock.elapsed() + 1500;
        m_blushUntil = m_clock.elapsed() + 2500;
        say(randomLine());
    }
    enter(State::Jump);
}

bool RoamingPet::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == m_area && event->type() == QEvent::Resize)
        moveToX(m_x);   // stay in the lane when the window is resized
    // Minimized: stop the animation timer completely; restored: start again.
    if (watched == window() && event->type() == QEvent::WindowStateChange) {
        if (window()->isMinimized())
            m_timer.stop();
        else if (!m_timer.isActive())
            m_timer.start();
    }
    return QWidget::eventFilter(watched, event);
}
