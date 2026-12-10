#pragma once

#include <QJsonArray>
#include <QJsonObject>
#include <QString>
#include <QStringList>

// User preferences, edited in the Settings dialog and during onboarding.
struct Settings {
    QString userName;
    int dailyGoalMinutes = 50;
    int focusMinutes = 25;
    int shortBreakMinutes = 5;
    int longBreakMinutes = 15;
    int sessionsBeforeLongBreak = 4;
    bool soundEnabled = true;
    QString alarmSound = "builtin:chime";   // "builtin:<name>" or "file:<media file name>"
    int alarmVolume = 70;                   // 0-100
    QString alarmDevice;                    // audio output id; empty = Windows' default output
    QStringList customSounds;               // user sounds, file names in the media folder
    QString uiMode = "minimal";             // "minimal" (light, calm) or "groovy" (dark, vibrant)
    int interfaceScale = 100;               // percent; enlarges the whole UI (applied at startup)
    bool onboarded = false;

    bool groovy() const { return uiMode == "groovy"; }

    QJsonObject toJson() const
    {
        return {{"userName", userName},
                {"dailyGoalMinutes", dailyGoalMinutes},
                {"focusMinutes", focusMinutes},
                {"shortBreakMinutes", shortBreakMinutes},
                {"longBreakMinutes", longBreakMinutes},
                {"sessionsBeforeLongBreak", sessionsBeforeLongBreak},
                {"soundEnabled", soundEnabled},
                {"alarmSound", alarmSound},
                {"alarmVolume", alarmVolume},
                {"alarmDevice", alarmDevice},
                {"customSounds", QJsonArray::fromStringList(customSounds)},
                {"uiMode", uiMode},
                {"interfaceScale", interfaceScale},
                {"onboarded", onboarded}};
    }

    static Settings fromJson(const QJsonObject& o)
    {
        // Values are clamped to the same ranges the Settings dialog allows,
        // so a hand-edited or damaged file can never break the app.
        Settings s;
        s.userName = o["userName"].toString();
        s.dailyGoalMinutes = qBound(5, o["dailyGoalMinutes"].toInt(50), 600);
        s.focusMinutes = qBound(1, o["focusMinutes"].toInt(25), 180);
        s.shortBreakMinutes = qBound(1, o["shortBreakMinutes"].toInt(5), 60);
        s.longBreakMinutes = qBound(1, o["longBreakMinutes"].toInt(15), 90);
        s.sessionsBeforeLongBreak = qBound(1, o["sessionsBeforeLongBreak"].toInt(4), 12);
        s.soundEnabled = o["soundEnabled"].toBool(true);
        s.alarmSound = o["alarmSound"].toString(s.alarmSound);
        s.alarmVolume = qBound(0, o["alarmVolume"].toInt(70), 100);
        s.alarmDevice = o["alarmDevice"].toString();
        s.uiMode = o["uiMode"].toString() == "groovy" ? "groovy" : "minimal";
        s.interfaceScale = qBound(90, o["interfaceScale"].toInt(100), 200);
        for (const QJsonValue& v : o["customSounds"].toArray())
            s.customSounds << v.toString();
        s.onboarded = o["onboarded"].toBool(false);
        return s;
    }
};
