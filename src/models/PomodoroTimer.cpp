#include "PomodoroTimer.h"

#include "data/DataStore.h"

PomodoroTimer::PomodoroTimer(DataStore* store, QObject* parent)
    : QObject(parent), m_store(store), m_sound(store)
{
    m_stageMs = configuredMs(m_stage);
    m_remainingAtStart = m_stageMs;

    m_timer.setInterval(100);
    connect(&m_timer, &QTimer::timeout, this, [this] {
        if (remainingMs() <= 0)
            finishStage(true);
        else
            emit ticked();
    });
    connect(m_store, &DataStore::changed, this, &PomodoroTimer::onSettingsChanged);
    connect(m_store, &DataStore::dataReset, this, &PomodoroTimer::resetAll);
}

void PomodoroTimer::resetAll()
{
    // After Erase / Reset to demo: nothing from before may be recorded later.
    m_timer.stop();
    m_state = State::Idle;
    m_stage = Stage::Focus;
    m_completedFocus = 0;
    m_intention.clear();
    m_stageMs = configuredMs(m_stage);
    m_remainingAtStart = m_stageMs;
    emit stateChanged();
}

QString PomodoroTimer::stageName() const
{
    switch (m_stage) {
    case Stage::Focus:      return tr("Focus");
    case Stage::ShortBreak: return tr("Short break");
    case Stage::LongBreak:  return tr("Long break");
    }
    return {};
}

qint64 PomodoroTimer::configuredMs(Stage stage) const
{
    const Settings& s = m_store->settings;
    int minutes = stage == Stage::Focus      ? s.focusMinutes
                : stage == Stage::ShortBreak ? s.shortBreakMinutes
                                             : s.longBreakMinutes;
    return qint64(minutes) * 60 * 1000;
}

qint64 PomodoroTimer::totalMs() const
{
    return m_stageMs;
}

qint64 PomodoroTimer::remainingMs() const
{
    if (m_state == State::Running)
        return qMax<qint64>(0, m_remainingAtStart - m_clock.elapsed());
    return m_remainingAtStart;
}

double PomodoroTimer::remainingFraction() const
{
    return m_stageMs > 0 ? double(remainingMs()) / double(m_stageMs) : 0.0;
}

int PomodoroTimer::sessionInCycle() const
{
    int n = qMax(1, m_store->settings.sessionsBeforeLongBreak);
    return m_completedFocus % n + 1;
}

QString PomodoroTimer::remainingText() const
{
    qint64 secs = (remainingMs() + 999) / 1000;   // round up so 00:00 means done
    return QString("%1:%2").arg(secs / 60, 2, 10, QChar('0')).arg(secs % 60, 2, 10, QChar('0'));
}

void PomodoroTimer::startOrPause()
{
    if (m_state == State::Running && remainingMs() <= 0) {
        finishStage(true);   // time ran out just before Pause was pressed
        return;
    }
    if (m_state == State::Running) {
        m_remainingAtStart = remainingMs();
        m_state = State::Paused;
        m_timer.stop();
    } else {
        m_clock.start();   // start() is valid on a fresh timer; restart() is not
        m_state = State::Running;
        m_timer.start();
    }
    emit stateChanged();
}

void PomodoroTimer::reset()
{
    m_timer.stop();
    m_state = State::Idle;
    m_stageMs = configuredMs(m_stage);   // Reset picks up new Settings
    m_remainingAtStart = m_stageMs;
    emit stateChanged();
}

void PomodoroTimer::skip()
{
    finishStage(false);   // skipping never counts as a completed focus block
}

void PomodoroTimer::finishStage(bool completed)
{
    m_timer.stop();
    const bool wasFocus = m_stage == Stage::Focus;

    if (wasFocus && completed) {
        ++m_completedFocus;
        FocusSession session;
        session.end = QDateTime::currentDateTime();
        session.minutes = int(m_stageMs / 60000);   // the duration actually timed
        session.label = m_intention.trimmed().isEmpty() ? tr("Focus session") : m_intention.trimmed();
        m_store->focusSessions.append(session);
        m_store->addStars(StarsPerAction, tr("Focus session complete"));
    }
    if (completed && m_store->settings.soundEnabled)
        m_sound.playAlarm();

    // Pick the next stage: every N completed focus blocks earn a long break.
    if (wasFocus) {
        int n = qMax(1, m_store->settings.sessionsBeforeLongBreak);
        m_stage = (completed && m_completedFocus % n == 0) ? Stage::LongBreak : Stage::ShortBreak;
    } else {
        m_stage = Stage::Focus;
    }
    m_state = State::Idle;
    m_stageMs = configuredMs(m_stage);
    m_remainingAtStart = m_stageMs;

    if (wasFocus && completed)
        m_store->commit();   // also emits changed() so streak/today views refresh
    emit stateChanged();
}

void PomodoroTimer::onSettingsChanged()
{
    // New durations apply to a stage that has not started yet; a running or
    // paused stage keeps the duration it began with.
    if (m_state == State::Idle && m_stageMs != configuredMs(m_stage)) {
        m_stageMs = configuredMs(m_stage);
        m_remainingAtStart = m_stageMs;
        emit stateChanged();
    }
}
