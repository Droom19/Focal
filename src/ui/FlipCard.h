#pragma once

#include <QPropertyAnimation>
#include <QWidget>

class QTextBrowser;

// Big flashcard that flips horizontally (front = question, back = answer).
class FlipCard : public QWidget {
    Q_OBJECT
    Q_PROPERTY(double flip READ flip WRITE setFlip)
public:
    explicit FlipCard(QWidget* parent = nullptr);

    void showCard(const QString& question, const QString& answer);  // shows the front
    void flipToAnswer();
    bool isShowingAnswer() const { return m_flip >= 0.5; }

    double flip() const { return m_flip; }
    void setFlip(double value);

signals:
    void answerShown();   // the flip animation finished

protected:
    void paintEvent(QPaintEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;

private:
    QRectF textRect() const;
    QFont textFont(bool back) const;
    void updateReader();   // shows the scrollable reader when the text doesn't fit

    QTextBrowser* m_reader;
    QString m_question, m_answer;
    double m_flip = 0.0;   // 0 = front, 1 = back
    QPropertyAnimation m_animation;
};
