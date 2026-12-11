#include "RewardsPage.h"

#include <QGridLayout>
#include <QInputDialog>
#include <QLineEdit>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPainter>
#include <QProgressBar>
#include <QPushButton>
#include <QScrollArea>
#include <QVBoxLayout>

#include "PetArt.h"
#include "models/CompanionPack.h"
#include "Theme.h"
#include "UiHelpers.h"
#include "data/DataStore.h"

namespace {

// First idle frame of a companion, cropped to the character. Cached: each
// atlas is read once, and only while the shop is shown.
QPixmap companionPreview(const QString& shopId)
{
    static QHash<QString, QPixmap> cache;
    if (cache.contains(shopId))
        return cache.value(shopId);
    QPixmap result;
    if (const CompanionPack* pack = CompanionPack::find(shopId)) {
        const QImage atlas(pack->atlasPath());
        const QList<int> idle = pack->animations.value("idle").frames;
        if (!atlas.isNull() && !idle.isEmpty()) {
            const int f = idle.first();
            const QImage cell = atlas.copy((f % pack->perRow) * pack->cell.width(),
                                           (f / pack->perRow) * pack->cell.height(),
                                           pack->cell.width(), pack->cell.height());
            // Trim the empty margin so small characters fill the preview.
            QRect used;
            for (int y = 0; y < cell.height(); ++y)
                for (int x = 0; x < cell.width(); ++x)
                    if (qAlpha(cell.pixel(x, y)) > 20)
                        used |= QRect(x, y, 1, 1);
            result = QPixmap::fromImage(cell.copy(used).scaledToHeight(180, Qt::SmoothTransformation));
        }
    }
    cache.insert(shopId, result);
    return result;
}

constexpr int ItemPrice = 500;
constexpr int TileWidth = 160;   // minimum tile width; decides how many columns fit
const QString UnlockAllCode = QStringLiteral("1908");   // unlocks the whole shop for free

// Painted preview of a shop item: the icon, the palette swatches or the pet.
class RewardPreview : public QWidget {
public:
    explicit RewardPreview(const RewardItem& item) : m_item(item) { setFixedHeight(96); }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const QRectF square((width() - 84) / 2.0, 6, 84, 84);
        switch (m_item.kind) {
        case RewardKind::Icon:
            Ui::paintAppIcon(p, square.adjusted(8, 8, -8, -8), Theme::iconColor(m_item.id));
            break;
        case RewardKind::Pet:
            PetArt::paintHead(p, square, m_item.id);
            break;
        case RewardKind::Companion: {
            const QPixmap still = companionPreview(m_item.id);
            if (!still.isNull()) {
                QPixmap fit = still.scaled(size() * devicePixelRatioF(), Qt::KeepAspectRatio,
                                           Qt::SmoothTransformation);
                fit.setDevicePixelRatio(devicePixelRatioF());   // sharp and the right size at 150-200 %
                const QSizeF shown = fit.deviceIndependentSize();
                p.drawPixmap(QPointF((width() - shown.width()) / 2, height() - shown.height()), fit);
            }
            break;
        }
        case RewardKind::Palette:
            for (const Theme::Palette& pal : Theme::palettes()) {
                if (pal.id != m_item.id)
                    continue;
                // Proportions follow the 60-30-10 rule.
                const QRectF r((width() - 150) / 2.0, 18, 150, 60);
                p.setPen(Qt::NoPen);
                p.setBrush(pal.background);
                p.drawRoundedRect(r, 10, 10);
                p.setBrush(pal.surface);
                p.drawRoundedRect(QRectF(r.left() + 10, r.top() + 10, 70, 40), 7, 7);
                p.setBrush(pal.primary);
                p.drawRoundedRect(QRectF(r.left() + 88, r.top() + 10, 52, 24), 7, 7);
                p.setBrush(pal.accent);
                p.drawRoundedRect(QRectF(r.left() + 88, r.top() + 38, 52, 12), 6, 6);
            }
            break;
        }
    }

private:
    RewardItem m_item;
};

} // namespace

RewardsPage::RewardsPage(DataStore* store, QWidget* parent) : QWidget(parent), m_store(store)
{
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(Theme::PagePadding, Theme::PagePadding, Theme::PagePadding, Theme::PagePadding);
    root->setSpacing(Theme::Gap);
    root->addLayout(Ui::pageHeader(
        Ui::label(tr("Rewards"), "title"),
        Ui::label(tr("Earn %1 ★ for every task, habit, focus session, deep work session and finished review.")
                      .arg(StarsPerAction), "subtitle")));

    auto* scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    auto* inner = new QWidget;
    auto* col = new QVBoxLayout(inner);
    col->setContentsMargins(0, 0, 10, 10);
    col->setSpacing(Theme::Gap);

    // Balance card.
    QFrame* balance = Ui::card();
    auto* balanceRow = new QHBoxLayout(balance);
    balanceRow->setContentsMargins(Theme::CardPadding, Theme::CardPadding, Theme::CardPadding, Theme::CardPadding);
    balanceRow->setSpacing(24);
    m_balance = Ui::label(QString(), "big");
    m_balance->setStyleSheet(QString("font-size:30pt; color:%1;").arg(Theme::Star.darker(115).name()));
    balanceRow->addWidget(m_balance);
    auto* info = new QVBoxLayout;
    info->addStretch();
    m_balanceInfo = Ui::label(QString(), "muted");
    m_progress = new QProgressBar;
    m_progress->setTextVisible(false);
    m_progress->setRange(0, ItemPrice);
    m_progress->setStyleSheet(QString("QProgressBar::chunk{background:%1;}").arg(Theme::Accent.name()));
    info->addWidget(m_balanceInfo);
    info->addWidget(m_progress);
    info->addStretch();
    balanceRow->addLayout(info, 1);
    QPushButton* redeem = Ui::button(tr("Redeem code"), "ghost");
    redeem->setIcon(Ui::glyphIcon(Ui::Glyph::Star, Theme::PrimaryDark));
    connect(redeem, &QPushButton::clicked, this, &RewardsPage::redeemCode);
    balanceRow->addWidget(redeem);
    col->addWidget(balance);

    m_sections = new QVBoxLayout;
    m_sections->setSpacing(Theme::Gap);
    col->addLayout(m_sections);
    col->addStretch();
    scroll->setWidget(inner);
    root->addWidget(scroll, 1);

    connect(m_store, &DataStore::changed, this, &RewardsPage::refresh);
    refresh();
}

void RewardsPage::refresh()
{
    const Rewards& r = m_store->rewards;
    m_balance->setText(QString("★ %1").arg(r.stars));
    if (r.stars >= ItemPrice)
        m_balanceInfo->setText(tr("You can buy something new! %1 stars earned in total.").arg(r.totalEarned));
    else
        m_balanceInfo->setText(tr("%1 more stars until your next reward · %2 earned in total")
                                   .arg(ItemPrice - r.stars).arg(r.totalEarned));
    m_progress->setValue(qMin(r.stars, ItemPrice));

    Ui::clearLayout(m_sections);
    m_sections->addWidget(section(tr("Special companions"),
                                  tr("Animated characters that live in the sidebar: they study while you "
                                     "focus, rest on breaks and celebrate your wins."),
                                  RewardKind::Companion));
    m_sections->addWidget(section(tr("Pets"), tr("A pet that walks along the bottom and motivates you."),
                                  RewardKind::Pet));
    m_sections->addWidget(section(tr("Color palettes"), tr("Restyle the whole app."), RewardKind::Palette));
    m_sections->addWidget(section(tr("App icons"), tr("Changes the window and taskbar icon."), RewardKind::Icon));
}

QWidget* RewardsPage::section(const QString& title, const QString& subtitle, RewardKind kind)
{
    QFrame* card = Ui::card();
    auto* col = new QVBoxLayout(card);
    col->setContentsMargins(Theme::CardPadding, Theme::CardPadding, Theme::CardPadding, Theme::CardPadding);
    col->setSpacing(12);
    col->addWidget(Ui::label(title, "section"));
    col->addWidget(Ui::label(subtitle, "caption"));

    auto* grid = new QGridLayout;
    grid->setSpacing(14);
    int i = 0;
    for (const RewardItem& item : rewardCatalog())
        if (item.kind == kind) {
            grid->addWidget(tile(item), i / m_columns, i % m_columns);
            ++i;
        }
    // The original premium companion is announced even before its art is installed.
    if (kind == RewardKind::Companion && !findReward(OriginalCompanionId)) {
        auto* soon = new QFrame;
        soon->setObjectName("RewardTile");
        soon->setStyleSheet(QString("#RewardTile{background:%1; border-radius:12px; border:2px dashed %2;}")
                                .arg(Theme::Input.name(), Theme::Accent.name()));
        soon->setMinimumWidth(TileWidth);
        auto* c = new QVBoxLayout(soon);
        c->setContentsMargins(12, 12, 12, 12);
        QLabel* star = Ui::label("★");
        star->setAlignment(Qt::AlignCenter);
        star->setStyleSheet(QString("font-size:40pt; color:%1;").arg(Theme::Accent.name()));
        c->addWidget(star, 1);
        QLabel* name = Ui::label(tr("Original companion"));
        name->setStyleSheet("font-weight:600; font-size:11pt;");
        name->setAlignment(Qt::AlignCenter);
        c->addWidget(name);
        QLabel* desc = Ui::label(tr("A premium productivity buddy made just for Focal. Coming soon · %1 ★")
                                     .arg(OriginalCompanionPrice), "caption");
        desc->setWordWrap(true);
        desc->setAlignment(Qt::AlignCenter);
        c->addWidget(desc);
        grid->addWidget(soon, i / m_columns, i % m_columns);
        ++i;
    }
    if (i == 0)
        col->addWidget(Ui::label(tr("Nothing here yet."), "muted"));
    for (int c = 0; c < m_columns; ++c)
        grid->setColumnStretch(c, 1);
    col->addLayout(grid);
    return card;
}

QWidget* RewardsPage::tile(const RewardItem& item)
{
    const Rewards& r = m_store->rewards;
    const bool owned = r.owns(item.id);
    const bool active = item.id == r.icon || item.id == r.palette || r.pets.contains(item.id);

    auto* tile = new QFrame;
    tile->setObjectName("RewardTile");
    tile->setStyleSheet(QString("#RewardTile{background:%1; border-radius:12px; border:2px solid %2;}")
                            .arg(Theme::Input.name(), active ? Theme::Primary.name() : Theme::Input.name()));
    tile->setMinimumWidth(TileWidth);
    auto* col = new QVBoxLayout(tile);
    col->setContentsMargins(12, 12, 12, 12);
    col->setSpacing(6);
    col->addWidget(new RewardPreview(item));
    QLabel* name = Ui::label(item.name);
    name->setStyleSheet("font-weight:600; font-size:11pt;");
    name->setAlignment(Qt::AlignCenter);
    col->addWidget(name);
    QLabel* desc = Ui::label(item.description, "caption");
    desc->setWordWrap(true);
    desc->setAlignment(Qt::AlignCenter);
    desc->setMinimumHeight(32);
    col->addWidget(desc);

    QPushButton* action = nullptr;
    const bool isPet = item.kind == RewardKind::Pet || item.kind == RewardKind::Companion;
    if (!owned) {
        action = Ui::button(tr("Buy · %1 ★").arg(item.price), "primary");
        if (r.stars < item.price) {
            action->setEnabled(false);
            action->setToolTip(tr("%1 more stars needed").arg(item.price - r.stars));
        }
        connect(action, &QPushButton::clicked, this, [this, item] { buy(item); });
    } else if (active) {
        action = Ui::button(isPet ? tr("Put away") : tr("In use"), "ghost");
        action->setEnabled(isPet);
        connect(action, &QPushButton::clicked, this, [this, item] {
            m_store->rewards.pets.removeAll(item.id);
            m_store->commit();
            emit appearanceChanged();
        });
    } else {
        action = Ui::button(isPet ? tr("Choose") : tr("Use"), "secondary");
        connect(action, &QPushButton::clicked, this, [this, item] { use(item); });
    }
    col->addWidget(action);
    return tile;
}

void RewardsPage::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    // As many tile columns as fit (2 to 5); rebuild only when that number changes.
    const int usable = width() - 2 * Theme::PagePadding - 2 * Theme::CardPadding - 30;
    const int columns = qBound(2, usable / (TileWidth + 14), 5);
    if (columns != m_columns) {
        m_columns = columns;
        refresh();
    }
}

void RewardsPage::redeemCode()
{
    bool ok = false;
    const QString code = QInputDialog::getText(this, tr("Redeem code"), tr("Enter your code"),
                                               QLineEdit::Normal, QString(), &ok).trimmed();
    if (!ok || code.isEmpty())
        return;
    if (code != UnlockAllCode) {
        QMessageBox::information(this, tr("Redeem code"), tr("That code isn't valid."));
        return;
    }
    m_store->rewards.unlockAll();
    m_store->commit();
    QMessageBox::information(this, tr("Redeem code"),
                             tr("Everything in the shop is now yours! Pick your icons, palettes and pets."));
}

void RewardsPage::buy(const RewardItem& item)
{
    if (QMessageBox::question(this, tr("Buy %1").arg(item.name),
                              tr("Spend %1 ★ on %2?").arg(item.price).arg(item.name)) != QMessageBox::Yes)
        return;
    if (m_store->buyReward(item.id))
        use(item);   // apply the new item right away
}

void RewardsPage::use(const RewardItem& item)
{
    Rewards& r = m_store->rewards;
    switch (item.kind) {
    case RewardKind::Icon:    r.icon = item.id; break;
    case RewardKind::Palette: r.palette = item.id; break;
    case RewardKind::Pet:
    case RewardKind::Companion: r.pets = {item.id}; break;   // one companion: replaces the current one
    }
    m_store->commit();
    emit appearanceChanged();
}
