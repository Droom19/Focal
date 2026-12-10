#pragma once

#include <QObject>
#include <QStringList>
#include <QUrl>

class DataStore;
class QAudioOutput;
class QMediaPlayer;

// Plays the Pomodoro alarm: one of the built-in sounds or a sound file the
// user added (MP3, WAV, OGG, M4A...). Sound ids look like "builtin:chime"
// or "file:<name in the media folder>".
class SoundPlayer : public QObject {
    Q_OBJECT
public:
    explicit SoundPlayer(DataStore* store, QObject* parent = nullptr);

    void play(const QString& soundId, int volume);   // volume 0-100
    void playAlarm();                                // uses the current Settings

    static QStringList builtInIds();
    static QString displayName(const QString& soundId);

signals:
    void playbackFailed(const QString& soundId);   // a user file couldn't be played

private:
    void playUrl(const QUrl& url, const QString& userSoundId, int volume);
    void fallBack(QString failedId);   // play the chime, then emit playbackFailed

    DataStore* m_store;
    QString m_currentId;   // the user sound being played, if any
    QMediaPlayer* m_player;
    QAudioOutput* m_output;
};
