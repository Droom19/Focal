#pragma once

#include <optional>

#include <QElapsedTimer>
#include <QList>
#include <QMap>
#include <QObject>
#include <QTimer>

#include "models/DeepWorkSession.h"
#include "models/Flashcard.h"
#include "models/FocusSession.h"
#include "models/Habit.h"
#include "models/PlannerTask.h"
#include "models/Profile.h"
#include "models/Rewards.h"
#include "models/Settings.h"

// Owns all of Focal's data and persists it as one JSON file in the user's
// AppData folder. Screens edit the public lists, then call commit() to save
// and notify every other screen through the changed() signal.
class DataStore : public QObject {
    Q_OBJECT
public:
    explicit DataStore(QObject* parent = nullptr);

    enum class LoadResult {
        Loaded,      // data read successfully
        Missing,     // first run: no file yet
        Corrupt,     // invalid JSON; the file was moved to a .bak copy first
        Unreadable,  // exists but can't be read or backed up: saving is disabled
    };
    LoadResult load();
    // Emits saveFailed() on error (unless notifyOnFailure is false); failed
    // changes are kept and retried every 15 s.
    bool save(bool notifyOnFailure = true);
    bool hasUnsavedChanges() const { return m_unsaved; }
    // After rolling back a failed edit: put the "unsaved" flag back as it was.
    void restoreUnsavedState(bool unsaved);
    // Rescue copy: writes the data and its media into a NEW folder inside
    // parentFolder; returns that folder, or an empty string on failure.
    QString exportBackup(const QString& parentFolder) const;
    bool savingDisabled() const { return m_saveDisabled; }
    // Guest session: a one-time try-out. Saving "succeeds" but writes nothing,
    // so the real data file (if any) is never touched.
    void setEphemeral(bool on) { m_ephemeral = on; }
    bool ephemeral() const { return m_ephemeral; }
    int revision() const { return m_revision; }   // grows with every edit that is saved
    bool commit();                 // save() + emit changed(); returns whether the save worked
    QString filePath() const;
    // Reads only the saved "interface size" (used before the app object exists).
    static int savedInterfaceScale();

    void clearAll();               // wipes data, keeps the user's settings and profile

    // ---- Profile images (avatar, banner) --------------------------------------
    // Images are copied into mediaDir() so they survive if the original moves.
    QString mediaDir() const;
    QString mediaPath(const QString& fileName) const;   // empty name -> empty path
    QString importMedia(const QString& sourcePath, const QString& prefix);   // returns new file name
    void removeMedia(const QString& fileName);
    void addDefaultCategories();

    // ---- Actions that also award stars (+25, once per task/habit day) ---------
    void addStars(int delta, const QString& reason);   // does not save
    void awardOnce(const QString& key, const QString& reason);
    void setTaskDone(const QString& taskId, const QDate& day, bool done);
    void toggleHabit(const QString& habitId, const QDate& day);
    bool buyReward(const QString& itemId);              // false if not enough stars

    // ---- Focus time (Pomodoro) --------------------------------------------------
    // Time tracking is separate from the candle reward: any block with at least
    // this much real focus is recorded, finished or not.
    static constexpr int MinRecordedFocusSeconds = 60;
    // Stores the block in progress and saves quietly, so a crash or power cut
    // loses at most one checkpoint interval.
    void checkpointFocus(const FocusSession& progress);
    // Moves the block in progress into focusSessions (if long enough and not
    // already recorded) and clears it. Does not save. Returns true if there
    // was a block in progress, i.e. the data changed.
    bool recordActiveFocus(bool completed);

    // ---- Queries ------------------------------------------------------------
    QMap<QDate, int> focusMinutesByDay() const;  // Pomodoro + Deep Work
    int focusMinutesOn(const QDate& day) const;
    int currentStreak() const;
    int bestStreak() const;
    QList<const PlannerTask*> tasksOn(const QDate& day) const;
    int pendingTasksOn(const QDate& day) const;
    // Unfinished task days, oldest first: one-off tasks overdue up to
    // overdueDays back (a missed repeat is not "overdue"), then every task
    // from today up to aheadDays ahead.
    struct Occurrence { QDate day; const PlannerTask* task; };
    QList<Occurrence> pendingOccurrences(const QDate& today, int overdueDays = 60, int aheadDays = 7) const;
    Category categoryById(const QString& id) const;   // falls back to "No category"
    static QString newId();

    // ---- Data -----------------------------------------------------------------
    Settings settings;
    QList<FocusSession> focusSessions;
    QList<Deck> decks;
    QList<Habit> habits;
    QList<DeepWorkSession> deepWork;
    QList<Category> categories;
    QList<PlannerTask> tasks;
    Rewards rewards;
    Profile profile;

    // A Deep Work session in progress (not saved to disk). Kept here, outside
    // the window, so it survives the window being rebuilt.
    struct ActiveDeepWork {
        QDateTime start;          // wall clock, for the history entry
        QElapsedTimer elapsed;    // monotonic: unaffected by system clock changes
        QString intention;
    };
    std::optional<ActiveDeepWork> activeDeepWork;
    // The Pomodoro focus block in progress (saved to disk; see checkpointFocus).
    std::optional<FocusSession> activeFocus;

    QString backupPath() const { return m_backupPath; }   // set when a damaged file was backed up

signals:
    void changed();
    void starsEarned(int delta, const QString& reason);   // delta may be negative
    void saveFailed(const QString& path);
    void dataReset();   // Erase all data / Reset to demo data

private:
    bool m_saveDisabled = false;   // protects a file we couldn't read
    bool m_ephemeral = false;      // guest session: never writes
    bool m_unsaved = false;        // the last save failed
    int m_revision = 0;
    QTimer m_retry;
    QString m_backupPath;
    QJsonObject toJson() const;
    void fromJson(const QJsonObject& root);
};
