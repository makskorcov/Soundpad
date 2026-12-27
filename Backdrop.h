#pragma once
#include <QWidget>
#include <QPainter>
#include <QImage>
#include <QImageReader>
#include <QMovie>
#include <QMediaPlayer>
#include <QVideoSink>
#include <QVideoFrame>
#include <QFileInfo>
#include <QUrl>
#include <QStringList>

class Backdrop : public QWidget
{
public:
    explicit Backdrop(QWidget *parent = nullptr) : QWidget(parent)
    {
        setObjectName("backdrop");
        sink = new QVideoSink(this);
        player = new QMediaPlayer(this);
        player->setVideoSink(sink);
        player->setLoops(QMediaPlayer::Infinite);
        connect(sink, &QVideoSink::videoFrameChanged, this, [this](const QVideoFrame &f) {
            if (!f.isValid()) return;
            frame = f.toImage();
            update();
        });
    }

    static QString fileFilter()
    {
        QStringList patterns;
        for (const QByteArray &f : QImageReader::supportedImageFormats())
            patterns << "*." + QString::fromLatin1(f);
        patterns << "*.mp4" << "*.webm";
        return "Images and video (" + patterns.join(' ') + ")";
    }

    bool setMedia(const QString &path)
    {
        clearMedia();
        const QString ext = QFileInfo(path).suffix().toLower();
        if (ext == "mp4" || ext == "webm") {
            videoMode = true;
            active = true;
            player->setSource(QUrl::fromLocalFile(path));
            player->play();
            update();
            return true;
        }
        QImageReader reader(path);
        if (!reader.canRead()) return false;
        if (reader.supportsAnimation()) {
            auto *m = new QMovie(path, QByteArray(), this);
            if (m->isValid() && m->frameCount() != 1) {
                movie = m;
                connect(movie, &QMovie::frameChanged, this, [this]() {
                    frame = movie->currentImage();
                    update();
                });
                movie->start();
                active = true;
                return true;
            }
            delete m;
        }
        frame = reader.read();
        if (frame.isNull()) return false;
        active = true;
        update();
        return true;
    }

    void clearMedia()
    {
        player->stop();
        player->setSource(QUrl());
        if (movie) {
            movie->stop();
            delete movie;
            movie = nullptr;
        }
        frame = QImage();
        videoMode = false;
        active = false;
        update();
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        if (!active) return;
        QPainter p(this);
        p.fillRect(rect(), Qt::black);
        if (frame.isNull()) return;
        QSize s = frame.size().scaled(size(), Qt::KeepAspectRatioByExpanding);
        QRect r(QPoint(0, 0), s);
        r.moveCenter(rect().center());
        p.setRenderHint(QPainter::SmoothPixmapTransform, !videoMode);
        p.drawImage(r, frame);
        p.fillRect(rect(), QColor(0, 0, 0, 90));
    }

private:
    QMediaPlayer *player = nullptr;
    QVideoSink *sink = nullptr;
    QMovie *movie = nullptr;
    QImage frame;
    bool active = false;
    bool videoMode = false;
};