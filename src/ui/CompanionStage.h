#pragma once

#include <QElapsedTimer>
#include <QPixmap>
#include <QTimer>
#include <QWidget>

#include "models/CompanionPack.h"

class DataStore;
class PomodoroTimer;

// An animated character living in the free space of the sidebar, between the
// navigation and the profile bar, so it never covers anything clickable.
//
// Behaviour is a small state machine with priorities:
//   one-shot actions  CELEBRATING, REACTING (click)  > SPECIAL, JUMPING
//   base states       STUDYING (focus running), SITTING (break),
//                     SLEEPING (no input for a while), IDLE / WALKING / RUNNING
// A one-shot plays to its end, then the base state for the current context
// takes over again. It never scolds: rest and absence only lead to sleeping.
class CompanionStage : public QWidget {
    Q_OBJECT
public:
    CompanionStage(DataStore* store, PomodoroTimer* timer, const CompanionPack& pack, QWidget* parent = nullptr);
    ~CompanionStage() override;

    enum class State { Idle, Walking, Running, Jumping, Sitting, Sleeping, Studying,
                       Celebrating, Reacting, Special };

    void celebrate();       // a task, habit or candle was completed
    void celebrateGoal();   // the daily focus goal was reached
    State state() const { return m_state; }

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    static QString animationFor(State s);
    static int priority(State s);
    static bool isOneShot(State s);

    void play(State s, int minMs = 0);   // one-shot or base state
    void tick();
    void chooseBaseState();
    void applySettings();
    QRect spriteRect() const;
    const CompanionAnimation& currentAnimation() const;

    DataStore* m_store;
    PomodoroTimer* m_timer;
    CompanionPack m_pack;
    QImage m_atlas;          // full size, kept to rescale when the size setting changes
    QPixmap m_scaled;        // atlas at display size
    QSize m_cell;            // one cell at display size
    double m_scale = 1.0;
    int m_sizeSetting = 0;

    State m_state = State::Idle;
    QString m_anim = "idle";
    qint64 m_stateStart = 0;
    qint64 m_stateEnds = 0;  // base states: when to choose again
    qint64 m_nextBlink = 0;
    bool m_blinking = false;
    double m_x = -1;         // feet position, in widget coordinates
    double m_targetX = 0;
    bool m_facingRight = true;

    QTimer m_tick;
    QElapsedTimer m_clock;
    qint64 m_lastTick = 0;
    qint64 m_lastInput = 0;
};
