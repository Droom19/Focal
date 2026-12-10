#pragma once

#include <QFrame>

#include "models/Profile.h"

class AvatarWidget;
class BannerWidget;
class DataStore;
class QHBoxLayout;
class QLabel;

// Everything the profile card displays. Built from the store, or from the
// unsaved values in the Edit profile dialog (live preview).
struct ProfileView {
    QString name, handle, note, bio;
    Presence presence = Presence::Online;
    QColor nameColor;
    QString avatarPath, bannerPath;   // absolute paths (may be empty)

    static ProfileView fromStore(const DataStore& store);
};

// Profile card: banner, overlapping avatar with presence dot, a note bubble,
// colored name, badges earned in the app, bio, stats and (optionally) actions.
class ProfileCard : public QFrame {
    Q_OBJECT
public:
    // live = follow the store; otherwise call setView() (preview mode).
    ProfileCard(DataStore* store, bool live, bool withActions, QWidget* parent = nullptr);
    void setView(const ProfileView& view);

signals:
    void editProfileRequested();
    void rewardsRequested();
    void settingsRequested();
    void actionTriggered();   // any action button (used to close the popup)

private:
    void refreshStats();

    DataStore* m_store;
    BannerWidget* m_banner;
    AvatarWidget* m_avatar;
    QLabel* m_note;
    QLabel* m_name;
    QLabel* m_handle;
    QHBoxLayout* m_badges;
    QLabel* m_bio;
    QLabel* m_since;
    QLabel* m_statStreak;
    QLabel* m_statFocus;
    QLabel* m_statStars;
};

// Floating popup that shows the live profile card (opened from the sidebar).
class ProfilePopup : public QWidget {
    Q_OBJECT
public:
    explicit ProfilePopup(DataStore* store, QWidget* parent = nullptr);
    ProfileCard* card() const { return m_card; }

private:
    ProfileCard* m_card;
};
