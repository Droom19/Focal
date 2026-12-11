#pragma once

#include <QDate>
#include <QMainWindow>

class AvatarWidget;
class DataStore;
class QLabel;
class RoamingPet;
class PlannerPage;
class PomodoroTimer;
class QButtonGroup;
class QPushButton;
class QStackedWidget;
class CalculatorPage;
class SupabaseClient;
class SyncService;
class CompanionStage;
class StudyPage;

// Main window: left sidebar navigation (Today, Study, Habits & Deep Work,
// Planner, Rewards, Settings), the star counter, the optional pet, and the
// page area. The Pomodoro timer is owned outside so it survives a rebuild.
class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    MainWindow(DataStore* store, PomodoroTimer* timer, SupabaseClient* account, SyncService* sync,
               QWidget* parent = nullptr);

    void showTodayReminder();   // "You have N things today", if any
    void showRewards();

    // Remembered across window rebuilds so leaving full screen restores correctly.
    bool wasMaximizedBeforeFullScreen() const { return m_wasMaximized; }
    void setMaximizedBeforeFullScreen(bool maximized) { m_wasMaximized = maximized; }

signals:
    // Palette, icon or pet changed: main() rebuilds the window with the new look.
    void appearanceChanged();

protected:
    void closeEvent(QCloseEvent* event) override;   // warns about changes not yet saved

private:
    void navigate(int index);
    void openSettings();
    void showProfilePopup();
    void editProfile();
    void leaveFullScreen();   // back to maximized or normal, as before F11
    bool okToQuit();          // false if unsaved changes must keep Focal open

    DataStore* m_store;
    PomodoroTimer* m_timer;
    QStackedWidget* m_pages;
    QButtonGroup* m_nav;
    StudyPage* m_study;
    PlannerPage* m_planner;
    CalculatorPage* m_calculator;
    QPushButton* m_stars;
    QList<RoamingPet*> m_pets;
    CompanionStage* m_companion = nullptr;   // animated character in the sidebar, if any
    QDate m_goalDay;   // day the daily focus goal was last reached (celebrated once per day)
    QPushButton* m_userBar;
    AvatarWidget* m_userAvatar;
    QLabel* m_userName;
    QLabel* m_userHandle;
    bool m_wasMaximized = false;
    QDate m_shownDate = QDate::currentDate();   // to notice when the day changes
};
