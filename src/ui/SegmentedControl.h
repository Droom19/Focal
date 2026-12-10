#pragma once

#include <QButtonGroup>
#include <QFrame>

class QHBoxLayout;

// Pill-shaped row of mutually exclusive buttons used for sub-tabs.
class SegmentedControl : public QFrame {
    Q_OBJECT
public:
    explicit SegmentedControl(QWidget* parent = nullptr);
    void addSegment(const QString& text);
    void setCurrentIndex(int index);
    int currentIndex() const { return m_group.checkedId(); }

signals:
    void currentChanged(int index);

private:
    QHBoxLayout* m_layout;
    QButtonGroup m_group;
};
