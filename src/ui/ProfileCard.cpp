#include "ProfileCard.h"

#include <QGraphicsDropShadowEffect>
#include <QHBoxLayout>
#include <QLabel>
#include <QLocale>
#include <QMenu>
#include <QPainter>
#include <QPushButton>
#include <QVBoxLayout>

#include "AvatarWidget.h"
#include "BannerWidget.h"
#include "Theme.h"
#include "UiHelpers.h"
#include "data/DataStore.h"

namespace {

constexpr int CardWidth = 340;
constexpr int BannerH = 120;
constexpr int AvatarSize = 96;

QPushButton* actionButton(const QString& text, ushort glyph)
{
    QPushButton* b = Ui::button(text, "menu");
    b->setIcon(Ui::glyphIcon(glyph, Theme::PrimaryDark));
    return b;
}

QIcon presenceIcon(Presence p)
{
    return Ui::dotIcon(Theme::presenceColor(int(p)));
}

} // namespace

ProfileView ProfileView::fromStore(const DataStore& store)
{
    const Profile& p = store.profile;
    return {store.settings.userName, p.handle, p.note, p.bio, p.presence, p.nameColor,
            store.mediaPath(p.avatarFile), store.mediaPath(p.bannerFile)};
}

ProfileCard::ProfileCard(DataStore* store, bool live, bool withActions, QWidget* parent)
    : QFrame(parent), m_store(store)
{
    setProperty("card", true);
    setFixedWidth(CardWidth);
    auto* col = new QVBoxLayout(this);
    col->setContentsMargins(0, 0, 0, 16);
    col->setSpacing(0);

    // ---- Header: banner, overlapping avatar, note bubble (absolute positions) ----
    auto* header = new QWidget;
    header->setFixedSize(CardWidth, BannerH + AvatarSize / 2 + 10);
    m_banner = new BannerWidget(header);
    m_banner->setRoundedBottom(false);
    m_banner->setGeometry(0, 0, CardWidth, BannerH);
    m_avatar = new AvatarWidget(AvatarSize, header);
    m_avatar->move(16, BannerH - AvatarSize / 2);
    m_note = new QLabel(header);
    m_note->setProperty("role", "bubble");
    m_note->setWordWrap(true);
    m_note->setFixedWidth(CardWidth - AvatarSize - 40);
    col->addWidget(header);

    // ---- Body ------------------------------------------------------------------
    auto* body = new QVBoxLayout;
    body->setContentsMargins(18, 4, 18, 0);
    body->setSpacing(6);
    m_name = new QLabel;
    m_handle = Ui::label(QString(), "muted");
    m_badges = new QHBoxLayout;
    m_badges->setSpacing(4);
    body->addWidget(m_name);
    body->addWidget(m_handle);
    body->addLayout(m_badges);
    body->addSpacing(6);
    m_bio = new QLabel;
    m_bio->setWordWrap(true);
    body->addWidget(m_bio);
    m_since = Ui::label(QString(), "caption");
    body->addWidget(m_since);
    body->addSpacing(6);

    // Stats strip.
    auto* stats = new QFrame;
    stats->setObjectName("ProfileStats");
    auto* statsRow = new QHBoxLayout(stats);
    statsRow->setContentsMargins(12, 10, 12, 10);
    auto stat = [statsRow](const QString& caption, QLabel*& value) {
        auto* c = new QVBoxLayout;
        c->setSpacing(0);
        value = Ui::label(QString());
        value->setStyleSheet("font-weight:600; font-size:12pt;");
        c->addWidget(value, 0, Qt::AlignHCenter);
        c->addWidget(Ui::label(caption, "caption"), 0, Qt::AlignHCenter);
        statsRow->addLayout(c, 1);
    };
    stat(tr("day streak"), m_statStreak);
    stat(tr("focus this week"), m_statFocus);
    stat(tr("stars"), m_statStars);
    body->addWidget(stats);

    // Actions (popup only).
    if (withActions) {
        body->addSpacing(8);
        auto* actions = new QFrame;
        actions->setObjectName("ProfileStats");
        auto* list = new QVBoxLayout(actions);
        list->setContentsMargins(6, 6, 6, 6);
        list->setSpacing(0);
        QPushButton* edit = actionButton(tr("Edit profile"), Ui::Glyph::Edit);
        QPushButton* status = actionButton(tr("Set status"), Ui::Glyph::Clock);
        QPushButton* rewards = actionButton(tr("Rewards"), Ui::Glyph::Star);
        QPushButton* settings = actionButton(tr("Settings"), Ui::Glyph::Settings);
        for (QPushButton* b : {edit, status, rewards, settings})
            list->addWidget(b);
        body->addWidget(actions);

        connect(edit, &QPushButton::clicked, this, [this] { emit actionTriggered(); emit editProfileRequested(); });
        connect(rewards, &QPushButton::clicked, this, [this] { emit actionTriggered(); emit rewardsRequested(); });
        connect(settings, &QPushButton::clicked, this, [this] { emit actionTriggered(); emit settingsRequested(); });
        connect(status, &QPushButton::clicked, this, [this, status] {
            QMenu menu(this);
            for (Presence p : {Presence::Online, Presence::Focusing, Presence::Away, Presence::DoNotDisturb}) {
                QAction* a = menu.addAction(presenceIcon(p), presenceName(p));
                a->setData(int(p));
            }
            if (QAction* chosen = menu.exec(status->mapToGlobal(QPoint(status->width(), 0)))) {
                m_store->profile.presence = Presence(chosen->data().toInt());
                m_store->commit();
            }
        });
    }
    col->addLayout(body);

    if (live) {
        connect(m_store, &DataStore::changed, this, [this] { setView(ProfileView::fromStore(*m_store)); });
        setView(ProfileView::fromStore(*m_store));
    }
}

void ProfileCard::setView(const ProfileView& v)
{
    m_banner->setImagePath(v.bannerPath);
    m_avatar->setImagePath(v.avatarPath);
    m_avatar->setName(v.name, v.nameColor);
    m_avatar->setPresence(v.presence);

    m_note->setText(v.note.isEmpty() ? tr("What are you working on?") : v.note);
    m_note->setStyleSheet(v.note.isEmpty() ? QString("color:%1;").arg(Theme::TextMuted.name()) : QString());
    m_note->adjustSize();
    m_note->move(AvatarSize + 26, BannerH + 6);

    m_name->setText(v.name.isEmpty() ? tr("Your name") : v.name);
    m_name->setStyleSheet(QString("font-size:%1pt; font-weight:700; color:%2;")
                              .arg(Theme::ProfileNameSize).arg(v.nameColor.name()));
    QString handle = v.handle.isEmpty() ? QString() : "@" + v.handle + "  ·  ";
    m_handle->setText(handle + presenceName(v.presence));

    m_bio->setText(v.bio.isEmpty() ? tr("No bio yet. Add one in Edit profile.") : v.bio);
    m_bio->setStyleSheet(v.bio.isEmpty() ? QString("color:%1;").arg(Theme::TextMuted.name()) : QString());
    refreshStats();
}

void ProfileCard::refreshStats()
{
    const DataStore& s = *m_store;
    const int streak = s.currentStreak();
    m_statStreak->setText(QString::number(streak));
    const QDate monday = QDate::currentDate().addDays(1 - QDate::currentDate().dayOfWeek());
    int weekMinutes = 0;
    const QMap<QDate, int> byDay = s.focusMinutesByDay();
    for (auto it = byDay.cbegin(); it != byDay.cend(); ++it)
        if (it.key() >= monday)
            weekMinutes += it.value();
    m_statFocus->setText(Ui::minutesText(weekMinutes));
    m_statStars->setText(QString("★ %1").arg(s.rewards.stars));

    QDate first;
    for (const FocusSession& f : s.focusSessions)
        if (!first.isValid() || f.end.date() < first)
            first = f.end.date();
    m_since->setText(first.isValid()
        ? tr("Focusing with Focal since %1").arg(QLocale(QLocale::English).toString(first, "MMM d, yyyy"))
        : QString());

    int completedBlocks = 0;   // partial blocks count as time, not for this badge
    for (const FocusSession& f : s.focusSessions)
        completedBlocks += f.completed;

    // Badges are earned by using the app.
    struct Badge { QString emoji, tip; bool earned; };
    const QList<Badge> badges = {
        {"🔥", tr("Week streak: 7 days in a row"), s.bestStreak() >= 7 || streak >= 7},
        {"🍅", tr("Pomodoro pro: 10+ focus sessions"), completedBlocks >= 10},
        {"🧠", tr("Deep thinker: 3+ deep work sessions"), s.deepWork.size() >= 3},
        {"⭐", tr("Star collector: 1,000 stars earned"), s.rewards.totalEarned >= 1000},
        {"🎨", tr("Stylist: owns a color palette"), s.rewards.owned.join(',').contains("palette.")},
        {"🐾", tr("Pet friend: adopted a companion"), s.rewards.owned.join(',').contains("pet.")},
    };
    Ui::clearLayout(m_badges);
    for (const Badge& b : badges) {
        if (!b.earned)
            continue;
        QLabel* l = Ui::label(b.emoji);
        l->setObjectName("Badge");
        l->setToolTip(b.tip);
        m_badges->addWidget(l);
    }
    m_badges->addStretch();
}

ProfilePopup::ProfilePopup(DataStore* store, QWidget* parent)
    : QWidget(parent, Qt::Popup | Qt::FramelessWindowHint | Qt::NoDropShadowWindowHint)
{
    setAttribute(Qt::WA_TranslucentBackground);
    setAttribute(Qt::WA_DeleteOnClose);
    auto* col = new QVBoxLayout(this);
    col->setContentsMargins(18, 18, 18, 18);   // room for the shadow
    m_card = new ProfileCard(store, true, true);
    auto* shadow = new QGraphicsDropShadowEffect(m_card);
    shadow->setBlurRadius(30);
    shadow->setOffset(0, 6);
    QColor shadowColor = Theme::Shadow;   // a popup needs a stronger shadow than a card
    shadowColor.setAlpha(qMin(255, shadowColor.alpha() * 3));
    shadow->setColor(shadowColor);
    m_card->setGraphicsEffect(shadow);
    col->addWidget(m_card);
    connect(m_card, &ProfileCard::actionTriggered, this, &QWidget::close);
}
