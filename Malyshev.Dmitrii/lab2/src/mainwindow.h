#pragma once

#include <QElapsedTimer>
#include <QTimer>
#include <QWidget>

class GameThread;
class QLabel;
class QPlainTextEdit;
class QPushButton;
class QSpinBox;

// Окно хоста (волка): ввод числа волка и ход игры.
class MainWindow : public QWidget {
    Q_OBJECT
public:
    MainWindow(GameThread* game, const QString& connType, bool quitOnEnd, QWidget* parent = nullptr);

protected:
    void closeEvent(QCloseEvent* ev) override;

private slots:
    void onWaiting(int round, int timeoutMs);
    void onSend();
    void onTick();
    void onStatus(const QString& text);
    void onRound(const QString& text);
    void onFinished(bool ok);

private:
    void append(const QString& text);

    GameThread* game_;
    bool quitOnEnd_;
    int timeoutMs_ = 3000;

    QLabel* stateLabel_;
    QLabel* timerLabel_;
    QSpinBox* spin_;
    QPushButton* button_;
    QPlainTextEdit* log_;
    QTimer tick_;
    QElapsedTimer elapsed_;
};
