#include "mainwindow.h"

#include <QApplication>
#include <QCloseEvent>
#include <QHBoxLayout>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QTime>
#include <QVBoxLayout>

#include "gamethread.h"

MainWindow::MainWindow(GameThread* game, const QString& connType, bool quitOnEnd, QWidget* parent)
    : QWidget(parent), game_(game), quitOnEnd_(quitOnEnd) {
    setWindowTitle(QStringLiteral("Волк и козлята - хост (%1)").arg(connType));
    resize(720, 440);

    stateLabel_ = new QLabel(QStringLiteral("Ожидание козлёнка..."));
    timerLabel_ = new QLabel;
    spin_ = new QSpinBox;
    spin_->setRange(1, 100);
    spin_->setValue(50);
    button_ = new QPushButton(QStringLiteral("Бросить число волка"));
    button_->setEnabled(false);
    log_ = new QPlainTextEdit;
    log_->setReadOnly(true);

    auto* row = new QHBoxLayout;
    row->addWidget(new QLabel(QStringLiteral("Число волка (1-100):")));
    row->addWidget(spin_);
    row->addWidget(button_);
    row->addWidget(timerLabel_, 1);

    auto* col = new QVBoxLayout(this);
    col->addWidget(stateLabel_);
    col->addLayout(row);
    col->addWidget(log_, 1);

    tick_.setInterval(100);
    connect(&tick_, &QTimer::timeout, this, &MainWindow::onTick);
    connect(button_, &QPushButton::clicked, this, &MainWindow::onSend);
    connect(game_, &GameThread::waitingForWolf, this, &MainWindow::onWaiting);
    connect(game_, &GameThread::status, this, &MainWindow::onStatus);
    connect(game_, &GameThread::roundFinished, this, &MainWindow::onRound);
    connect(game_, &GameThread::gameFinished, this, &MainWindow::onFinished);
}

void MainWindow::append(const QString& text) {
    log_->appendPlainText(QTime::currentTime().toString(QStringLiteral("HH:mm:ss")) + QStringLiteral("  ") + text);
}

void MainWindow::onWaiting(int round, int timeoutMs) {
    timeoutMs_ = timeoutMs;
    stateLabel_->setText(QStringLiteral("Ход %1: введите число волка").arg(round));
    button_->setEnabled(true);
    elapsed_.start();
    tick_.start();
    onTick();
}

void MainWindow::onSend() {
    button_->setEnabled(false);
    tick_.stop();
    timerLabel_->setText(QStringLiteral("Число отправлено"));
    game_->submitWolfNumber(spin_->value());
}

void MainWindow::onTick() {
    const int left = timeoutMs_ - static_cast<int>(elapsed_.elapsed());
    if (left <= 0) {
        tick_.stop();
        button_->setEnabled(false);
        timerLabel_->setText(QStringLiteral("Время вышло - число выбирается случайно"));
        return;
    }
    timerLabel_->setText(QStringLiteral("Осталось: %1 с").arg(left / 1000.0, 0, 'f', 1));
}

void MainWindow::onStatus(const QString& text) {
    stateLabel_->setText(text);
    append(text);
}

void MainWindow::onRound(const QString& text) { append(text); }

void MainWindow::onFinished(bool ok) {
    tick_.stop();
    button_->setEnabled(false);
    timerLabel_->clear();
    stateLabel_->setText(ok ? QStringLiteral("Игра завершена") : QStringLiteral("Игра прервана из-за ошибки связи"));
    if (quitOnEnd_) QTimer::singleShot(0, qApp, [ok] { QApplication::exit(ok ? 0 : 1); });
}

void MainWindow::closeEvent(QCloseEvent* ev) {
    game_->requestStop();
    game_->wait();   // игровой поток сообщит козлёнку об окончании и дождётся его завершения
    ev->accept();
}
