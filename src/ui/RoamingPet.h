#pragma once

#include <QElapsedTimer>
#include <QTimer>
#include <QWidget>

#include "PetArt.h"

class QLabel;

// The companion chosen in the Rewards shop. It lives in a free "pet lane"
// along the bottom of the window (see Theme::PetLane), so it never covers
// anything the user needs to click or read. A small state machine gives
// each animal its own personality: it wanders, sits, naps, follows the
// cursor along the lane, celebrates earned stars and can be dragged.
class RoamingPet : public QWidget {
    Q_OBJECT
public:
    // area: the window's central widget; laneLeft: where the lane starts (x).
    RoamingPet(const QString& petId, const QString& petName, QWidget* area, int laneLeft);

    void say(const QString& text, int durationMs = 4500);
    void celebrate(const QString& text);   // jump + happy face + message

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    enum class State { Idle, Walk, Sit, Sleep, Chase, Flee, Held, Jump, Wave, Stretch };

    // What makes each animal feel different.
    struct Personality {
        double speed;      // walking speed, px per second
        double chase;      // chance to follow a nearby cursor
        double flee;       // chance to scurry away from a nearby cursor
        double sleepy;     // how often it sits and naps
        bool hops;         // moves by hopping (bunny)
        QStringList lines; // things it likes to say
    };
    static Personality personalityFor(const QString& petId);

    void tick();
    void chooseNextState();
    void enter(State state, int minMs = 0, int maxMs = 0);
    void reactToCursor(double cursorX);
    void moveToX(double x);
    double minX() const;
    double maxX() const;
    double laneY() const;
    void placeBubble();
    QString randomLine() const;

    QWidget* m_area;
    int m_laneLeft;
    QString m_petId;
    Personality m_traits;
    PetArt::Pose m_pose;

    State m_state = State::Idle;
    qint64 m_stateEnds = 0;
    double m_x = 0;           // left edge inside the area
    double m_targetX = 0;
    bool m_facingRight = false;
    double m_lift = 0;        // jump / hop height in px
    qint64 m_jumpStart = 0;
    qint64 m_happyUntil = 0;
    qint64 m_blushUntil = 0;
    qint64 m_cheerUntil = 0;
    double m_earTwitchAt = 0;   // seconds; next ear twitch
    qint64 m_reactCooldown = 0;
    qint64 m_nextTip = 0;

    QPoint m_pressGlobal;
    double m_grabOffsetX = 0;
    bool m_pressed = false;

    QLabel* m_bubble;
    qint64 m_bubbleUntil = 0;
    QTimer m_timer;
    QElapsedTimer m_clock;
    qint64 m_lastTick = 0;
};
