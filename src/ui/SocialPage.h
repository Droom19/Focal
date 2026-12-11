#pragma once

#include <array>

#include <QJsonArray>
#include <QSet>
#include <QTimer>
#include <QWidget>

#include "net/SupabaseClient.h"

class DataStore;
class SyncService;
class PomodoroTimer;
class QBoxLayout;
class QCheckBox;
class QComboBox;
class QGridLayout;
class QHBoxLayout;
class QLabel;
class QLineEdit;
class QPushButton;
class QTableWidget;
class QVBoxLayout;

class SocialPage : public QWidget {
    Q_OBJECT
public:
    SocialPage(DataStore* store, SupabaseClient* client, SyncService* sync,
               PomodoroTimer* timer, QWidget* parent = nullptr);

signals:
    void editTaskRequested(const QString& id);

protected:
    void showEvent(QShowEvent* event) override;
    void hideEvent(QHideEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;

private:
    QWidget* buildSignIn();
    QWidget* buildAccount();
    QWidget* buildGroups();
    QWidget* buildRoom();
    QWidget* buildReferrals();
    void authenticate(bool create, bool discord = false);
    void sessionChanged();
    void refresh();
    void selectGroup();
    void refreshBoard();
    void refreshHistory();                       // finished weeks (loaded once per room)
    void renderHistory(const QJsonArray& rows);
    void refreshSharing();
    void renderBoard(const QJsonArray& members);
    void refreshTasks(quint64 room, quint64 request);
    void renderTasks(bool force = false);
    void reflowRoom();
    void updateCountdowns();
    void updateFocus();
    void loadPreview();
    QString ownId() const;
    void promptGroup(bool create);
    void leaveGroup();
    void setGroupBusy(bool busy);
    void finishGroupChange(bool ok, const QJsonValue& data, const QString& error);
    void redeemReferral();
    QString membershipPath() const;
    SupabaseClient::Reply guarded(SupabaseClient::Reply reply) const;

    DataStore* m_store;
    SupabaseClient* m_client;
    SyncService* m_sync;
    PomodoroTimer* m_timer;
    const bool m_preview;
    QTimer m_boardTimer;
    QTimer m_countdownTimer;
    quint64 m_session = 0;
    quint64 m_refresh = 0;
    quint64 m_boardRequest = 0;
    quint64 m_sharingRequest = 0;
    quint64 m_roomVersion = 0;
    bool m_groupBusy = false;
    QString m_groupId;
    QString m_nextGroup;

    QWidget* m_signInPage;
    QWidget* m_accountPage;
    QWidget* m_authActions;
    QLineEdit* m_email;
    QLineEdit* m_password;
    QLabel* m_authMessage;
    QLabel* m_account;
    QLabel* m_lastSync;
    QLabel* m_accountMessage;
    QWidget* m_groupActions;
    QComboBox* m_groups;
    QWidget* m_room;
    QLineEdit* m_inviteCode;
    QLabel* m_groupMessage;
    QLabel* m_boardMessage;
    QLabel* m_taskMessage;
    QLabel* m_roomName;
    QLabel* m_presentCount;
    QLabel* m_participantCount;
    QLabel* m_focusTime;
    QLabel* m_focusStage;
    QLabel* m_focusingCount;
    QPushButton* m_startPause;
    QBoxLayout* m_roomTop;
    QBoxLayout* m_roomBottom;
    QVBoxLayout* m_participants;
    QHBoxLayout* m_presentAvatars;
    QGridLayout* m_taskGrid;
    QList<QWidget*> m_taskCards;
    struct Countdown {
        QLabel* label;
        QString prefix;
        QDateTime end;
    };
    QList<Countdown> m_countdowns;
    QJsonArray m_members;
    QJsonArray m_sharedTasks;
    QJsonArray m_localTasks;
    QSet<QString> m_taskSharers;
    QDate m_taskDay;
    bool m_tasksLoaded = false;
    QString m_taskDraft;
    QLabel* m_sharingMessage;
    QTableWidget* m_board;
    QLabel* m_champions;        // "Weeks won" titles
    QVBoxLayout* m_weeks;       // one row per finished week
    quint64 m_historyRoom = ~quint64(0);   // room whose history is shown (none yet)
    QWidget* m_sharing;
    std::array<QCheckBox*, 4> m_shareOptions;
    QLabel* m_referralCode;
    QWidget* m_referralActions;
    QLabel* m_history;
    QLabel* m_referralMessage;
    QLineEdit* m_friendCode;
    QPushButton* m_redeem;
};
