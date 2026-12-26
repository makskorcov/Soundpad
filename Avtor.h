
#pragma once
#include <QDialog>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>
#include <QPixmap>
#include <QCoreApplication>
#include <QFile>
#include <QStringList>


class Avtor : public QDialog
{
public:
    explicit Avtor(QWidget *parent = nullptr) : QDialog(parent)
    {
        setWindowTitle("About author");
        auto *lay = new QVBoxLayout(this);


        QString imgPath = QCoreApplication::applicationDirPath() + "/photo_2026-10-04_14-08-15.jpg";
        if (QFile::exists(imgPath)) {
            auto *pic = new QLabel(this);
            pic->setPixmap(QPixmap(imgPath).scaledToWidth(160, Qt::SmoothTransformation));
            pic->setAlignment(Qt::AlignCenter);
            lay->addWidget(pic);
        }

        QStringList lines{
            "Курсова робота",
            "Тема: Soundpad для Linux",
            "Виконав: Корчов Максим Вадимович",
            "Група: 31KI"
        };
        for (const QString &t : lines) {
            auto *lbl = new QLabel(t, this);
            lbl->setAlignment(Qt::AlignCenter);
            lay->addWidget(lbl);
        }

        auto *ok = new QPushButton("OK", this);
        lay->addWidget(ok);
        connect(ok, &QPushButton::clicked, this, &QDialog::accept);
    }
};
