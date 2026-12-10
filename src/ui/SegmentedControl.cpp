#include "SegmentedControl.h"

#include <QHBoxLayout>
#include <QPushButton>

SegmentedControl::SegmentedControl(QWidget* parent) : QFrame(parent)
{
    setObjectName("Segmented");
    setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Fixed);
    m_layout = new QHBoxLayout(this);
    m_layout->setContentsMargins(4, 4, 4, 4);
    m_layout->setSpacing(4);
    connect(&m_group, &QButtonGroup::idClicked, this, &SegmentedControl::currentChanged);
}

void SegmentedControl::addSegment(const QString& text)
{
    auto* b = new QPushButton(text, this);
    b->setCheckable(true);
    b->setProperty("segment", true);
    b->setCursor(Qt::PointingHandCursor);
    m_group.addButton(b, m_group.buttons().size());
    m_layout->addWidget(b);
    if (m_group.buttons().size() == 1)
        b->setChecked(true);
}

void SegmentedControl::setCurrentIndex(int index)
{
    if (QAbstractButton* b = m_group.button(index)) {
        b->setChecked(true);
        emit currentChanged(index);
    }
}
