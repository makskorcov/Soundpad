
#pragma once
#include <QWidget>
#include <QLabel>
#include <QVBoxLayout>
#include <QTimer>
#include <QPixmap>
#include <QScreen>
#include <QCoreApplication>
#include <QFile>
#include <functional>


class Zastavka : public QWidget
{
public:
    std::function<void()> onFinished;

    explicit Zastavka(QWidget *parent = nullptr)
        : QWidget(parent, Qt::SplashScreen | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint)
    {
        setFixedSize(480, 280);
        auto *lay = new QVBoxLayout(this);
        lay->setContentsMargins(0, 0, 0, 0);

        auto *label = new QLabel(this);
        label->setAlignment(Qt::AlignCenter);
        QString imgPath = QCoreApplication::applicationDirPath() + "~/soundpadm/ksnip_20261014-1805111.png";
        if (QFile::exists(imgPath)) {
            label->setPixmap(QPixmap(imgPath).scaled(size(), Qt::KeepAspectRatio, Qt::SmoothTransformation));
        } else {
            label->setText("Soundpad\nfor Linux");
            label->setStyleSheet("font-size: 36px; font-weight: bold; color: #FF5500; background-color: #2d2d2d;");
        }
        lay->addWidget(label);

        if (screen()) move(screen()->availableGeometry().center() - rect().center());

        timer = new QTimer(this);
        timer->setInterval(100);
        connect(timer, &QTimer::timeout, this, [this]() {
            opacity -= 0.02;
            if (opacity <= 0.0) {
                timer->stop();
                if (onFinished) onFinished();
                close();
                return;
            }
            setWindowOpacity(opacity);
        });
    }

    void start() { show(); timer->start(); }

private:
    QTimer *timer;
    double opacity = 1.0;
};
