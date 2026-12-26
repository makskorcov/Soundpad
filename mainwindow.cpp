#include "mainwindow.h"
#include "ui_mainwindow.h"
#include <QFileDialog>
#include <QFileInfo>
#include <QTabWidget>
#include <QKeySequenceEdit>
#include <QShortcut>
#include <QLabel>
#include <QDir>
#include <QDoubleSpinBox>
#include "Avtor.h"
#include "Zavdan.h"
#include <QMediaDevices>
#include <QAudioDevice>
#include <QTimer>

QWidget* MainWindow::buildEditTab()
{
    auto *tab = new QWidget(this);
    auto *lay = new QVBoxLayout(tab);

    // choise file
    auto *fileRow = new QHBoxLayout();
    editFile = new QLineEdit(tab);
    editFile->setPlaceholderText("File mp3 / mp4");
    auto *browse = new QPushButton("Review...", tab);
    fileRow->addWidget(editFile);
    fileRow->addWidget(browse);
    lay->addLayout(fileRow);

    // time and rezim
    auto *timeRow = new QHBoxLayout();
    startBox = new QDoubleSpinBox(tab);
    endBox = new QDoubleSpinBox(tab);
    for (auto *b : {startBox, endBox}) {
        b->setRange(0, 100000);
        b->setDecimals(2);
        b->setSuffix(" с");
    }
    modeBox = new QComboBox(tab);
    modeBox->addItems({"Cut fragment", "Mute a segment"});
    timeRow->addWidget(new QLabel("From:", tab));
    timeRow->addWidget(startBox);
    timeRow->addWidget(new QLabel("To:", tab));
    timeRow->addWidget(endBox);
    timeRow->addWidget(modeBox);
    lay->addLayout(timeRow);

    auto *runBtn = new QPushButton("Execute", tab);
    lay->addWidget(runBtn);

    logBox = new QTextEdit(tab);
    logBox->setReadOnly(true);
    lay->addWidget(logBox);

    connect(browse, &QPushButton::clicked, this, [this]() {
        QString p = QFileDialog::getOpenFileName(
            this, "Select a file", QDir::homePath(),
            "Media (*.mp3 *.wav *.mp4 *.mkv)");
        if (!p.isEmpty()) editFile->setText(p);
    });
    connect(runBtn, &QPushButton::clicked, this, &MainWindow::runEdit);

    return tab;
}

void MainWindow::runEdit()
{
    static bool busy = false;
    if (busy) { logBox->append("ffmpeg work, wait"); return; }

    QString in = editFile->text();
    if (!QFileInfo::exists(in)) { logBox->append("File not exit"); return; }

    double s = startBox->value();
    double e = endBox->value();
    if (e <= s) { logBox->append("«From» need bigger «To»"); return; }

    QFileInfo fi(in);
    QString out = fi.absolutePath() + "/" + fi.completeBaseName()
                  + "_edited." + fi.suffix();
    bool isVideo = QStringList{"mp4", "mkv", "mov", "avi", "webm"}
                       .contains(fi.suffix().toLower());

    QString range = QString("between(t,%1,%2)")
                        .arg(s, 0, 'f', 2).arg(e, 0, 'f', 2);

    QStringList args{"-y", "-i", in};
    if (modeBox->currentIndex() == 0) {          // dispensive
        QString keep = QString("not(%1)").arg(range);
        if (isVideo)
            args << "-vf" << QString("select='%1',setpts=N/FRAME_RATE/TB").arg(keep);
        args << "-af" << QString("aselect='%1',asetpts=N/SR/TB").arg(keep);
    } else {                                     //zaglushit
        args << "-af" << QString("volume=enable='%1':volume=0").arg(range);
        if (isVideo) args << "-c:v" << "copy";
    }
    args << out;

    logBox->append("ffmpeg " + args.join(" "));

    auto *p = new QProcess(this);
    connect(p, &QProcess::errorOccurred, this, [this](QProcess::ProcessError) {
        logBox->append("cant run ffmpeg. Hi install?");
    });
    connect(p, &QProcess::finished, this,
            [this, p, out](int code, QProcess::ExitStatus) {
                if (code == 0) logBox->append("Ready: " + out);
                else logBox->append("Error ffmpeg:\n" + QString::fromUtf8(p->readAllStandardError()));
                p->deleteLater();
            });
    p->start("ffmpeg", args);
}

void MainWindow::on_btnAddSound_clicked()
{
    QString filePath =QFileDialog::getOpenFileName(this,"Choise sound","/home","Audio/Video(*.mp3 *.wav *.webm *.mp4)");
    if(filePath.isEmpty()) return;
    QFileInfo fileInfo(filePath);
    int row = ui->tableWidget->rowCount();
    ui->tableWidget->insertRow(row);


    ui->tableWidget->setItem(row,0,new QTableWidgetItem(fileInfo.fileName()));
    ui->tableWidget->setItem(row,1,new QTableWidgetItem(filePath));
    setupHotkeyCell(row);

}



void MainWindow::playRow(int row)
{
    if (row < 0 || row >= ui->tableWidget->rowCount()) return;

    QTableWidgetItem *item = ui->tableWidget->item(row, 1);
    if (!item) return;

    QString filePath = item->text();
    if (!QFileInfo::exists(filePath)) return;

    player->setSource(QUrl::fromLocalFile(filePath));
    player->play();
    if (micReady) {
        micPlayer->setSource(QUrl::fromLocalFile(filePath));
        micPlayer->play();
    }


}

void MainWindow::on_tableWidget_cellDoubleClicked(int row, int column)
{
    Q_UNUSED(column);
    playRow(row);
}

void MainWindow::applyTheme(int index)
{
    QString bg, fg, accent;
    switch (index) {
    case 1:  bg = "#f0f0f0"; fg = "#202020"; accent = "#d04000"; break;
    case 2:  bg = "#1e2a3a"; fg = "#dfe8f5"; accent = "#4aa3ff"; break;
    default: bg = "#2d2d2d"; fg = "#e0e0e0"; accent = "#FF5500"; break;
    }
    setStyleSheet(QString("QWidget{background-color:%1; color:%2;}").arg(bg, fg));
    ui->menubar->setStyleSheet(QString("QMenuBar::item{color:%1;}").arg(accent));
}

void MainWindow::setupHotkeyCell(int row)
{
    auto *edit = new QKeySequenceEdit(this);
    ui->tableWidget->setCellWidget(row, 2, edit);

    if (shortcuts.size() <= row) shortcuts.resize(row + 1);

    connect(edit, &QKeySequenceEdit::keySequenceChanged, this,
            [this, row](const QKeySequence &seq) {
                delete shortcuts[row];
                shortcuts[row] = nullptr;
                if (seq.isEmpty()) return;

                shortcuts[row] = new QShortcut(seq, this);
                connect(shortcuts[row], &QShortcut::activated, this,
                        [this, row]() { playRow(row); });
            });
}
void MainWindow::bindMicOutput()
{
    for (const QAudioDevice &d : QMediaDevices::audioOutputs()) {
        if (d.id().contains("soundpad_sink")
            || d.description().contains("Soundpad", Qt::CaseInsensitive)) {
            micOutput->setDevice(d);
            micReady = true;
            return;
        }
    }
}
QWidget* MainWindow::buildAuthorTab()
{
    auto *tab = new QWidget(this);
    auto *lay = new QVBoxLayout(tab);
    lay->setAlignment(Qt::AlignCenter);

}
MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
{
    ui->setupUi(this);

    player = new QMediaPlayer(this);
    audioOutput = new QAudioOutput(this);
    player->setAudioOutput(audioOutput);
    audioOutput->setVolume(1.0);

    micPlayer = new QMediaPlayer(this);
    micOutput = new QAudioOutput(this);
    micPlayer->setAudioOutput(micOutput);
    micOutput->setVolume(1.0);

    devices = new QMediaDevices(this);
    connect(devices, &QMediaDevices::audioOutputsChanged, this, [this]() { bindMicOutput(); });
    if (vmic.start())
        QTimer::singleShot(500, this, [this]() { bindMicOutput(); });


    ui->tableWidget->setColumnCount(3);
    ui->tableWidget->setHorizontalHeaderLabels({"Name", "Path", "Hotkey"});

    QWidget *soundTab = takeCentralWidget();
    QWidget *editTab = buildEditTab();
   // QWidget *author = buildAuthorTab();

    auto *tabs = new QTabWidget(this);
    tabs->addTab(soundTab, "Sound");
    tabs->addTab(editTab, "Edit");
   // tabs->addTab(buildAuthorTab(), "About author");
    setCentralWidget(tabs);
  //  Avtor(this).exec();

    themeBox = new QComboBox(this);
    themeBox->addItems({"Dark", "Light", "Blue"});
    ui->menubar->setCornerWidget(themeBox);
    connect(themeBox, &QComboBox::currentIndexChanged,
            this, &MainWindow::applyTheme);
    applyTheme(0);

    Avtor(this).exec();


    auto *taskAct = ui->menubar->addAction("Task");
    connect(taskAct, &QAction::triggered, this, [this]() {
        Zavdan(this).exec();
    });



    auto *stopSc = new QShortcut(QKeySequence(Qt::Key_Escape), this);
    connect(stopSc, &QShortcut::activated, player, &QMediaPlayer::stop);
    connect(stopSc, &QShortcut::activated, micPlayer, &QMediaPlayer::stop);


}




MainWindow::~MainWindow()
{
    delete ui;
}
