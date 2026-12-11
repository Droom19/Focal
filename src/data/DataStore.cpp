#include "DataStore.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSaveFile>
#include <QStandardPaths>
#include <QThread>
#include <QUuid>

#include "Theme.h"

namespace {

template <typename T>
QJsonArray toArray(const QList<T>& items)
{
    QJsonArray arr;
    for (const T& item : items)
        arr.append(item.toJson());
    return arr;
}

template <typename T>
QList<T> fromArray(const QJsonValue& value)
{
    QList<T> items;
    for (const QJsonValue& v : value.toArray())
        items.append(T::fromJson(v.toObject()));
    return items;
}

} // namespace

DataStore::DataStore(QObject* parent) : QObject(parent)
{
    // Changes that couldn't be saved (full disk, locked file...) stay pending
    // and are retried quietly until a save works.
    m_retry.setInterval(15 * 1000);
    connect(&m_retry, &QTimer::timeout, this, [this] { save(false); });
}

namespace {
QString dataFilePath()
{
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(dir);
    return dir + "/focal-data.json";
}
} // namespace

QString DataStore::filePath() const
{
    return dataFilePath();
}

int DataStore::savedInterfaceScale()
{
    QFile file(dataFilePath());
    if (!file.open(QIODevice::ReadOnly))
        return 100;
    const QJsonObject root = QJsonDocument::fromJson(file.readAll()).object();
    return Settings::fromJson(root["settings"].toObject()).interfaceScale;
}

DataStore::LoadResult DataStore::load()
{
    const QString path = filePath();
    m_saveDisabled = false;   // a retry starts fresh
    if (!QFile::exists(path))
        return LoadResult::Missing;

    // Another program (antivirus, OneDrive, a copy of Focal that is closing)
    // can hold the file for a moment, so try for a few seconds before
    // deciding it is unreadable or damaged.
    bool opened = false;
    QJsonParseError error;
    QJsonDocument doc;
    bool looksLikeFocal = false;
    for (int attempt = 0; attempt < 10; ++attempt) {
        if (attempt > 0)
            QThread::msleep(300);
        QFile file(path);
        opened = file.open(QIODevice::ReadOnly);
        if (!opened)
            continue;
        doc = QJsonDocument::fromJson(file.readAll(), &error);
        // Valid JSON isn't enough: it must look like a Focal save (version
        // number and a settings object).
        const QJsonObject root = doc.object();
        looksLikeFocal = error.error == QJsonParseError::NoError && doc.isObject()
                         && root["version"].isDouble() && root["settings"].isObject();
        if (looksLikeFocal)
            break;
    }
    if (!opened) {
        m_saveDisabled = true;
        return LoadResult::Unreadable;
    }
    if (!looksLikeFocal) {   // damaged: back it up before anything replaces it
        // Only replace the damaged file once a backup copy really exists.
        // A new, uniquely named backup: older recovery copies are never deleted.
        const QString backup = path + QDateTime::currentDateTime().toString("'.bak-'yyyyMMdd-HHmmss-")
                               + newId().left(6);   // unique even within the same second
        m_backupPath = backup;
        if (!QFile::copy(path, backup)) {
            m_saveDisabled = true;
            return LoadResult::Unreadable;
        }
        return LoadResult::Corrupt;
    }
    fromJson(doc.object());
    return LoadResult::Loaded;
}

bool DataStore::save(bool notifyOnFailure)
{
    // Saves made after an edit count as a new revision of the data; quiet
    // retries (notifyOnFailure = false) re-save the same revision.
    if (notifyOnFailure)
        ++m_revision;
    if (m_ephemeral) {   // guest session: everything stays in memory, nothing is written
        m_unsaved = false;
        return true;
    }
    if (m_saveDisabled) {   // protecting an unreadable file: changes stay pending
        m_unsaved = true;
        if (notifyOnFailure)
            emit saveFailed(filePath());
        return false;
    }
    QSaveFile file(filePath());   // writes to a temp file, then swaps atomically
    const QByteArray bytes = QJsonDocument(toJson()).toJson(QJsonDocument::Indented);
    const bool ok = file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size()
                    && file.commit();
    m_unsaved = !ok;
    if (ok) {
        m_retry.stop();
    } else {
        if (!m_retry.isActive())
            m_retry.start();
        if (notifyOnFailure)
            emit saveFailed(filePath());
    }
    return ok;
}

void DataStore::restoreUnsavedState(bool unsaved)
{
    m_unsaved = unsaved;
    if (!unsaved)
        m_retry.stop();
}

QString DataStore::exportBackup(const QString& parentFolder) const
{
    // A brand-new folder (exclusive mkdir fails if it already exists), so the
    // live data file can never be overwritten.
    QDir parent(parentFolder);
    const QString name = "Focal backup " + QDateTime::currentDateTime().toString("yyyy-MM-dd HH-mm-ss");
    if (!parent.mkdir(name))
        return {};
    const QString folder = parent.filePath(name);
    QDir out(folder);
    auto fail = [&out] { out.removeRecursively(); return QString(); };   // no half-made backups
    if (!out.mkdir("media"))
        return fail();

    // 1) Media first: every image and sound it refers to must copy, or it fails.
    QStringList media = settings.customSounds;
    media << profile.avatarFile << profile.bannerFile;
    media.removeAll(QString());
    media.removeDuplicates();
    for (const QString& file : media)
        if (!QFile::copy(mediaPath(file), folder + "/media/" + file))
            return fail();

    // 2) The data file last, atomically: a backup with JSON is a complete backup.
    QSaveFile file(folder + "/focal-data.json");
    const QByteArray bytes = QJsonDocument(toJson()).toJson(QJsonDocument::Indented);
    if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size() || !file.commit())
        return fail();
    return folder;
}

bool DataStore::commit()
{
    const bool saved = save();
    emit changed();
    return saved;
}

void DataStore::clearAll()
{
    focusSessions.clear();
    decks.clear();
    habits.clear();
    deepWork.clear();
    activeDeepWork.reset();   // a session started before the reset doesn't carry over
    activeFocus.reset();
    tasks.clear();
    categories.clear();
    rewards = Rewards();
    addDefaultCategories();
    emit dataReset();   // e.g. the Pomodoro drops the block in progress
}

QString DataStore::mediaDir() const
{
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/media";
    QDir().mkpath(dir);
    return dir;
}

QString DataStore::mediaPath(const QString& fileName) const
{
    return fileName.isEmpty() ? QString() : mediaDir() + "/" + fileName;
}

QString DataStore::importMedia(const QString& sourcePath, const QString& prefix)
{
    const QString suffix = QFileInfo(sourcePath).suffix().toLower();
    const QString name = QString("%1-%2.%3").arg(prefix, newId().left(8), suffix);
    return QFile::copy(sourcePath, mediaPath(name)) ? name : QString();
}

void DataStore::removeMedia(const QString& fileName)
{
    if (!fileName.isEmpty())
        QFile::remove(mediaPath(fileName));
}

void DataStore::addStars(int delta, const QString& reason)
{
    rewards.stars = qMax(0, rewards.stars + delta);
    if (delta > 0)
        rewards.totalEarned += delta;
    emit starsEarned(delta, reason);
}

void DataStore::setTaskDone(const QString& taskId, const QDate& day, bool done)
{
    for (PlannerTask& t : tasks) {
        if (t.id != taskId || t.isDoneOn(day) == done)
            continue;
        t.setDoneOn(day, done);
        if (done)
            awardOnce("task:" + t.id + ":" + day.toString(Qt::ISODate), tr("Task done: %1").arg(t.title));
    }
    commit();
}

void DataStore::toggleHabit(const QString& habitId, const QDate& day)
{
    for (Habit& h : habits) {
        if (h.id != habitId)
            continue;
        h.toggle(day);
        if (h.isDone(day))
            awardOnce("habit:" + h.id + ":" + day.toString(Qt::ISODate), tr("Habit: %1").arg(h.name));
    }
    commit();
}

void DataStore::awardOnce(const QString& key, const QString& reason)
{
    // Each task/habit day pays out only once, even if unchecked and checked again.
    if (rewards.credited.contains(key))
        return;
    rewards.credited.insert(key);
    addStars(StarsPerAction, reason);
}

bool DataStore::buyReward(const QString& itemId)
{
    const RewardItem* item = findReward(itemId);
    if (!item || rewards.owns(itemId) || rewards.stars < item->price)
        return false;
    rewards.stars -= item->price;
    rewards.owned << itemId;
    commit();
    return true;
}

void DataStore::addDefaultCategories()
{
    categories = {{newId(), "Class", Theme::Swatches[0]},
                  {newId(), "Work", Theme::Swatches[2]},
                  {newId(), "Personal", Theme::Swatches[1]}};
}

void DataStore::checkpointFocus(const FocusSession& progress)
{
    activeFocus = progress;
    save(false);   // quiet: a failed save stays pending and is retried
}

bool DataStore::recordActiveFocus(bool completed)
{
    if (!activeFocus)
        return false;
    FocusSession s = *activeFocus;
    activeFocus.reset();
    bool known = false;   // the same block must never be counted twice
    for (const FocusSession& f : focusSessions)
        known = known || (!s.id.isEmpty() && f.id == s.id);
    if (!known && s.seconds >= MinRecordedFocusSeconds) {
        s.completed = completed;
        if (s.id.isEmpty())
            s.id = newId();
        focusSessions.append(s);
    }
    return true;
}

QMap<QDate, int> DataStore::focusMinutesByDay() const
{
    // Seconds are summed per day first, so short partial blocks add up.
    QMap<QDate, int> seconds;
    for (const FocusSession& s : focusSessions)
        seconds[s.end.date()] += s.seconds;
    for (const DeepWorkSession& s : deepWork)
        seconds[s.start.date()] += s.minutes * 60;
    QMap<QDate, int> minutes;
    for (auto it = seconds.cbegin(); it != seconds.cend(); ++it)
        minutes[it.key()] = it.value() / 60;
    return minutes;
}

int DataStore::focusMinutesOn(const QDate& day) const
{
    return focusMinutesByDay().value(day);
}

int DataStore::currentStreak() const
{
    const QMap<QDate, int> minutes = focusMinutesByDay();
    const int goal = settings.dailyGoalMinutes;
    QDate day = QDate::currentDate();
    if (minutes.value(day) < goal)   // today still in progress: streak stays alive
        day = day.addDays(-1);
    int streak = 0;
    while (minutes.value(day) >= goal) {
        ++streak;
        day = day.addDays(-1);
    }
    return streak;
}

int DataStore::bestStreak() const
{
    const QMap<QDate, int> minutes = focusMinutesByDay();
    int best = 0, run = 0;
    QDate previous;
    const QDate today = QDate::currentDate();
    for (auto it = minutes.cbegin(); it != minutes.cend(); ++it) {
        if (it.key() > today)   // ignore sessions dated in the future (wrong clock)
            break;
        if (it.value() < settings.dailyGoalMinutes) {
            run = 0;
            continue;
        }
        run = (previous.isValid() && previous.addDays(1) == it.key() && run > 0) ? run + 1 : 1;
        previous = it.key();
        best = qMax(best, run);
    }
    return best;
}

QList<const PlannerTask*> DataStore::tasksOn(const QDate& day) const
{
    QList<const PlannerTask*> result;
    for (const PlannerTask& t : tasks)
        if (t.occursOn(day))
            result.append(&t);
    // Timed tasks first (by time), then untimed tasks by title.
    std::sort(result.begin(), result.end(), [](const PlannerTask* a, const PlannerTask* b) {
        if (a->time.isValid() != b->time.isValid())
            return a->time.isValid();
        if (a->time != b->time)
            return a->time < b->time;
        return a->title.localeAwareCompare(b->title) < 0;
    });
    return result;
}

int DataStore::pendingTasksOn(const QDate& day) const
{
    int n = 0;
    for (const PlannerTask& t : tasks)
        n += t.occursOn(day) && !t.isDoneOn(day);
    return n;
}

QList<DataStore::Occurrence> DataStore::pendingOccurrences(const QDate& today, int overdueDays,
                                                           int aheadDays) const
{
    QList<Occurrence> result;
    for (int offset = -overdueDays; offset <= aheadDays; ++offset) {
        const QDate day = today.addDays(offset);
        for (const PlannerTask* t : tasksOn(day)) {
            if (t->isDoneOn(day) || (day < today && t->repeat != Repeat::None))
                continue;
            result.append({day, t});
        }
    }
    return result;
}

Category DataStore::categoryById(const QString& id) const
{
    for (const Category& c : categories)
        if (c.id == id)
            return c;
    return {QString(), "No category", Theme::TextMuted};
}

QString DataStore::newId()
{
    return QUuid::createUuid().toString(QUuid::WithoutBraces);
}

QJsonObject DataStore::toJson() const
{
    QJsonObject root{{"version", 1},
            {"settings", settings.toJson()},
            {"focusSessions", toArray(focusSessions)},
            {"decks", toArray(decks)},
            {"habits", toArray(habits)},
            {"deepWork", toArray(deepWork)},
            {"categories", toArray(categories)},
            {"tasks", toArray(tasks)},
            {"rewards", rewards.toJson()},
            {"profile", profile.toJson()}};
    if (activeFocus)
        root["activeFocus"] = activeFocus->toJson();
    return root;
}

void DataStore::fromJson(const QJsonObject& root)
{
    settings = Settings::fromJson(root["settings"].toObject());
    focusSessions = fromArray<FocusSession>(root["focusSessions"]);
    activeFocus.reset();
    if (root["activeFocus"].isObject())   // Focal closed unexpectedly mid-block
        activeFocus = FocusSession::fromJson(root["activeFocus"].toObject());
    decks = fromArray<Deck>(root["decks"]);
    habits = fromArray<Habit>(root["habits"]);
    deepWork = fromArray<DeepWorkSession>(root["deepWork"]);
    categories = fromArray<Category>(root["categories"]);
    tasks = fromArray<PlannerTask>(root["tasks"]);
    rewards = Rewards::fromJson(root["rewards"].toObject());
    // Saves from before per-day credits existed: treat everything already done
    // as paid, so unchecking and checking it again can't pay out a second time.
    if (!root["rewards"].toObject().contains("credited")) {
        for (const PlannerTask& t : tasks)
            for (const QDate& d : t.completed)
                rewards.credited.insert("task:" + t.id + ":" + d.toString(Qt::ISODate));
        for (const Habit& h : habits)
            for (const QDate& d : h.doneDays)
                rewards.credited.insert("habit:" + h.id + ":" + d.toString(Qt::ISODate));
    }
    profile = Profile::fromJson(root["profile"].toObject());
}
