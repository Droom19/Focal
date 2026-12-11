#pragma once

#include <QWidget>

class QLabel;
class QLineEdit;
class QVBoxLayout;
class SegmentedControl;

// Scientific calculator: an editable expression (type or use the keypad),
// a live preview, Degrees/Radians, and a history of this session's results.
class CalculatorPage : public QWidget {
    Q_OBJECT
public:
    explicit CalculatorPage(QWidget* parent = nullptr);

    void focusInput();   // put the cursor in the expression field

private:
    void insert(const QString& text);
    void evaluate();         // "=": show the result and add it to the history
    void updatePreview();
    void refreshHistory();

    QLineEdit* m_input;
    QLabel* m_preview;
    SegmentedControl* m_angle;   // 0 = Degrees, 1 = Radians
    QVBoxLayout* m_history;
};
