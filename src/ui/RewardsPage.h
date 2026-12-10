#pragma once

#include <QWidget>

#include "models/Rewards.h"

class DataStore;
class QLabel;
class QProgressBar;
class QVBoxLayout;

// Rewards: star balance and the shop (app icons, color palettes, pets).
// Every item costs 500 stars; owned items can be switched at any time.
class RewardsPage : public QWidget {
    Q_OBJECT
public:
    explicit RewardsPage(DataStore* store, QWidget* parent = nullptr);

signals:
    // Icon, palette or pet changed: the main window rebuilds itself.
    void appearanceChanged();

protected:
    void resizeEvent(QResizeEvent* event) override;

private:
    int m_columns = 5;
    void refresh();
    QWidget* section(const QString& title, const QString& subtitle, RewardKind kind);
    QWidget* tile(const RewardItem& item);
    void buy(const RewardItem& item);
    void redeemCode();
    void use(const RewardItem& item);

    DataStore* m_store;
    QLabel* m_balance;
    QLabel* m_balanceInfo;
    QProgressBar* m_progress;
    QVBoxLayout* m_sections;
};
