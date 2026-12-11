#include "SocialPage.h"

#include <algorithm>
#include <utility>

#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QComboBox>
#include <QDesktopServices>
#include <QFrame>
#include <QGuiApplication>
#include <QGridLayout>
#include <QHeaderView>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QJsonArray>
#include <QLabel>
#include <QLineEdit>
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
#include "data/DataStore.h"
#include "models/PomodoroTimer.h"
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
    col->setSpacing(Theme::Gap / 2);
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

QColor memberColor(const QJsonObject& member)
{
    return Theme::Swatches.at(qHash(member["user_id"].toString(), 0) % Theme::Swatches.size());
}

QLabel* initialsAvatar(const QJsonObject& member, int size, bool outlined = false)
{
    const QString name = member["username"].toString(QObject::tr("Member"));
    const auto words = name.simplified().split(' ', Qt::SkipEmptyParts);
    QString initials = words.isEmpty() ? QStringLiteral("?") : words.first().left(1);
    if (words.size() > 1)
        initials += words.last().left(1);
    auto* avatar = plainLabel(initials.toUpper(), nullptr);
    avatar->setToolTip(name);
    avatar->setAlignment(Qt::AlignCenter);
    avatar->setFixedSize(size, size);
    avatar->setStyleSheet(QString("background:%1; color:%2; border-radius:%3px;"
                                  "border:%4px solid %5; font-weight:700;")
        .arg(Theme::mix(Theme::Surface, memberColor(member), 0.34).name(), Theme::Text.name())
        .arg(size / 2).arg(outlined ? 2 : 0).arg(Theme::Surface.name()));
    return avatar;
}

} // namespace

SocialPage::SocialPage(DataStore* store, SupabaseClient* client, SyncService* sync,
                       PomodoroTimer* timer, QWidget* parent)
    : QWidget(parent), m_store(store), m_client(client), m_sync(sync), m_timer(timer),
      m_preview(store->ephemeral() && qgetenv("FOCAL_DEV_GROUPS_PREVIEW") == "1")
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
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setAlignment(Qt::AlignHCenter);
    auto* content = new QWidget;
    content->setMaximumWidth(1700);
    auto* col = new QVBoxLayout(content);
    col->setContentsMargins(0, 0, 10, 10);
    col->setSpacing(Theme::Gap);
    if (!m_preview)
        col->addWidget(buildAccount());
    col->addWidget(buildGroups());
    m_room = buildRoom();
    col->addWidget(m_room);
    col->addWidget(buildReferrals());
    col->addStretch();
    scroll->setWidget(content);
    m_accountPage = scroll;
    root->addWidget(m_accountPage, 1);

    m_boardTimer.setInterval(60000);
    connect(&m_boardTimer, &QTimer::timeout, this, &SocialPage::refreshBoard);
    m_countdownTimer.setInterval(1000);
    connect(&m_countdownTimer, &QTimer::timeout, this, &SocialPage::updateCountdowns);
    connect(m_timer, &PomodoroTimer::ticked, this, &SocialPage::updateFocus);
    connect(m_timer, &PomodoroTimer::stateChanged, this, &SocialPage::updateFocus);
    connect(m_store, &DataStore::changed, this, [this] {
        if (isVisible() && !m_groupId.isEmpty())
            renderTasks();
    }, Qt::QueuedConnection);
    updateFocus();
    if (m_preview) {
        m_signInPage->hide();
        loadPreview();
        return;
    }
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
    create->setDisabled(m_preview);
    join->setDisabled(m_preview);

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
    col->setSpacing(Theme::Gap);
    m_boardMessage = messageLabel();
    col->addWidget(m_boardMessage);

    m_roomTop = new QBoxLayout(QBoxLayout::TopToBottom);
    m_roomTop->setSpacing(Theme::Gap);
    col->addLayout(m_roomTop);
    auto* people = Ui::card();
    auto* peopleCol = cardLayout(people);
    auto* peopleTitle = new QHBoxLayout;
    peopleTitle->addWidget(Ui::label(tr("Participants"), "section"), 1);
    m_participantCount = Ui::pill({}, Theme::Primary);
    peopleTitle->addWidget(m_participantCount);
    peopleCol->addLayout(peopleTitle);
    m_participants = new QVBoxLayout;
    peopleCol->addLayout(m_participants);
    peopleCol->addStretch();

    auto* hero = Ui::card();
    auto* heroCol = cardLayout(hero);
    heroCol->addStretch();
    m_roomName = plainLabel({}, "title");
    m_roomName->setAlignment(Qt::AlignCenter);
    m_roomName->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    heroCol->addWidget(m_roomName);
    m_presentCount = plainLabel({}, "muted");
    m_presentCount->setAlignment(Qt::AlignCenter);
    heroCol->addWidget(m_presentCount);
    auto* avatarRow = new QHBoxLayout;
    avatarRow->addStretch();
    m_presentAvatars = new QHBoxLayout;
    m_presentAvatars->setSpacing(0);
    avatarRow->addLayout(m_presentAvatars);
    avatarRow->addStretch();
    heroCol->addLayout(avatarRow);
    heroCol->addStretch();
    heroCol->addWidget(plainLabel(tr("Share this code to invite friends"), "caption"));
    auto* invite = new QHBoxLayout;
    m_inviteCode = new QLineEdit;
    m_inviteCode->setReadOnly(true);
    m_inviteCode->setAccessibleName(tr("Invite code"));
    invite->addWidget(m_inviteCode, 1);
    auto* copy = Ui::button(tr("Copy"), "primary");
    invite->addWidget(copy);
    auto* leave = Ui::iconButton(0xE8AC, tr("Leave group"));
    leave->setProperty("kind", "danger");
    leave->setIcon(Ui::glyphIcon(0xE8AC, Theme::Danger, 18, false));
    leave->setDisabled(m_preview);
    invite->addWidget(leave);
    heroCol->addLayout(invite);
    connect(copy, &QPushButton::clicked, this, [this] { copyText(m_inviteCode->text()); });
    connect(leave, &QPushButton::clicked, this, &SocialPage::leaveGroup);

    auto* focus = Ui::card();
    auto* focusCol = cardLayout(focus);
    focusCol->addWidget(Ui::label(tr("Your focus"), "section"));
    focusCol->addStretch();
    m_focusTime = Ui::label({});
    m_focusTime->setStyleSheet(QString("font-size:%1pt; font-weight:700; color:%2;")
                                   .arg(Theme::TimerSize).arg(Theme::Text.name()));
    m_focusTime->setAlignment(Qt::AlignCenter);
    focusCol->addWidget(m_focusTime);
    m_focusStage = plainLabel({}, "muted");
    m_focusStage->setAlignment(Qt::AlignCenter);
    focusCol->addWidget(m_focusStage);
    auto* controls = new QHBoxLayout;
    m_startPause = Ui::button({}, "primary");
    auto* reset = Ui::button(tr("Reset"), "secondary");
    auto* skip = Ui::button(tr("Skip"), "ghost");
    controls->addStretch();
    controls->addWidget(m_startPause);
    controls->addWidget(reset);
    controls->addWidget(skip);
    controls->addStretch();
    focusCol->addLayout(controls);
    focusCol->addStretch();
    m_focusingCount = plainLabel({}, "caption");
    m_focusingCount->setAlignment(Qt::AlignCenter);
    focusCol->addWidget(m_focusingCount);
    connect(m_startPause, &QPushButton::clicked, m_timer, &PomodoroTimer::startOrPause);
    connect(reset, &QPushButton::clicked, m_timer, &PomodoroTimer::reset);
    connect(skip, &QPushButton::clicked, m_timer, &PomodoroTimer::skip);
    m_roomTop->addWidget(people, 1);
    m_roomTop->addWidget(hero, 1);
    m_roomTop->addWidget(focus, 1);

    col->addWidget(Ui::label(tr("Tasks"), "section"));
    m_taskMessage = messageLabel();
    col->addWidget(m_taskMessage);
    m_taskGrid = new QGridLayout;
    m_taskGrid->setSpacing(Theme::Gap);
    col->addLayout(m_taskGrid);

    m_roomBottom = new QBoxLayout(QBoxLayout::TopToBottom);
    m_roomBottom->setSpacing(Theme::Gap);
    col->addLayout(m_roomBottom);

    auto* ranking = Ui::card();
    auto* rankingCol = cardLayout(ranking);
    rankingCol->addWidget(Ui::label(tr("This week ranking"), "section"));
    m_board = new QTableWidget(0, 4);
    m_board->setHorizontalHeaderLabels({tr("#"), tr("Member"), tr("Week time"), tr("Goal %")});
    m_board->verticalHeader()->hide();
    m_board->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    m_board->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_board->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_board->setSelectionMode(QAbstractItemView::NoSelection);
    m_board->setAlternatingRowColors(true);
    m_board->setShowGrid(false);
    m_board->setMinimumHeight(195);
    rankingCol->addWidget(m_board);
    rankingCol->addWidget(plainLabel(tr("Weekly ranking resets every Monday. Paused time never counts."), "caption"));
    m_roomBottom->addWidget(ranking, 2);

    auto* history = Ui::card();
    auto* historyCol = cardLayout(history);
    historyCol->addWidget(Ui::label(tr("Past weeks"), "section"));
    m_champions = plainLabel({}, "muted");
    m_champions->setTextFormat(Qt::RichText);
    historyCol->addWidget(m_champions);
    m_weeks = new QVBoxLayout;
    m_weeks->setSpacing(6);
    historyCol->addLayout(m_weeks);
    historyCol->addStretch();
    m_roomBottom->addWidget(history, 2);

    m_sharing = Ui::card();
    auto* sharingCol = cardLayout(m_sharing);
    sharingCol->addWidget(plainLabel(tr("My sharing in this group"), "section"));
    m_sharingMessage = messageLabel();
    sharingCol->addWidget(m_sharingMessage);
    const std::array<QString, 4> labels = {tr("Share stats"), tr("Share tasks"),
                                           tr("Share status"), tr("Join weekly ranking")};
    for (int i = 0; i < 4; ++i) {
        auto* option = new QCheckBox(labels[i]);
        m_shareOptions[i] = option;
        sharingCol->addWidget(option);
        connect(option, &QCheckBox::clicked, this, [this, option, i](bool checked) {
            if (m_preview)
                return;
            setGroupBusy(true);
            message(m_sharingMessage);
            const quint64 room = m_roomVersion;
            m_client->patch(membershipPath(), {{SharingKeys[i], checked}},
                guarded([this, room, option, checked](bool ok, const QJsonValue&, const QString& error) {
                    if (room != m_roomVersion)
                        return;
                    setGroupBusy(false);
                    if (!ok) {
                        option->setChecked(!checked);
                        message(m_sharingMessage, error, true);
                    }
                    refreshBoard();
                }));
        });
    }
    sharingCol->addStretch();
    m_roomBottom->addWidget(m_sharing, 1);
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
    discord->setDisabled(m_preview);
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
    m_redeem->setDisabled(m_preview);
    m_friendCode->setDisabled(m_preview);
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
    reflowRoom();
    updateFocus();
    if (!m_groupId.isEmpty()) {
        renderTasks();
        updateCountdowns();
        m_countdownTimer.start();
    }
    if (m_client->signedIn()) {
        m_boardTimer.start();
        refreshBoard();
    }
}

void SocialPage::hideEvent(QHideEvent* event)
{
    m_boardTimer.stop();
    m_countdownTimer.stop();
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
        m_sharedTasks = {};
        m_taskSharers.clear();
        m_tasksLoaded = false;
        renderBoard({});
        renderTasks(true);
        Ui::clearLayout(m_weeks);
        m_champions->clear();
        message(m_boardMessage);
        message(m_taskMessage);
        message(m_sharingMessage);
        for (auto* option : m_shareOptions)
            option->setChecked(false);
    }
    m_room->setVisible(!group.isEmpty());
    if (group.isEmpty()) {
        m_countdownTimer.stop();
        return;
    }
    if (isVisible() && !m_countdownTimer.isActive())
        m_countdownTimer.start();
    m_roomName->setText(m_groups->currentText());
    m_inviteCode->setText(m_groups->currentData(Qt::UserRole + 1).toString());
    reflowRoom();
    if (m_preview)
        return;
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
    if (m_preview || m_groupId.isEmpty() || !m_client->signedIn())
        return;
    const quint64 room = m_roomVersion;
    const quint64 request = ++m_boardRequest;
    m_client->rpc("group_board", {{"g", m_groupId}},
        guarded([this, room, request](bool ok, const QJsonValue& data, const QString& error) {
            if (room != m_roomVersion || request != m_boardRequest)
                return;
            if (!ok) {
                m_sharedTasks = {};
                m_taskSharers.clear();
                m_tasksLoaded = false;
                renderBoard({});
                renderTasks(true);
                message(m_boardMessage, error, true);
                return;
            }
            const auto members = data.toArray();
            renderBoard(members);
            renderTasks(true);
            message(m_boardMessage, members.isEmpty() ? tr("No members to show.") : QString());
            refreshTasks(room, request);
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

QString SocialPage::ownId() const
{
    return m_preview ? QStringLiteral("preview-guest") : m_client->userId();
}

void SocialPage::renderBoard(const QJsonArray& members)
{
    m_members = members;
    m_countdowns.clear();
    Ui::clearLayout(m_participants);
    Ui::clearLayout(m_presentAvatars);
    m_participantCount->setText(QString::number(members.size()));
    m_board->setRowCount(0);
    m_board->setRowCount(members.size());
    const QString me = ownId();
    QList<QJsonObject> present;
    int focusing = 0;

    for (int row = 0; row < members.size(); ++row) {
        const QJsonObject member = members.at(row).toObject();
        const bool own = member["user_id"].toString() == me;
        const QString username = member["username"].toString(tr("Member"));
        const QString name = own ? tr("%1 (you)").arg(username) : username;
        const QString state = member["state"].toString();
        if (!state.isEmpty() && state != "offline")
            present.append(member);
        focusing += state == "focusing";

        auto* line = new QHBoxLayout;
        line->addWidget(initialsAvatar(member, 32));
        const bool owner = member["is_owner"].toBool();
        auto* memberName = plainLabel(owner ? tr("%1 \U0001F451").arg(name) : name, nullptr);
        memberName->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        if (owner) {
            memberName->setToolTip(tr("Group owner"));
            memberName->setAccessibleName(tr("%1, group owner").arg(name));
        }
        line->addWidget(memberName, 1);
        if (state == "focusing" || state == "break") {
            const bool busy = state == "focusing";
            const QString prefix = busy ? tr("\U0001F525 Focus") : tr("Break");
            auto* badge = Ui::pill(prefix, busy ? Theme::Accent : Theme::Swatches.at(1));
            const auto end = QDateTime::fromString(member["ends_at"].toString(), Qt::ISODate);
            line->addWidget(badge);
            if (end.isValid())
                m_countdowns.append({badge, prefix, end});
        } else if (state == "studying") {
            line->addWidget(Ui::pill(tr("Deep work"), Theme::Primary));
        } else if (state == "online") {
            auto* dot = Ui::colorDot(Theme::presenceColor(0));
            dot->setToolTip(tr("Online"));
            dot->setAccessibleName(tr("Online"));
            line->addWidget(dot);
        } else if (state == "offline") {
            line->addWidget(Ui::label(tr("Offline"), "caption"));
        }
        m_participants->addLayout(line);

        const QString dash = QStringLiteral("—");
        const QJsonValue rank = member["rank"];
        const QJsonValue week = member["week_seconds"];
        const QJsonValue goal = member["goal_percent"];
        const QStringList values = {
            rank.isDouble() ? QString::number(rank.toInt()) : dash,
            name,
            week.isDouble() ? Ui::minutesText(week.toInt() / 60) : dash,
            goal.isDouble() ? tr("%1%").arg(goal.toInt()) : dash
        };
        for (int column = 0; column < values.size(); ++column) {
            auto* cell = new QTableWidgetItem(values[column]);
            if (own)
                cell->setBackground(Theme::PrimarySoft);
            if (column != 1)
                cell->setTextAlignment(Qt::AlignCenter);
            m_board->setItem(row, column, cell);
        }
    }

    m_presentCount->setText(present.size() == 1 ? tr("1 person here now")
                                                : tr("%1 people here now").arg(present.size()));
    m_focusingCount->setText(tr("%1 focusing now in this group").arg(focusing));
    if (!present.isEmpty()) {
        constexpr int size = 34;
        constexpr int step = 25;
        const int shown = qMin(7, int(present.size()));
        auto* stack = new QWidget;
        const bool overflow = shown < present.size();
        stack->setFixedSize(size + step * (shown - 1 + overflow), size);
        for (int i = 0; i < shown; ++i) {
            auto* avatar = initialsAvatar(present[i], size, true);
            avatar->setParent(stack);
            avatar->move(i * step, 0);
        }
        if (overflow) {
            auto* extra = initialsAvatar(QJsonObject{}, size, true);
            extra->setText(tr("+%1").arg(present.size() - shown));
            extra->setToolTip(tr("%1 more people").arg(present.size() - shown));
            extra->setParent(stack);
            extra->move(shown * step, 0);
        }
        m_presentAvatars->addWidget(stack);
    }
    updateCountdowns();
}

void SocialPage::updateCountdowns()
{
    const auto now = QDateTime::currentDateTimeUtc();
    for (const auto& countdown : m_countdowns) {
        const qint64 seconds = qMax<qint64>(0, (now.msecsTo(countdown.end) + 999) / 1000);
        countdown.label->setText(QString("%1 %2:%3").arg(countdown.prefix)
            .arg(seconds / 60, 2, 10, QLatin1Char('0')).arg(seconds % 60, 2, 10, QLatin1Char('0')));
    }
    if (!m_groupId.isEmpty() && m_taskDay != QDate::currentDate()) {
        renderTasks(true);
        refreshBoard();
    }
}

void SocialPage::updateFocus()
{
    const auto state = m_timer->state();
    m_focusTime->setText(m_timer->remainingText());
    m_focusStage->setText(m_timer->stageName());
    m_startPause->setText(state == PomodoroTimer::State::Running ? tr("Pause")
                          : state == PomodoroTimer::State::Paused ? tr("Resume") : tr("Start"));
}

void SocialPage::refreshTasks(quint64 room, quint64 request)
{
    const QDate day = QDate::currentDate();
    const auto current = [this, room, request, day] {
        return room == m_roomVersion && request == m_boardRequest && day == QDate::currentDate();
    };
    m_client->get("group_members?select=user_id,share_tasks&group_id=eq." + m_groupId,
        guarded([this, current, day](bool ok, const QJsonValue& data, const QString& error) {
            if (!current())
                return;
            if (!ok) {
                m_sharedTasks = {};
                m_taskSharers.clear();
                m_tasksLoaded = false;
                renderTasks(true);
                message(m_taskMessage, error, true);
                return;
            }
            QSet<QString> sharers;
            for (const auto& value : data.toArray()) {
                const auto member = value.toObject();
                if (member["share_tasks"].toBool())
                    sharers.insert(member["user_id"].toString());
            }
            m_client->rpc("group_tasks", {{"g", m_groupId}, {"day", day.toString(Qt::ISODate)}},
                guarded([this, current, sharers](bool ok, const QJsonValue& tasks, const QString& error) {
                    if (!current())
                        return;
                    m_taskSharers = sharers;
                    m_sharedTasks = ok ? tasks.toArray() : QJsonArray();
                    m_tasksLoaded = ok;
                    renderTasks(true);
                    message(m_taskMessage, error, !ok);
                }));
        }));
}

void SocialPage::renderTasks(bool force)
{
    const QDate day = QDate::currentDate();
    QJsonArray local;
    for (const auto* task : m_store->tasksOn(day))
        local.append(QJsonObject{{"id", task->id}, {"title", task->title}, {"done", task->isDoneOn(day)}});
    if (!force && local == m_localTasks && day == m_taskDay)
        return;
    if (day != m_taskDay && !m_preview) {
        m_sharedTasks = {};
        m_tasksLoaded = false;
    }
    m_taskDay = day;
    m_localTasks = local;

    auto* previousFocus = QApplication::focusWidget();
    const bool editing = previousFocus && previousFocus->objectName() == "RoomTaskDraft";
    const int cursor = editing ? static_cast<QLineEdit*>(previousFocus)->cursorPosition() : 0;
    Ui::clearLayout(m_taskGrid);
    m_taskCards.clear();
    QList<QJsonObject> members;
    const QString me = ownId();
    for (const auto& value : m_members) {
        const auto member = value.toObject();
        if (member["user_id"].toString() == me)
            members.prepend(member);
        else
            members.append(member);
    }
    QLineEdit* draft = nullptr;
    for (const auto& member : members) {
        const QString id = member["user_id"].toString();
        const bool own = id == me;
        const QString name = member["username"].toString(tr("Member"));
        const bool shares = m_taskSharers.contains(id);
        QJsonArray tasks;
        if (own) {
            tasks = local;
        } else if (shares && m_tasksLoaded) {
            for (const auto& v : m_sharedTasks) {
                if (v.toObject()["user_id"].toString() == id)
                    tasks.append(v);
            }
        }
        int done = 0;
        for (const auto& value : tasks)
            done += value.toObject()["done"].toBool();

        const auto color = memberColor(member);
        auto* card = Ui::card();
        auto* col = cardLayout(card);
        auto* header = new QFrame;
        header->setObjectName("RoomTaskHeader");
        header->setStyleSheet(QString("#RoomTaskHeader{background:%1; border-radius:%2px;}")
            .arg(Theme::mix(Theme::Surface, color, 0.21).name()).arg(Theme::RadiusControl));
        auto* headerCol = new QVBoxLayout(header);
        headerCol->setContentsMargins(10, 8, 10, 8);
        auto* headerRow = new QHBoxLayout;
        auto* memberName = plainLabel(own ? tr("%1 (you)").arg(name) : name, "subtitle");
        memberName->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        headerRow->addWidget(memberName, 1);
        const bool taskProgress = own || (shares && m_tasksLoaded);
        const int percent = taskProgress ? (tasks.isEmpty() ? 0 : done * 100 / tasks.size())
            : member["goal_percent"].toInt(-1);
        if (percent >= 0) {
            auto* progress = Ui::pill(taskProgress ? tr("%1%").arg(percent) : tr("%1% goal").arg(percent), color);
            progress->setToolTip(taskProgress ? tr("%1 of %2 tasks done").arg(done).arg(tasks.size())
                                               : tr("Daily focus goal"));
            headerRow->addWidget(progress);
        }
        headerCol->addLayout(headerRow);
        if (percent >= 0) {
            auto* bar = new QProgressBar;
            bar->setTextVisible(false);
            bar->setFixedHeight(4);
            bar->setValue(percent);
            bar->setAccessibleName(taskProgress ? tr("Task completion") : tr("Daily focus goal"));
            bar->setStyleSheet(QString("QProgressBar{background:%1;border:0;border-radius:2px;}"
                                       "QProgressBar::chunk{background:%2;border-radius:2px;}")
                               .arg(Theme::SurfaceAlt.name(), color.name()));
            headerCol->addWidget(bar);
        }
        col->addWidget(header);

        if (!own && !m_tasksLoaded) {
            col->addWidget(plainLabel(tr("Shared tasks unavailable."), "caption"));
        } else if (!own && !shares) {
            col->addWidget(plainLabel(tr("%1 keeps tasks private.").arg(name), "caption"));
        } else if (tasks.isEmpty()) {
            col->addWidget(plainLabel(tr("No tasks for today."), "caption"));
        }
        bool hasCurrent = false;
        for (const auto& value : tasks) {
            const auto task = value.toObject();
            const QString title = task["title"].toString();
            const bool checked = task["done"].toBool();
            auto* line = new QHBoxLayout;
            auto* check = new QCheckBox;
            check->setChecked(checked);
            check->setAccessibleName(title);
            auto* label = plainLabel(title, checked ? "muted" : nullptr);
            label->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
            if (checked)
                label->setStyleSheet("text-decoration: line-through;");
            line->addWidget(check, 0, Qt::AlignTop);
            line->addWidget(label, 1);
            if (!checked && !hasCurrent) {
                line->addWidget(Ui::pill(tr("CURRENT"), Theme::Accent), 0, Qt::AlignTop);
                hasCurrent = true;
            }
            if (own) {
                const QString taskId = task["id"].toString();
                connect(check, &QCheckBox::clicked, this, [this, taskId, day](bool done) {
                    m_store->setTaskDone(taskId, day, done);
                });
                auto* edit = Ui::iconButton(Ui::Glyph::Edit, tr("Edit task"));
                edit->setAccessibleName(tr("Edit %1").arg(title));
                connect(edit, &QPushButton::clicked, this, [this, taskId] { emit editTaskRequested(taskId); });
                line->addWidget(edit, 0, Qt::AlignTop);
            } else {
                check->setDisabled(true);
            }
            col->addLayout(line);
        }
        col->addStretch();
        if (own) {
            auto* addRow = new QHBoxLayout;
            draft = new QLineEdit(m_taskDraft);
            draft->setObjectName("RoomTaskDraft");
            draft->setPlaceholderText(tr("What's next?"));
            draft->setAccessibleName(tr("New task title"));
            auto* add = Ui::iconButton(Ui::Glyph::Add, tr("Add task for today"));
            addRow->addWidget(draft, 1);
            addRow->addWidget(add);
            col->addLayout(addRow);
            connect(draft, &QLineEdit::textChanged, this, [this](const QString& text) { m_taskDraft = text; });
            connect(draft, &QLineEdit::returnPressed, add, &QPushButton::click);
            connect(add, &QPushButton::clicked, this, [this, draft = draft] {
                const QString title = draft->text().trimmed();
                if (title.isEmpty())
                    return;
                PlannerTask task;
                task.id = DataStore::newId();
                task.title = title;
                task.date = QDate::currentDate();
                draft->clear();
                m_store->tasks.append(task);
                m_store->commit();
            });
        }
        m_taskCards.append(card);
    }
    reflowRoom();
    if (editing && draft) {
        draft->setFocus();
        draft->setCursorPosition(cursor);
    }
}

void SocialPage::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    reflowRoom();
}

void SocialPage::reflowRoom()
{
    const int available = qMin(1700, width() - 2 * Theme::PagePadding - 28);
    const auto direction = available >= 940 ? QBoxLayout::LeftToRight : QBoxLayout::TopToBottom;
    m_roomTop->setDirection(direction);
    m_roomBottom->setDirection(direction);
    const int columns = qBound(1, (available + Theme::Gap) / (270 + Theme::Gap), 5);
    while (auto* item = m_taskGrid->takeAt(0))
        delete item;
    for (int i = 0; i < 5; ++i)
        m_taskGrid->setColumnStretch(i, i < columns && i < m_taskCards.size() ? 1 : 0);
    for (int i = 0; i < m_taskCards.size(); ++i)
        m_taskGrid->addWidget(m_taskCards[i], i / columns, i % columns);
}

void SocialPage::loadPreview()
{
    m_groups->addItem(tr("Sample Study Club"), "preview-room");
    m_groups->setItemData(0, "DEMO42", Qt::UserRole + 1);
    selectGroup();
    m_referralCode->setText("DEMO2026");
    m_history->setText(tr("Sample referrals · 1 successful"));
    m_history->show();
    for (auto* option : m_shareOptions)
        option->setChecked(true);
    m_shareOptions[1]->setChecked(false);
    m_sharing->setDisabled(true);

    const auto now = QDateTime::currentDateTimeUtc();
    const QStringList ids = {ownId(), "preview-ari", "preview-jules", "preview-riley", "preview-sam"};
    const QStringList names = {"Demo Guest", "Ari Example", "Jules Sample", "Riley Demo", "Sam Placeholder"};
    const QStringList states = {"online", "focusing", "break", "studying", "offline"};
    QJsonArray members;
    QJsonArray history;
    const QDate lastMonday = now.date().addDays(-6 - now.date().dayOfWeek());
    for (int i = 0; i < ids.size(); ++i) {
        const int seconds = (5 - i) * 2400;
        QJsonObject member{{"user_id", ids[i]}, {"username", names[i]}, {"state", states[i]},
                           {"is_owner", i == 1}, {"joined_at", now.addDays(-14).toString(Qt::ISODate)},
                           {"week_seconds", seconds}, {"goal_percent", 90 - 15 * i}, {"rank", i + 1}};
        if (i == 1 || i == 2)
            member["ends_at"] = now.addSecs(i == 1 ? 1136 : 244).toString(Qt::ISODate);
        members.append(member);
        if (i < 3)
            history.append(QJsonObject{{"week_start", lastMonday.toString(Qt::ISODate)},
                                       {"username", names[i]}, {"week_seconds", seconds}, {"place", i + 1}});
    }
    m_taskDay = QDate::currentDate();
    m_taskSharers = {ids[1], ids[2], ids[3]};
    m_sharedTasks = {
        QJsonObject{{"user_id", ids[1]}, {"title", "Read chapter four"}, {"done", false}},
        QJsonObject{{"user_id", ids[1]}, {"title", "Review practice notes"}, {"done", true}},
        QJsonObject{{"user_id", ids[2]}, {"title", "Outline the essay"}, {"done", false}},
        QJsonObject{{"user_id", ids[3]}, {"title", "Finish vocabulary review"}, {"done", true}}
    };
    m_tasksLoaded = true;
    renderBoard(members);
    renderTasks(true);
    renderHistory(history);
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
