#include "SocialPage.h"

#include <utility>

#include <QCheckBox>
#include <QClipboard>
#include <QComboBox>
#include <QDesktopServices>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFrame>
#include <QGuiApplication>
#include <QGridLayout>
#include <QHeaderView>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QJsonArray>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QLocale>
#include <QMessageBox>
#include <QPointer>
#include <QProgressBar>
#include <QPushButton>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QTableWidget>
#include <QUrl>
#include <QVBoxLayout>

#include "Theme.h"
#include "UiHelpers.h"
#include "net/SyncService.h"

namespace {

constexpr std::array<const char*, 4> SharingKeys = {
    "share_stats", "share_tasks", "share_status", "competes"
};

QVBoxLayout* cardLayout(QWidget* card)
{
    auto* col = new QVBoxLayout(card);
    const int padding = Theme::CardPadding;
    col->setContentsMargins(padding, padding, padding, padding);
    col->setSpacing(10);
    return col;
}

QLabel* plainLabel(const QString& text, const char* role)
{
    auto* label = Ui::label(text, role);
    label->setTextFormat(Qt::PlainText);
    label->setWordWrap(true);
    return label;
}

QLabel* messageLabel()
{
    auto* label = plainLabel({}, "caption");
    label->hide();
    return label;
}

void message(QLabel* label, const QString& text = {}, bool error = false)
{
    label->setStyleSheet(error ? QString("color:%1;").arg(Theme::Danger.name()) : QString());
    label->setText(text);
    label->setVisible(!text.isEmpty());
}

void copyText(const QString& text)
{
    QGuiApplication::clipboard()->setText(text);
}

QJsonObject firstRow(const QJsonValue& data)
{
    const auto rows = data.toArray();
    return rows.isEmpty() ? data.toObject() : rows.first().toObject();
}

} // namespace

SocialPage::SocialPage(DataStore*, SupabaseClient* client, SyncService* sync, QWidget* parent)
    : QWidget(parent), m_client(client), m_sync(sync)
{
    auto* root = new QVBoxLayout(this);
    const int padding = Theme::PagePadding;
    root->setContentsMargins(padding, padding, padding, padding);
    root->setSpacing(Theme::Gap);
    root->addLayout(Ui::pageHeader(Ui::label(tr("Groups"), "title"),
                                   Ui::label(tr("Study with friends and help each other stay on track."), "subtitle")));

    m_signInPage = buildSignIn();
    root->addWidget(m_signInPage, 1);

    auto* scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    auto* content = new QWidget;
    auto* col = new QVBoxLayout(content);
    col->setContentsMargins(0, 0, 10, 10);
    col->setSpacing(Theme::Gap);
    col->addWidget(buildAccount());
    col->addWidget(buildGroups());
    col->addWidget(buildReferrals());
    col->addStretch();
    scroll->setWidget(content);
    m_accountPage = scroll;
    root->addWidget(m_accountPage, 1);

    m_boardTimer.setInterval(60000);
    connect(&m_boardTimer, &QTimer::timeout, this, &SocialPage::refreshBoard);
    connect(m_client, &SupabaseClient::sessionChanged, this, &SocialPage::sessionChanged);
    connect(m_sync, &SyncService::synced, this, &SocialPage::refresh);
    sessionChanged();
}

QWidget* SocialPage::buildSignIn()
{
    auto* page = new QWidget;
    auto* center = new QVBoxLayout(page);
    auto* card = Ui::card();
    card->setMaximumWidth(460);
    auto* col = cardLayout(card);
    col->addWidget(Ui::label(tr("Study with friends"), "section"));
    col->addWidget(plainLabel(tr("Groups and weekly rankings are optional. You can use Focal without an account."), "caption"));

    m_email = new QLineEdit;
    m_email->setPlaceholderText(tr("Email"));
    m_email->setAccessibleName(tr("Email"));
    m_email->setInputMethodHints(Qt::ImhEmailCharactersOnly);
    m_password = new QLineEdit;
    m_password->setPlaceholderText(tr("Password"));
    m_password->setAccessibleName(tr("Password"));
    m_password->setEchoMode(QLineEdit::Password);
    col->addWidget(m_email);
    col->addWidget(m_password);

    m_authActions = new QWidget;
    auto* actions = new QVBoxLayout(m_authActions);
    actions->setContentsMargins(0, 0, 0, 0);
    auto* row = new QHBoxLayout;
    auto* signIn = Ui::button(tr("Sign in"), "primary");
    auto* create = Ui::button(tr("Create account"), "secondary");
    auto* discord = Ui::button(tr("Continue with Discord"));
    // Discord's own blurple, as sign-in buttons usually are.
    discord->setStyleSheet("QPushButton { background:#5865F2; color:white; border:none; border-radius:10px;"
                           " font-weight:600; } QPushButton:hover { background:#4752C4; }"
                           " QPushButton:disabled { background:#A5ACF5; }");
    for (QPushButton* b : {signIn, create, discord})
        b->setMinimumHeight(40);
    actions->setSpacing(10);
    card->setMinimumWidth(380);
    row->addWidget(signIn);
    row->addWidget(create);
    actions->addLayout(row);
    actions->addWidget(discord);
    col->addWidget(m_authActions);
    m_authMessage = messageLabel();
    col->addWidget(m_authMessage);

    connect(signIn, &QPushButton::clicked, this, [this] { authenticate(false); });
    connect(create, &QPushButton::clicked, this, [this] { authenticate(true); });
    connect(discord, &QPushButton::clicked, this, [this] { authenticate(false, true); });
    connect(m_password, &QLineEdit::returnPressed, signIn, &QPushButton::click);
    center->addStretch();
    // Side stretches instead of AlignHCenter: an aligned widget only gets its
    // size hint, which ignores the wrapped caption and clipped the buttons.
    auto* middle = new QHBoxLayout;
    middle->addStretch();
    middle->addWidget(card, 1);
    middle->addStretch();
    center->addLayout(middle);
    center->addStretch();
    return page;
}

QWidget* SocialPage::buildAccount()
{
    auto* card = Ui::card();
    auto* row = new QHBoxLayout(card);
    const int padding = Theme::CardPadding;
    row->setContentsMargins(padding, padding, padding, padding);
    auto* info = new QVBoxLayout;
    m_account = plainLabel({}, "section");
    m_lastSync = plainLabel({}, "caption");
    m_accountMessage = messageLabel();
    info->addWidget(m_account);
    info->addWidget(m_lastSync);
    info->addWidget(m_accountMessage);
    row->addLayout(info, 1);
    auto* syncNow = Ui::button(tr("Sync now"), "secondary");
    auto* signOut = Ui::button(tr("Sign out"), "ghost");
    row->addWidget(syncNow);
    row->addWidget(signOut);
    connect(syncNow, &QPushButton::clicked, m_sync, &SyncService::syncNow);
    connect(signOut, &QPushButton::clicked, m_client, &SupabaseClient::signOut);
    return card;
}

QWidget* SocialPage::buildGroups()
{
    auto* card = Ui::card();
    auto* col = cardLayout(card);
    col->addWidget(Ui::label(tr("My groups"), "section"));
    m_groupActions = new QWidget;
    auto* row = new QHBoxLayout(m_groupActions);
    row->setContentsMargins(0, 0, 0, 0);
    m_groups = new QComboBox;
    m_groups->setAccessibleName(tr("My groups"));
    m_groups->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    m_groups->setMinimumContentsLength(14);
    auto* create = Ui::button(tr("Create group"), "primary");
    auto* join = Ui::button(tr("Join with code"), "secondary");
    row->addWidget(m_groups, 1);
    row->addWidget(create);
    row->addWidget(join);
    col->addWidget(m_groupActions);
    m_groupMessage = messageLabel();
    col->addWidget(m_groupMessage);
    m_room = buildRoom();
    col->addWidget(m_room);

    connect(m_groups, &QComboBox::currentIndexChanged, this, &SocialPage::selectGroup);
    connect(create, &QPushButton::clicked, this, [this] { promptGroup(true); });
    connect(join, &QPushButton::clicked, this, [this] { promptGroup(false); });
    return card;
}

QWidget* SocialPage::buildRoom()
{
    auto* room = new QWidget;
    auto* col = new QVBoxLayout(room);
    col->setContentsMargins(0, 0, 0, 0);
    col->setSpacing(10);
    col->addWidget(Ui::divider());
    col->addWidget(Ui::label(tr("Accountability room"), "section"));
    auto* invite = new QHBoxLayout;
    invite->addWidget(Ui::label(tr("Invite code"), "caption"));
    m_inviteCode = plainLabel({}, nullptr);
    invite->addWidget(m_inviteCode);
    auto* copy = Ui::button(tr("Copy"), "ghost");
    invite->addWidget(copy);
    invite->addStretch();
    col->addLayout(invite);
    col->addWidget(Ui::label(tr("Share this code with friends"), "caption"));
    connect(copy, &QPushButton::clicked, this, [this] { copyText(m_inviteCode->text()); });

    m_boardMessage = messageLabel();
    col->addWidget(m_boardMessage);
    m_board = new QTableWidget(0, 7);
    m_board->setHorizontalHeaderLabels({tr("#"), tr("Member"), tr("Status"), tr("Today"),
                                        tr("This week"), tr("Goal"), tr("Tasks done today")});
    m_board->verticalHeader()->hide();
    m_board->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    m_board->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_board->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_board->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_board->setSelectionMode(QAbstractItemView::SingleSelection);
    m_board->setShowGrid(false);
    m_board->setMinimumHeight(170);
    col->addWidget(m_board);
    connect(m_board, &QTableWidget::cellClicked, this, &SocialPage::showTasks);
    connect(m_board, &QTableWidget::cellActivated, this, &SocialPage::showTasks);
    col->addWidget(plainLabel(tr("Weekly ranking resets every Monday. Paused time never counts."), "caption"));

    // Log of finished weeks: who was the most locked in, and titles won.
    col->addWidget(Ui::divider());
    col->addWidget(Ui::label(tr("Past weeks"), "section"));
    m_champions = plainLabel({}, "muted");
    m_champions->setTextFormat(Qt::RichText);
    col->addWidget(m_champions);
    m_weeks = new QVBoxLayout;
    m_weeks->setSpacing(6);
    col->addLayout(m_weeks);

    col->addWidget(Ui::divider());
    col->addWidget(Ui::label(tr("My sharing in this group"), "section"));
    m_sharingMessage = messageLabel();
    col->addWidget(m_sharingMessage);
    m_sharing = new QWidget;
    auto* grid = new QGridLayout(m_sharing);
    grid->setContentsMargins(0, 0, 0, 0);
    const std::array<QString, 4> labels = {tr("Share stats"), tr("Share tasks"),
                                           tr("Share status"), tr("Join weekly ranking")};
    for (int i = 0; i < 4; ++i) {
        auto* option = new QCheckBox(labels[i]);
        m_shareOptions[i] = option;
        grid->addWidget(option, i / 2, i % 2);
        connect(option, &QCheckBox::clicked, this, [this, option, i](bool checked) {
            setGroupBusy(true);
            message(m_sharingMessage);
            m_client->patch(membershipPath(), {{SharingKeys[i], checked}},
                guarded([this, option, checked](bool ok, const QJsonValue&, const QString& error) {
                    setGroupBusy(false);
                    if (!ok) {
                        option->setChecked(!checked);
                        message(m_sharingMessage, error, true);
                    }
                    refreshBoard();
                }));
        });
    }
    col->addWidget(m_sharing);
    auto* leave = Ui::button(tr("Leave group"), "ghost");
    col->addWidget(leave, 0, Qt::AlignRight);
    connect(leave, &QPushButton::clicked, this, &SocialPage::leaveGroup);
    return room;
}

QWidget* SocialPage::buildReferrals()
{
    auto* card = Ui::card();
    auto* col = cardLayout(card);
    col->addWidget(Ui::label(tr("Referrals"), "section"));
    col->addWidget(plainLabel(tr("You get 150 stars when a friend you invited focuses for one hour in their first week."), "caption"));
    m_referralActions = new QWidget;
    auto* share = new QHBoxLayout(m_referralActions);
    share->setContentsMargins(0, 0, 0, 0);
    share->addWidget(Ui::label(tr("My code"), "caption"));
    m_referralCode = plainLabel({}, nullptr);
    share->addWidget(m_referralCode);
    auto* copy = Ui::button(tr("Copy"), "ghost");
    auto* discord = Ui::button(tr("Share on Discord"), "secondary");
    share->addWidget(copy);
    share->addWidget(discord);
    share->addStretch();
    col->addWidget(m_referralActions);
    connect(copy, &QPushButton::clicked, this, [this] { copyText(m_referralCode->text()); });
    connect(discord, &QPushButton::clicked, this, [this] {
        copyText(tr("Join me on Focal! Use my code %1: https://github.com/Droom19/Focal/releases/latest")
                     .arg(m_referralCode->text()));
        QDesktopServices::openUrl(QUrl(QStringLiteral("discord://")));
        message(m_referralMessage, tr("Message copied: paste it in Discord"));
    });
    m_history = messageLabel();
    col->addWidget(m_history);
    auto* redeem = new QHBoxLayout;
    m_friendCode = new QLineEdit;
    m_friendCode->setPlaceholderText(tr("Have a friend's code?"));
    m_friendCode->setAccessibleName(tr("Friend's referral code"));
    m_redeem = Ui::button(tr("Redeem"), "secondary");
    redeem->addWidget(m_friendCode, 1);
    redeem->addWidget(m_redeem);
    col->addLayout(redeem);
    connect(m_redeem, &QPushButton::clicked, this, &SocialPage::redeemReferral);
    connect(m_friendCode, &QLineEdit::returnPressed, m_redeem, &QPushButton::click);
    m_referralMessage = messageLabel();
    col->addWidget(m_referralMessage);
    return card;
}

SupabaseClient::Reply SocialPage::guarded(SupabaseClient::Reply reply) const
{
    return [page = QPointer<const SocialPage>(this), session = m_session, reply = std::move(reply)]
           (bool ok, const QJsonValue& data, const QString& error) {
        if (page && page->m_session == session)
            reply(ok, data, error);
    };
}

void SocialPage::authenticate(bool create, bool discord)
{
    const QString email = m_email->text().trimmed();
    const QString password = m_password->text();
    if (!discord && (email.isEmpty() || password.isEmpty())) {
        message(m_authMessage, tr("Enter your email and password."), true);
        return;
    }
    m_authActions->setEnabled(false);
    m_email->setEnabled(false);
    m_password->setEnabled(false);
    message(m_authMessage, discord ? tr("Waiting for Discord sign-in…") : tr("Please wait…"));
    auto done = [page = QPointer<SocialPage>(this), session = m_session, create, email]
                (bool ok, const QJsonValue& data, const QString& error) {
        if (!page)
            return;
        const QString confirmation = data.toObject().value("message").toString();
        if (page->m_session != session) {
            // A sign-up without email verification may establish the session before replying.
            if (ok && create && page->m_session == session + 1 && page->m_client->signedIn()
                && page->m_client->email().compare(email, Qt::CaseInsensitive) == 0)
                message(page->m_accountMessage, confirmation);
            return;
        }
        page->m_authActions->setEnabled(true);
        page->m_email->setEnabled(true);
        page->m_password->setEnabled(true);
        if (ok)
            page->m_password->clear();
        message(page->m_authMessage, ok && create ? confirmation : error, !ok);
    };
    if (discord)
        m_client->signInWithDiscord(std::move(done));
    else if (create)
        m_client->signUp(email, password, std::move(done));
    else
        m_client->signIn(email, password, std::move(done));
}

void SocialPage::sessionChanged()
{
    ++m_session;
    const bool signedIn = m_client->signedIn();
    m_signInPage->setVisible(!signedIn);
    m_accountPage->setVisible(signedIn);
    m_authActions->setEnabled(true);
    m_email->setEnabled(true);
    m_password->setEnabled(true);
    m_password->clear();
    message(m_authMessage);
    message(m_accountMessage);
    {
        const QSignalBlocker blocker(m_groups);
        m_groups->clear();
    }
    m_nextGroup.clear();
    selectGroup();
    setGroupBusy(false);
    message(m_groupMessage);
    m_referralCode->clear();
    m_referralActions->setEnabled(false);
    m_friendCode->clear();
    m_friendCode->setEnabled(true);
    m_redeem->setEnabled(true);
    message(m_history);
    message(m_referralMessage);
    if (signedIn) {
        if (isVisible())
            m_boardTimer.start();
        refresh();
    } else {
        m_boardTimer.stop();
    }
}

void SocialPage::showEvent(QShowEvent* event)
{
    QWidget::showEvent(event);
    if (m_client->signedIn()) {
        m_boardTimer.start();
        refreshBoard();
    }
}

void SocialPage::hideEvent(QHideEvent* event)
{
    m_boardTimer.stop();
    QWidget::hideEvent(event);
}

void SocialPage::refresh()
{
    if (!m_client->signedIn())
        return;

    const QString email = m_client->email();
    const QString name = m_client->displayName();
    QString account = name.isEmpty() ? email : name;
    if (!name.isEmpty() && !email.isEmpty() && name != email)
        account = tr("%1 · %2").arg(name, email);
    m_account->setText(account);
    const QDateTime lastSync = m_sync->lastSync();
    m_lastSync->setText(lastSync.isValid()
        ? tr("Last synced %1").arg(QLocale().toString(lastSync.toLocalTime(), QLocale::ShortFormat))
        : tr("No sync yet"));

    const quint64 request = ++m_refresh;
    m_client->get("groups?select=id,name,invite_code,owner&order=created_at",
        guarded([this, request](bool ok, const QJsonValue& data, const QString& error) {
            if (request != m_refresh || m_groupBusy)
                return;
            if (!ok) {
                message(m_groupMessage, error, true);
                selectGroup();
                return;
            }

            const QString selected = m_nextGroup.isEmpty() ? m_groupId : m_nextGroup;
            m_nextGroup.clear();
            {
                const QSignalBlocker blocker(m_groups);
                m_groups->clear();
                const auto groups = data.toArray();
                for (const QJsonValue& value : groups) {
                    const QJsonObject group = value.toObject();
                    m_groups->addItem(group.value("name").toString(), group.value("id").toString());
                    m_groups->setItemData(m_groups->count() - 1, group.value("invite_code").toString(),
                                          Qt::UserRole + 1);
                }
                const int index = m_groups->findData(selected);
                m_groups->setCurrentIndex(index >= 0 ? index : 0);
                m_groups->setPlaceholderText(tr("No groups yet"));
            }
            message(m_groupMessage);
            selectGroup();
        }));

    const QString me = m_client->userId();
    m_client->get("profiles?select=referral_code&id=eq." + me,
        guarded([this, request](bool ok, const QJsonValue& data, const QString& error) {
            if (request != m_refresh)
                return;
            if (!ok) {
                message(m_referralMessage, error, true);
                return;
            }
            const QString code = firstRow(data).value("referral_code").toString();
            m_referralCode->setText(code.isEmpty() ? tr("Unavailable") : code);
            m_referralActions->setEnabled(!code.isEmpty());
        }));
    m_client->get("referrals?select=invitee,created_at,rewarded_at&inviter=eq." + me,
        guarded([this, request](bool ok, const QJsonValue& data, const QString& error) {
            if (request != m_refresh)
                return;
            if (!ok) {
                message(m_history, error, true);
                return;
            }
            const auto referrals = data.toArray();
            int successful = 0;
            for (const QJsonValue& value : referrals)
                successful += value.toObject().value("rewarded_at").isString();
            message(m_history, tr("Successful referrals: %1 · Pending: %2")
                                   .arg(successful).arg(referrals.size() - successful));
        }));
}

void SocialPage::selectGroup()
{
    const QString group = m_groups->currentData().toString();
    if (m_groupId != group) {
        m_groupId = group;
        ++m_roomVersion;
        m_tasksBusy = false;
        m_board->setRowCount(0);
        message(m_boardMessage);
        message(m_sharingMessage);
        for (auto* option : m_shareOptions)
            option->setChecked(false);
    }
    m_room->setVisible(!group.isEmpty());
    if (group.isEmpty())
        return;
    m_inviteCode->setText(m_groups->currentData(Qt::UserRole + 1).toString());
    refreshBoard();
    refreshSharing();
}

QString SocialPage::membershipPath() const
{
    return "group_members?group_id=eq." + m_groupId + "&user_id=eq." + m_client->userId();
}

void SocialPage::refreshSharing()
{
    m_sharing->setEnabled(false);
    const quint64 room = m_roomVersion;
    const quint64 request = ++m_sharingRequest;
    m_client->get(membershipPath() + "&select=share_stats,share_tasks,share_status,competes",
        guarded([this, room, request](bool ok, const QJsonValue& data, const QString& error) {
            if (room != m_roomVersion || request != m_sharingRequest || m_groupBusy)
                return;
            const QJsonObject sharing = firstRow(data);
            if (!ok || sharing.isEmpty()) {
                message(m_sharingMessage, ok ? tr("Sharing settings are unavailable.") : error, true);
                return;
            }
            for (int i = 0; i < 4; ++i)
                m_shareOptions[i]->setChecked(sharing.value(SharingKeys[i]).toBool());
            message(m_sharingMessage);
            m_sharing->setEnabled(true);
        }));
}

void SocialPage::refreshBoard()
{
    if (m_groupId.isEmpty() || !m_client->signedIn())
        return;
    const quint64 room = m_roomVersion;
    const quint64 request = ++m_boardRequest;
    m_client->rpc("group_board", {{"g", m_groupId}},
        guarded([this, room, request](bool ok, const QJsonValue& data, const QString& error) {
            if (room != m_roomVersion || request != m_boardRequest)
                return;
            if (!ok) {
                m_board->setRowCount(0);
                message(m_boardMessage, error, true);
                return;
            }
            const auto members = data.toArray();
            renderBoard(members);
            message(m_boardMessage, members.isEmpty() ? tr("No members to show.") : QString());
        }));
    if (m_historyRoom != room)   // past weeks don't change during the week: load once per room
        refreshHistory();
}

void SocialPage::refreshHistory()
{
    const quint64 room = m_roomVersion;
    m_historyRoom = room;
    m_client->rpc("group_week_history", {{"g", m_groupId}, {"how_many", 12}},
        guarded([this, room](bool ok, const QJsonValue& data, const QString& error) {
            if (room != m_roomVersion)
                return;
            if (!ok) {
                m_historyRoom = ~quint64(0);   // try again next refresh
                m_champions->setText(QString("<span style='color:%1'>%2</span>")
                                         .arg(Theme::Danger.name(), error.toHtmlEscaped()));
                return;
            }
            renderHistory(data.toArray());
        }));
}

void SocialPage::renderHistory(const QJsonArray& rows)
{
    Ui::clearLayout(m_weeks);
    // rows: newest week first, places 1..n inside each week.
    QMap<QString, int> titles;               // member name -> weeks won
    QList<QPair<QDate, QList<QJsonObject>>> weeks;
    for (const QJsonValue& v : rows) {
        const QJsonObject r = v.toObject();
        const QDate week = QDate::fromString(r["week_start"].toString(), Qt::ISODate);
        if (weeks.isEmpty() || weeks.last().first != week)
            weeks.append({week, {}});
        weeks.last().second.append(r);
        if (r["place"].toInt() == 1)
            ++titles[r["username"].toString()];
    }
    if (weeks.isEmpty()) {
        m_champions->setText(tr("No finished weeks yet. The first champion is crowned next Monday."));
        return;
    }

    // Title count, most first.
    QList<QPair<QString, int>> ranking;
    for (auto it = titles.cbegin(); it != titles.cend(); ++it)
        ranking.append({it.key(), it.value()});
    std::sort(ranking.begin(), ranking.end(), [](const auto& a, const auto& b) { return a.second > b.second; });
    QStringList parts;
    for (const auto& [name, won] : ranking)
        parts << QString("<b>%1</b> %2").arg(name.toHtmlEscaped(), won == 1 ? tr("1 week") : tr("%1 weeks").arg(won));
    m_champions->setText(tr("🏆 Weeks won: %1").arg(parts.join(" · ")));

    const QStringList medals = {"🥇", "🥈", "🥉"};
    const QLocale english(QLocale::English);
    for (const auto& [week, places] : weeks) {
        auto* row = new QFrame;
        row->setObjectName("WeekRow");
        row->setStyleSheet(QString("#WeekRow{background:%1; border-radius:10px;}").arg(Theme::Input.name()));
        auto* line = new QVBoxLayout(row);
        line->setContentsMargins(12, 8, 12, 8);
        line->setSpacing(2);
        const QString range = english.toString(week, "MMM d") + " – " + english.toString(week.addDays(6), "MMM d");
        line->addWidget(Ui::label(tr("Week of %1").arg(range), "caption"));
        const QJsonObject best = places.first();
        auto* winner = new QLabel(tr("%1 Most locked in: <b>%2</b> · %3")
                                      .arg(medals[0], best["username"].toString().toHtmlEscaped(),
                                           Ui::minutesText(best["week_seconds"].toInt() / 60)));
        winner->setTextFormat(Qt::RichText);
        line->addWidget(winner);
        QStringList rest;
        for (int i = 1; i < places.size() && i < 3; ++i)   // 2nd and 3rd (ties share a medal)
            rest << QString("%1 %2 · %3").arg(medals[qBound(1, places[i]["place"].toInt(), 3) - 1],
                                              places[i]["username"].toString().toHtmlEscaped(),
                                              Ui::minutesText(places[i]["week_seconds"].toInt() / 60));
        if (!rest.isEmpty()) {
            auto* podium = new QLabel(rest.join("&nbsp;&nbsp;&nbsp;"));
            podium->setTextFormat(Qt::RichText);
            podium->setStyleSheet(QString("color:%1;").arg(Theme::TextMuted.name()));
            line->addWidget(podium);
        }
        m_weeks->addWidget(row);
    }
}

void SocialPage::renderBoard(const QJsonArray& members)
{
    const QString hidden = tr("Hidden");
    const auto number = [&hidden](const QJsonValue& value) {
        return value.isDouble() ? QString::number(value.toInt()) : hidden;
    };
    const auto duration = [&hidden](const QJsonValue& value) {
        return value.isDouble() ? Ui::minutesText(value.toInt() / 60) : hidden;
    };
    const QString me = m_client->userId();
    m_board->setRowCount(0);
    m_board->setRowCount(members.size());
    for (int row = 0; row < members.size(); ++row) {
        const QJsonObject member = members.at(row).toObject();
        const QString id = member.value("user_id").toString();
        const auto item = [this, row, own = id == me](int column, const QString& text) {
            auto* cell = new QTableWidgetItem(text);
            if (own)
                cell->setBackground(Theme::PrimarySoft);
            m_board->setItem(row, column, cell);
            return cell;
        };
        item(0, member.value("competes").toBool(true) ? number(member.value("rank"))
                                                      : tr("Not competing"));
        const QString name = member.value("username").toString(hidden);
        item(1, name)->setData(Qt::UserRole, id);

        const QString state = member.value("state").toString();
        QString status = hidden;
        QColor color;
        if (state == "focusing") {
            status = tr("Focusing");
            color = Theme::Accent;
        } else if (state == "studying") {
            status = tr("Studying");
            color = Theme::Primary;
        } else if (state == "break") {
            status = tr("Break");
            color = Theme::Swatches.at(1).lighter(125);
        } else if (state == "online") {
            status = tr("Online");
            color = Theme::Swatches.at(1).darker(120);
        } else if (state == "offline") {
            status = tr("Offline");
            color = Theme::TextMuted;
        }
        auto* statusCell = item(2, status);
        if (color.isValid())
            statusCell->setIcon(Ui::dotIcon(color, 9));
        item(3, duration(member.value("today_seconds")));
        item(4, duration(member.value("week_seconds")));
        const QJsonValue goal = member.value("goal_percent");
        if (goal.isDouble()) {
            const QString percentText = tr("%1%").arg(goal.toInt());
            auto* cell = item(5, {});
            cell->setData(Qt::AccessibleTextRole, percentText);
            cell->setSizeHint(QSize(74, 26));
            auto* goalWidget = new QWidget;
            goalWidget->setAttribute(Qt::WA_TransparentForMouseEvents);
            auto* goalRow = new QHBoxLayout(goalWidget);
            goalRow->setContentsMargins(4, 0, 4, 0);
            goalRow->setSpacing(4);
            auto* percent = Ui::label(percentText, "caption");
            goalRow->addWidget(percent);
            auto* bar = new QProgressBar;
            bar->setRange(0, 100);
            bar->setValue(goal.toInt());
            bar->setTextVisible(false);
            goalRow->addWidget(bar, 1, Qt::AlignVCenter);
            m_board->setCellWidget(row, 5, goalWidget);
        } else {
            item(5, hidden);
        }
        item(6, number(member.value("tasks_done_today")));
    }
}

void SocialPage::showTasks(int row)
{
    const auto* member = m_board->item(row, 1);
    if (m_tasksBusy || !member)
        return;
    const QString id = member->data(Qt::UserRole).toString();
    const QString name = member->text();
    const quint64 room = m_roomVersion;
    m_tasksBusy = true;
    m_client->rpc("member_tasks", {{"g", m_groupId}, {"member", id}},
        guarded([this, room, name](bool ok, const QJsonValue& data, const QString& error) {
            if (room != m_roomVersion)
                return;
            m_tasksBusy = false;
            auto* dialog = new QDialog(this);
            dialog->setAttribute(Qt::WA_DeleteOnClose);
            dialog->setWindowTitle(tr("Shared tasks from %1").arg(name));
            connect(m_client, &SupabaseClient::sessionChanged, dialog, &QDialog::reject);
            auto* col = new QVBoxLayout(dialog);
            const auto tasks = data.toArray();
            if (!ok || tasks.isEmpty()) {
                auto* info = messageLabel();
                col->addWidget(info);
                message(info, ok ? tr("No pending shared tasks.") : error, !ok);
            } else {
                auto* list = new QListWidget;
                for (const QJsonValue& task : tasks)
                    list->addItem(task.toObject().value("title").toString());
                col->addWidget(list);
            }
            auto* close = new QDialogButtonBox(QDialogButtonBox::Close);
            connect(close, &QDialogButtonBox::rejected, dialog, &QDialog::reject);
            col->addWidget(close);
            dialog->resize(360, tasks.isEmpty() ? 110 : 240);
            dialog->open();
        }));
}

void SocialPage::setGroupBusy(bool busy)
{
    m_groupBusy = busy;
    m_groupActions->setEnabled(!busy);
    m_room->setEnabled(!busy);
}

void SocialPage::promptGroup(bool create)
{
    auto* dialog = new QInputDialog(this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setWindowTitle(create ? tr("Create group") : tr("Join with code"));
    dialog->setLabelText(create ? tr("Group name") : tr("Invite code"));
    connect(m_client, &SupabaseClient::sessionChanged, dialog, &QDialog::reject);
    connect(dialog, &QInputDialog::accepted, this, [this, dialog, create] {
        const QString text = dialog->textValue().trimmed();
        if (text.isEmpty())
            return;
        setGroupBusy(true);
        message(m_groupMessage);
        m_client->rpc(create ? "create_group" : "join_group",
                      {{create ? "group_name" : "code", text}},
            guarded([this](bool ok, const QJsonValue& data, const QString& error) {
                finishGroupChange(ok, data, error);
            }));
    });
    dialog->open();
}

void SocialPage::leaveGroup()
{
    auto* dialog = new QMessageBox(QMessageBox::Question, tr("Leave group"),
        tr("Leave %1?").arg(m_groups->currentText()), QMessageBox::Yes | QMessageBox::Cancel, this);
    dialog->setTextFormat(Qt::PlainText);
    dialog->setDefaultButton(QMessageBox::Cancel);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    connect(m_client, &SupabaseClient::sessionChanged, dialog, &QDialog::reject);
    connect(dialog, &QMessageBox::finished, this, [this](int result) {
        if (result != QMessageBox::Yes)
            return;
        setGroupBusy(true);
        message(m_groupMessage);
        m_client->remove(membershipPath(),
            guarded([this](bool ok, const QJsonValue& data, const QString& error) {
                if (ok) {
                    const QSignalBlocker blocker(m_groups);
                    m_groups->removeItem(m_groups->currentIndex());
                    selectGroup();
                }
                finishGroupChange(ok, data, error);
            }));
    });
    dialog->open();
}

void SocialPage::finishGroupChange(bool ok, const QJsonValue& data, const QString& error)
{
    setGroupBusy(false);
    if (!ok) {
        message(m_groupMessage, error, true);
        return;
    }
    m_nextGroup = firstRow(data).value("id").toString();
    refresh();
}

void SocialPage::redeemReferral()
{
    const QString code = m_friendCode->text().trimmed();
    if (code.isEmpty()) {
        message(m_referralMessage, tr("Enter a referral code."), true);
        return;
    }
    m_friendCode->setEnabled(false);
    m_redeem->setEnabled(false);
    message(m_referralMessage);
    m_client->rpc("redeem_referral", {{"code", code}, {"device", SyncService::deviceId()}},
        guarded([this](bool ok, const QJsonValue&, const QString& error) {
            m_friendCode->setEnabled(true);
            m_redeem->setEnabled(true);
            if (!ok) {
                message(m_referralMessage, error, true);
                return;
            }
            m_friendCode->clear();
            message(m_referralMessage, tr("Referral code redeemed."));
            refresh();
        }));
}
