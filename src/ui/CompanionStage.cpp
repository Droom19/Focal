#include "CompanionStage.h"

#include <QApplication>
#include <QMouseEvent>
#include <QPainter>
#include <QRandomGenerator>

#include "data/DataStore.h"
#include "models/PomodoroTimer.h"

namespace {

constexpr int BaseHeight = 110;          // character height at size 100 %
constexpr int TickMs = 50;               // 20 updates per second while visible
constexpr int MinimizedTickMs = 1000;    // almost nothing while minimized
constexpr qint64 SleepAfterMs = 8 * 60 * 1000;   // no input for 8 minutes: nap

int randomInt(int lo, int hi) { return QRandomGenerator::global()->bounded(lo, hi + 1); }
double chance() { return QRandomGenerator::global()->generateDouble(); }

} // namespace

CompanionStage::CompanionStage(DataStore* store, PomodoroTimer* timer, const CompanionPack& pack, QWidget* parent)
    : QWidget(parent), m_store(store), m_timer(timer), m_pack(pack)
{
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    setMinimumHeight(80);
    setToolTip(pack.name);
    setAttribute(Qt::WA_TranslucentBackground);
    m_atlas.load(pack.atlasPath());   // only the equipped character is ever loaded
    m_facingRight = pack.facesRight;
    m_clock.start();
    m_lastInput = 0;
    applySettings();

    qApp->installEventFilter(this);   // notices user activity (for napping)
    connect(&m_tick, &QTimer::timeout, this, &CompanionStage::tick);
    m_tick.start(TickMs);
    connect(m_store, &DataStore::changed, this, &CompanionStage::applySettings);
    connect(m_timer, &PomodoroTimer::stateChanged, this, [this] {
        if (!isOneShot(m_state))
            chooseBaseState();   // focus started/stopped: study or relax right away
    });
    chooseBaseState();
}

CompanionStage::~CompanionStage()
{
    qApp->removeEventFilter(this);
}

// ---- State table ----------------------------------------------------------------

QString CompanionStage::animationFor(State s)
{
    switch (s) {
    case State::Idle:        return "idle";
    case State::Walking:     return "walk";
    case State::Running:     return "run";
    case State::Jumping:     return "jump";
    case State::Sitting:     return "sit";
    case State::Sleeping:    return "sleep";
    case State::Studying:    return "study";
    case State::Celebrating: return "celebrate";
    case State::Reacting:    return "click";
    case State::Special:     return "special";
    }
    return "idle";
}

int CompanionStage::priority(State s)
{
    switch (s) {
    case State::Celebrating:
    case State::Reacting:    return 3;
    case State::Special:
    case State::Jumping:     return 2;
    default:                 return 1;
    }
}

bool CompanionStage::isOneShot(State s)
{
    return priority(s) > 1;
}

// ---- Public reactions -----------------------------------------------------------------

void CompanionStage::celebrate()
{
    play(State::Celebrating, 1800);
}

void CompanionStage::celebrateGoal()
{
    // The big one: the character's own special move. It overrides whatever
    // is playing (the session that reached the goal also just paid stars).
    m_stateEnds = 0;
    m_state = State::Idle;
    play(State::Special, 2500);
}

// ---- Engine ------------------------------------------------------------------------------

void CompanionStage::applySettings()
{
    const Settings& s = m_store->settings;
    if (s.companionSize != m_sizeSetting && !m_atlas.isNull()) {
        m_sizeSetting = s.companionSize;
        const int height = BaseHeight * s.companionSize / 100;
        // Whole-pixel cells so frames never drift between columns.
        m_cell = QSize(qMax(1, qRound(double(m_pack.cell.width()) * height / m_pack.cell.height())), height);
        m_scale = double(height) / m_pack.cell.height();
        const int cols = m_atlas.width() / m_pack.cell.width();
        const int rows = m_atlas.height() / m_pack.cell.height();
        m_scaled = QPixmap::fromImage(m_atlas.scaled(cols * m_cell.width(), rows * m_cell.height(),
                                                     Qt::IgnoreAspectRatio, Qt::SmoothTransformation));
        setMinimumHeight(m_cell.height() + 8);
    }
    if (!s.companionMovement || s.reduceMotion)
        m_targetX = m_x;   // stop where it is
    update();
}

const CompanionAnimation& CompanionStage::currentAnimation() const
{
    static const CompanionAnimation none;
    auto it = m_pack.animations.constFind(m_anim);
    return it != m_pack.animations.cend() ? *it : none;
}

void CompanionStage::play(State s, int minMs)
{
    const qint64 now = m_clock.elapsed();
    if (isOneShot(m_state) && now < m_stateEnds && priority(s) < priority(m_state))
        return;   // a more important action is still playing
    if (m_store->settings.reduceMotion && (s == State::Walking || s == State::Running || s == State::Jumping))
        s = State::Idle;
    m_state = s;
    m_anim = m_pack.resolve(animationFor(s));
    m_blinking = false;
    m_stateStart = now;
    const CompanionAnimation& a = currentAnimation();
    const int oneCycle = a.frames.isEmpty() ? 0 : int(1000LL * a.frames.size() / a.fps);
    m_stateEnds = now + qMax(minMs, isOneShot(s) ? oneCycle : minMs);
    update();
}

void CompanionStage::chooseBaseState()
{
    const qint64 now = m_clock.elapsed();
    const Settings& s = m_store->settings;
    const bool canMove = s.companionMovement && !s.reduceMotion && width() > m_cell.width() * 2;

    // Context first: it studies while you focus and relaxes during breaks.
    if (m_timer->state() == PomodoroTimer::State::Running) {
        play(m_timer->stage() == PomodoroTimer::Stage::Focus ? State::Studying : State::Sitting, 60 * 1000);
        return;
    }
    if (now - m_lastInput > SleepAfterMs) {
        play(State::Sleeping, 60 * 1000);
        return;
    }

    // Free time: a little routine. Livelier settings do more things.
    const double lively = 0.5 + 0.5 * s.companionIntensity;   // 0.5, 1.0, 1.5
    const double roll = chance();
    if (canMove && roll < 0.35 * lively) {
        const double margin = m_cell.width() / 2.0 + 4;
        m_targetX = margin + chance() * qMax(1.0, width() - 2 * margin);
        const bool run = s.companionIntensity == 2 && chance() < 0.3;
        play(run ? State::Running : State::Walking, 20 * 1000);   // ends on arrival
    } else if (roll < 0.35 * lively + 0.06 * lively) {
        play(State::Special);
    } else if (roll < 0.55) {
        play(State::Sitting, randomInt(6000, 14000));
    } else {
        play(State::Idle, randomInt(4000, 9000));
    }
}

void CompanionStage::tick()
{
    // Barely any work while the window is minimized or hidden.
    const bool hidden = !isVisible() || (window() && window()->isMinimized())
                        || !m_store->settings.companionVisible;
    m_tick.setInterval(hidden ? MinimizedTickMs : TickMs);
    if (hidden)
        return;

    const qint64 now = m_clock.elapsed();
    const double dt = qMin<qint64>(200, now - m_lastTick) / 1000.0;
    m_lastTick = now;
    if (m_x < 0)
        m_x = m_targetX = width() / 2.0;

    // Walking / running toward the target.
    if (m_state == State::Walking || m_state == State::Running) {
        const double speed = (m_state == State::Running ? 95.0 : 42.0) * m_scale * 2.0;
        const double step = speed * dt;
        if (qAbs(m_targetX - m_x) <= step) {
            m_x = m_targetX;
            play(State::Idle, randomInt(2500, 6000));   // arrived
        } else {
            const bool right = m_targetX > m_x;
            m_x += right ? step : -step;
            m_facingRight = right;
        }
    }

    // Blinks now and then while standing still.
    if (m_state == State::Idle && m_pack.animations.contains("blink") && !m_store->settings.reduceMotion) {
        if (!m_blinking && now >= m_nextBlink && m_nextBlink > 0) {
            m_blinking = true;
            m_anim = "blink";
            m_stateStart = now;
        } else if (m_blinking) {
            const CompanionAnimation& b = currentAnimation();
            if ((now - m_stateStart) * b.fps / 1000 >= b.frames.size()) {
                m_blinking = false;
                m_anim = m_pack.resolve("idle");
                m_stateStart = now;
                m_nextBlink = now + randomInt(2500, 6000);
            }
        }
        if (m_nextBlink == 0)
            m_nextBlink = now + randomInt(2500, 6000);
    }

    // What the timer asks for right now (studying / resting), if anything.
    const bool timerRunning = m_timer->state() == PomodoroTimer::State::Running;
    const State context = m_timer->stage() == PomodoroTimer::Stage::Focus ? State::Studying : State::Sitting;
    if (now >= m_stateEnds && m_state != State::Walking && m_state != State::Running)
        chooseBaseState();
    else if (timerRunning && !isOneShot(m_state) && m_state != context)
        chooseBaseState();   // a block started while it was doing something else

    update(spriteRect().adjusted(-60, -20, 60, 4));
}

QRect CompanionStage::spriteRect() const
{
    if (m_cell.isEmpty())
        return {};
    const int ax = qRound(m_pack.anchor.x() * m_scale), ay = qRound(m_pack.anchor.y() * m_scale);
    const int x = qRound(m_x < 0 ? width() / 2.0 : m_x);
    return QRect(x - ax, height() - 6 - ay, m_cell.width(), m_cell.height());
}

void CompanionStage::paintEvent(QPaintEvent*)
{
    if (!m_store->settings.companionVisible || m_scaled.isNull())
        return;
    const CompanionAnimation& a = currentAnimation();
    if (a.frames.isEmpty())
        return;
    qint64 idx = 0;
    if (!m_store->settings.reduceMotion) {   // reduce motion: hold the first pose
        idx = (m_clock.elapsed() - m_stateStart) * a.fps / 1000;
        // Loops wrap; short one-shots also repeat until their minimum time;
        // anything else holds its last frame.
        const bool repeat = a.loop || (isOneShot(m_state) && m_clock.elapsed() < m_stateEnds);
        idx = repeat ? idx % a.frames.size() : qMin<qint64>(idx, a.frames.size() - 1);
    }
    const int frame = a.frames[int(idx)];
    const QRect src((frame % m_pack.perRow) * m_cell.width(), (frame / m_pack.perRow) * m_cell.height(),
                    m_cell.width(), m_cell.height());
    QPainter p(this);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    const QRect dst = spriteRect();
    const bool mirror = m_facingRight != m_pack.facesRight;
    if (mirror) {   // flip around the feet so it turns in place
        const int ax = dst.left() + qRound(m_pack.anchor.x() * m_scale);
        p.translate(2 * ax, 0);
        p.scale(-1, 1);
    }
    p.drawPixmap(dst, m_scaled, src);
}

void CompanionStage::mousePressEvent(QMouseEvent* event)
{
    if (event->button() == Qt::LeftButton && m_store->settings.companionVisible
        && spriteRect().contains(event->position().toPoint()))
        play(State::Reacting, 1200);
    QWidget::mousePressEvent(event);
}

void CompanionStage::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    const double margin = m_cell.width() / 2.0 + 4;
    if (m_x >= 0) {
        m_x = qBound(margin, m_x, qMax(margin, width() - margin));
        m_targetX = qBound(margin, m_targetX, qMax(margin, width() - margin));
    }
}

bool CompanionStage::eventFilter(QObject* watched, QEvent* event)
{
    switch (event->type()) {
    case QEvent::MouseMove:
    case QEvent::MouseButtonPress:
    case QEvent::KeyPress:
    case QEvent::Wheel: {
        const bool wasAsleep = m_state == State::Sleeping;
        m_lastInput = m_clock.elapsed();
        if (wasAsleep)
            chooseBaseState();   // wakes up gently when you come back
        break;
    }
    default:
        break;
    }
    return QWidget::eventFilter(watched, event);
}
