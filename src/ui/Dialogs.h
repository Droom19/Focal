#pragma once

#include <QColor>
#include <QDialog>

#include "models/PlannerTask.h"

class DataStore;
class QButtonGroup;
class QCheckBox;
class QComboBox;
class QDateEdit;
class QLineEdit;
class QListWidget;
class QPlainTextEdit;
class QPushButton;
class QScrollArea;
class QSpinBox;
class QVBoxLayout;
class QTimeEdit;
class QWidget;

// Base class giving every dialog the same padding, title and button row.
class FocalDialog : public QDialog {
    Q_OBJECT
public:
    FocalDialog(const QString& title, QWidget* parent = nullptr);

protected:
    void showEvent(QShowEvent* event) override;
    // Sizes the dialog to its content, never larger than the screen (call after
    // the content changes size, e.g. when a section is shown or hidden).
    void fitToScreen();
    QVBoxLayout* body() const { return m_body; }
    // Adds an optional button on the left, then "Cancel" (optional), an
    // optional extra button and a primary button; returns the primary button.
    QPushButton* addButtons(const QString& okText, bool withCancel = true, QPushButton* extra = nullptr,
                            QPushButton* left = nullptr);

private:
    QVBoxLayout* m_body;
    QVBoxLayout* m_root;
    QWidget* m_bodyWidget;
    QScrollArea* m_scroll;
};

// First launch: asks for the user's name and daily focus goal.
class OnboardingDialog : public FocalDialog {
    Q_OBJECT
public:
    explicit OnboardingDialog(DataStore* store, QWidget* parent = nullptr);
    bool guestRequested() const { return m_guest; }   // "Try as a guest" was chosen

private:
    bool m_guest = false;
};

// Profile, Pomodoro, sound, appearance, companion, Discord, and data settings.
class SettingsDialog : public FocalDialog {
    Q_OBJECT
public:
    explicit SettingsDialog(DataStore* store, QWidget* parent = nullptr);
};

// Friendly "You have 3 things today" reminder shown at startup.
class TodayReminderDialog : public FocalDialog {
    Q_OBJECT
public:
    explicit TodayReminderDialog(DataStore* store, QWidget* parent = nullptr);
    bool openPlannerRequested() const { return m_openPlanner; }

private:
    bool m_openPlanner = false;
};

// Name + color (+ optional emoji). Used for habits and categories.
class NameColorDialog : public FocalDialog {
    Q_OBJECT
public:
    NameColorDialog(const QString& title, const QString& name, const QColor& color,
                    bool withEmoji, const QString& emoji = {}, QWidget* parent = nullptr);
    QString name() const;
    QString emoji() const;
    QColor color() const;

private:
    QLineEdit* m_name;
    QLineEdit* m_emoji = nullptr;
    QButtonGroup* m_swatches;
};

// Question / answer editor for one flashcard.
class CardDialog : public FocalDialog {
    Q_OBJECT
public:
    CardDialog(const QString& title, const QString& question, const QString& answer,
               QWidget* parent = nullptr);
    QString question() const;
    QString answer() const;

private:
    QPlainTextEdit* m_question;
    QPlainTextEdit* m_answer;
};

// Create or edit a planner task, including its repeat rule.
class TaskDialog : public FocalDialog {
    Q_OBJECT
public:
    TaskDialog(DataStore* store, const PlannerTask& task, bool isNew, QWidget* parent = nullptr);
    PlannerTask task() const;
    bool deleteRequested() const { return m_deleteRequested; }   // "Delete task" was clicked

private:
    PlannerTask m_task;
    bool m_deleteRequested = false;
    QLineEdit* m_title;
    QComboBox* m_category;
    QDateEdit* m_date;
    QCheckBox* m_hasTime;
    QTimeEdit* m_time;
    QSpinBox* m_minutes;
    QComboBox* m_repeat;
    QWidget* m_weekdayRow;
    QList<QCheckBox*> m_weekdays;
};

// Add, edit and delete planner categories.
class CategoriesDialog : public FocalDialog {
    Q_OBJECT
public:
    explicit CategoriesDialog(DataStore* store, QWidget* parent = nullptr);

private:
    void reload();
    DataStore* m_store;
    QListWidget* m_list;
};

// End of a deep-work session: 1-5 productivity rating and an optional note.
class RatingDialog : public FocalDialog {
    Q_OBJECT
public:
    RatingDialog(const QString& intention, int minutes, QWidget* parent = nullptr);
    int rating() const;
    QString note() const;

private:
    QButtonGroup* m_rating;
    QPlainTextEdit* m_note;
};
