#include "SoundPlayer.h"

#include <QAudioOutput>
#include <QFileInfo>
#include <QAudioDevice>
#include <QMediaDevices>
#include <QMediaPlayer>
#include <QUrl>

#include "data/DataStore.h"

SoundPlayer::SoundPlayer(DataStore* store, QObject* parent)
    : QObject(parent), m_store(store), m_player(new QMediaPlayer(this)), m_output(new QAudioOutput(this))
{
    m_player->setAudioOutput(m_output);
    // A user file that can't be decoded: same handling as a missing file.
    connect(m_player, &QMediaPlayer::errorOccurred, this, [this] {
        if (m_currentId.startsWith("file:"))
            fallBack(m_currentId);
    });
}

void SoundPlayer::fallBack(QString failedId)   // by value: m_currentId changes below
{
    // Start the built-in chime first, then report (a warning dialog may block).
    playUrl(QUrl("qrc:/sounds/chime.wav"), QString(), qRound(m_output->volume() * 100));
    emit playbackFailed(failedId);
}

void SoundPlayer::playUrl(const QUrl& url, const QString& userSoundId, int volume)
{
    m_currentId = userSoundId;
    m_player->stop();
    // Follow Windows' current default output (speakers, headphones...), even
    // if it changed while Focal was open.
    m_output->setDevice(QMediaDevices::defaultAudioOutput());
    m_output->setVolume(qBound(0, volume, 100) / 100.0f);
    m_player->setSource(url);
    m_player->play();
}

namespace {
// Built-in sounds (resources/sounds/<name>.wav) and their display names.
const QList<QPair<QString, QString>>& builtInSounds()
{
    static const QList<QPair<QString, QString>> sounds = {
        {"chime", "Chime"},       {"bell", "Deep bell"},    {"marimba", "Marimba"},
        {"digital", "Digital"},   {"kalimba", "Kalimba"},   {"harp", "Harp"},
        {"musicbox", "Music box"}, {"bowl", "Singing bowl"}, {"arcade", "Arcade"},
        {"droplets", "Droplets"}, {"doorbell", "Doorbell"}, {"piano", "Soft piano"},
    };
    return sounds;
}
} // namespace

QStringList SoundPlayer::builtInIds()
{
    QStringList ids;
    for (const auto& sound : builtInSounds())
        ids << "builtin:" + sound.first;
    return ids;
}

QString SoundPlayer::displayName(const QString& soundId)
{
    if (soundId.startsWith("builtin:")) {
        for (const auto& sound : builtInSounds())
            if ("builtin:" + sound.first == soundId)
                return sound.second;
        return soundId.mid(8);
    }
    // Imported files are named "sound-<original name>-<8 char id>.<ext>".
    QString base = QFileInfo(soundId.mid(5)).completeBaseName();
    if (base.startsWith("sound-"))
        base = base.mid(6);
    const int dash = base.lastIndexOf('-');
    return dash > 0 ? base.left(dash) : base;
}

void SoundPlayer::play(const QString& soundId, int volume)
{
    if (soundId.startsWith("file:")) {
        const QString path = m_store->mediaPath(soundId.mid(5));
        m_output->setVolume(qBound(0, volume, 100) / 100.0f);
        if (QFileInfo::exists(path))
            playUrl(QUrl::fromLocalFile(path), soundId, volume);
        else
            fallBack(soundId);   // the user's file was deleted
        return;
    }
    const QString name = soundId.startsWith("builtin:") ? soundId.mid(8) : QStringLiteral("chime");
    playUrl(QUrl("qrc:/sounds/" + name + ".wav"), QString(), volume);
}

void SoundPlayer::playAlarm()
{
    play(m_store->settings.alarmSound, m_store->settings.alarmVolume);
}
