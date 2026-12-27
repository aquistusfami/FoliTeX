#pragma once

#include <QWidget>
#include <memory>

class WindowsTerminal : public QWidget
{
    Q_OBJECT
public:
    explicit WindowsTerminal(QWidget *parent = nullptr);
    ~WindowsTerminal() override;
    void start(const QString &program, const QStringList &arguments, const QString &directory);
    void stop();
    void paste(const QString &text, bool ask = false); // ask: confirm before line breaks act as Enter
    QString screenText() const; // the lines in view
    QString selectedText() const;
signals:
    void finished(const QString &error);
protected:
    void paintEvent(QPaintEvent *) override;
    void resizeEvent(QResizeEvent *) override;
    void keyPressEvent(QKeyEvent *) override;
    void inputMethodEvent(QInputMethodEvent *) override;
    void wheelEvent(QWheelEvent *) override;
    void mousePressEvent(QMouseEvent *) override;
    void mouseMoveEvent(QMouseEvent *) override;
    bool event(QEvent *) override;
private:
    struct Screen;
    struct Session;
    void readOutput();
    void resizeTerminal();
    void scrollBy(int lines); // positive: towards older output
    void extendSelection(const QPointF &point);
    std::unique_ptr<Screen> m_screen;
    std::shared_ptr<Session> m_session;
    int m_wheel = 0; // angle not yet scrolled
};
