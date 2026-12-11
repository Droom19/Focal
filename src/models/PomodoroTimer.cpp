#include "PomodoroTimer.h"

#include <QThread>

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
    m_checkpointTimer.setInterval(30 * 1000);
    // Precise: a coarse timer may fire early, and a checkpoint at 59 s would be
    // below the 60 s minimum and dropped if Focal then crashed.
    m_checkpointTimer.setTimerType(Qt::PreciseTimer);
    connect(&m_checkpointTimer, &QTimer::timeout, this, &PomodoroTimer::checkpoint);
    connect(m_store, &DataStore::changed, this, &PomodoroTimer::onSettingsChanged);
    connect(m_store, &DataStore::dataReset, this, &PomodoroTimer::resetAll);
}

void PomodoroTimer::resetAll()
{
    // After Erase / Reset to demo: nothing from before may be recorded later
    // (DataStore::clearAll already dropped the block in progress).
    m_timer.stop();
    m_checkpointTimer.stop();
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
        m_checkpointTimer.stop();
        checkpoint();   // the paused time is not counted, the time before it is kept
    } else {
        if (m_stage == Stage::Focus && !m_store->activeFocus) {   // a new focus block begins
            FocusSession block;
            block.id = DataStore::newId();
            block.start = QDateTime::currentDateTime();
            m_store->activeFocus = block;
        }
        m_clock.start();   // start() is valid on a fresh timer; restart() is not
        m_state = State::Running;
        m_timer.start();
        if (m_stage == Stage::Focus)
            m_checkpointTimer.start();
    }
    emit stateChanged();
}

qint64 PomodoroTimer::focusedMs() const
{
    return m_stage == Stage::Focus ? qMax<qint64>(0, m_stageMs - remainingMs()) : 0;
}

void PomodoroTimer::checkpoint()
{
    if (m_stage != Stage::Focus || !m_store->activeFocus)
        return;
    FocusSession progress = *m_store->activeFocus;
    progress.seconds = int(focusedMs() / 1000);
    progress.end = QDateTime::currentDateTime();
    progress.label = m_intention.trimmed().isEmpty() ? tr("Focus session") : m_intention.trimmed();
    m_store->checkpointFocus(progress);
}

bool PomodoroTimer::recordFocus(bool completed)
{
    m_checkpointTimer.stop();
    if (m_stage != Stage::Focus || !m_store->activeFocus)
        return false;
    FocusSession& block = *m_store->activeFocus;
    block.seconds = int((completed ? m_stageMs : focusedMs()) / 1000);
    block.end = QDateTime::currentDateTime();
    block.label = m_intention.trimmed().isEmpty() ? tr("Focus session") : m_intention.trimmed();
    return m_store->recordActiveFocus(completed);
}

void PomodoroTimer::recordProgressOnQuit()
{
    if (!recordFocus(false))
        return;
    // The event loop has stopped, so the usual 15 s retry can't run: try a few
    // times in case the file is locked for a moment (antivirus, OneDrive).
    for (int attempt = 0; attempt < 10 && !m_store->save(false); ++attempt)
        QThread::msleep(300);
}

void PomodoroTimer::reset()
{
    // Ending a focus block early still counts the time already focused.
    if (recordFocus(false))
        m_store->commit();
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

    // Time is recorded for every focus block (Skip included); only a candle
    // that burned all the way down counts as completed and earns stars.
    const bool recorded = recordFocus(completed);
    if (wasFocus && completed) {
        ++m_completedFocus;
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

    if (recorded || (wasFocus && completed))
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
