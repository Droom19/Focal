#pragma once

#include <QElapsedTimer>
#include <QObject>
#include <QTimer>

#include "SoundPlayer.h"

class DataStore;

// Pomodoro state machine (Focus -> Short break -> Focus ... -> Long break).
// Shared by the Today hub and the Study > Pomodoro screen so both show the
// same running timer. Completed focus blocks are saved to the DataStore.
class PomodoroTimer : public QObject {
    Q_OBJECT
public:
    enum class Stage { Focus, ShortBreak, LongBreak };
    enum class State { Idle, Running, Paused };

    explicit PomodoroTimer(DataStore* store, QObject* parent = nullptr);

    Stage stage() const { return m_stage; }
    State state() const { return m_state; }
    QString stageName() const;
    qint64 remainingMs() const;
    qint64 totalMs() const;
    double remainingFraction() const;   // 1.0 = full stage left, 0.0 = done
    int sessionInCycle() const;         // 1-based number of the current focus block
    QString remainingText() const;      // "24:59"

    QString intention() const { return m_intention; }
    void setIntention(const QString& text) { m_intention = text; }

public slots:
    void startOrPause();   // Start -> Pause -> Resume
    void reset();
    void skip();
    void resetAll();       // back to the first focus block, no intention
    // Focal is closing: record the focus time of the block in progress.
    void recordProgressOnQuit();

signals:
    void ticked();          // ~10 times per second while running
    void stateChanged();    // stage or running state changed

private:
    void finishStage(bool completed);
    void onSettingsChanged();
    // Focus time tracking (independent of the candle reward):
    qint64 focusedMs() const;          // running time of this focus block, pauses excluded
    void checkpoint();                 // writes the block in progress to disk
    bool recordFocus(bool completed);  // ends the block in history; true if data changed
    qint64 configuredMs(Stage stage) const;   // duration from current Settings

    DataStore* m_store;
    Stage m_stage = Stage::Focus;
    State m_state = State::Idle;
    qint64 m_stageMs = 0;           // duration fixed when the stage began
    qint64 m_remainingAtStart = 0;  // remaining ms when the clock (re)started
    QElapsedTimer m_clock;
    QTimer m_timer;
    QTimer m_checkpointTimer;   // every 30 s while a focus block runs
    int m_completedFocus = 0;
    QString m_intention;
    SoundPlayer m_sound;
};
