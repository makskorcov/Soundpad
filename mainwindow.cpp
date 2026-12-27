#include "mainwindow.h"       // declaration of MainWindow class
#include "ui_mainwindow.h"    // UI generated from mainwindow.ui
#include <QFileDialog>        // "open file" window
#include <QFileInfo>          // file name, path, extension
#include <QTabWidget>         // tabs
#include <QKeySequenceEdit>   // field to enter a hotkey
#include <QShortcut>          // hotkeys
#include <QLabel>             // text labels
#include <QDir>               // folders (home path)
#include <QDoubleSpinBox>     // decimal number fields
#include "Avtor.h"            // "About author" window
#include "Zavdan.h"           // "Task" window
#include <QMediaDevices>      // list of audio devices
#include <QAudioDevice>       // one audio device
#include <QTimer>             // delayed actions
#include <QSettings>          // save settings (backgrounds)
#include <QMessageBox>        // warning messages
#include <QSignalBlocker>     // temporarily block signals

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

    // time and buttons in edit
    auto *timeRow = new QHBoxLayout(); // horizontal buttons
    startBox = new QDoubleSpinBox(tab);
    endBox = new QDoubleSpinBox(tab);
    for (auto *b : {startBox, endBox}) {
        b->setRange(0, 100000);
        b->setDecimals(2);
        b->setSuffix(" с");
    }
    modeBox = new QComboBox(tab);// menu(cut or mute)
    modeBox->addItems({"Cut fragment", "Mute a segment"});
    timeRow->addWidget(new QLabel("From:", tab));
    timeRow->addWidget(startBox);
    timeRow->addWidget(new QLabel("To:", tab));
    timeRow->addWidget(endBox);
    timeRow->addWidget(modeBox);
    lay->addLayout(timeRow);


    auto *runBtn = new QPushButton("Execute", tab);
    lay->addWidget(runBtn);

    logBox = new QTextEdit(tab);//log ffmpeg
    logBox->setReadOnly(true);
    lay->addWidget(logBox);

    //Format support file
    connect(browse, &QPushButton::clicked, this, [this]() {
        QString p = QFileDialog::getOpenFileName(
            this, "Select a file", QDir::homePath(),
            "Media (*.mp3 *.wav *.webm *.mp4 *.ogg *.mkv)");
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
    if (e <= s) { logBox->append("«To» need bigger «From»"); return; }

    QFileInfo fi(in);
    QString out = fi.absolutePath() + "/" + fi.completeBaseName()
                  + "_edited." + fi.suffix();
    bool isVideo = QStringList{"mp4", "mkv", "mov", "avi", "webm"}
                       .contains(fi.suffix().toLower());

    QString range = QString("between(t,%1,%2)")
                        .arg(s, 0, 'f', 2).arg(e, 0, 'f', 2);

    QStringList args{"-y", "-i", in};
    if (modeBox->currentIndex() == 0) {          // cut
        QString keep = QString("not(%1)").arg(range); //not-everything except the segment
        if (isVideo)
            args << "-vf" << QString("select='%1',setpts=N/FRAME_RATE/TB").arg(keep); //select-video,aselect-sound
        args << "-af" << QString("aselect='%1',asetpts=N/SR/TB").arg(keep); //setpts/asetpts-recalculate time so that there is no hole
    } else {                                     //mute
        args << "-af" << QString("volume=enable='%1':volume=0").arg(range);//-i is the input file, -y overwrite without asking, -vf and -af are video and audio filters. When muting, volume=0 only acts on a segment, and -c:v copy copies the video without recoding,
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
    QString filePath =QFileDialog::getOpenFileName(this,"Choise sound","/home","Audio/Video(*.mp3 *.wav *.webm *.mp4 *.ogg *.mkv)");//Support format
    if(filePath.isEmpty()) return;
    QFileInfo fileInfo(filePath);//filepath
    int row = ui->tableWidget->rowCount();
    ui->tableWidget->insertRow(row);


    ui->tableWidget->setItem(row,0,new QTableWidgetItem(fileInfo.fileName()));//number name file in the table
    ui->tableWidget->setItem(row,1,new QTableWidgetItem(filePath));//path in table
    setupHotkeyCell(row);

}



void MainWindow::playRow(int row) // play sound
{
    if (row < 0 || row >= ui->tableWidget->rowCount()) return; //if we haven't row-return

    QTableWidgetItem *item = ui->tableWidget->item(row, 1);
    if (!item) return;

    QString filePath = item->text();
    if (!QFileInfo::exists(filePath)) return;//looks we have file in this path or not

    player->setSource(QUrl::fromLocalFile(filePath));//load file in player and play sound in headphones
    player->play();
    if (micReady) { // if vir_mic ready also play
        micPlayer->setSource(QUrl::fromLocalFile(filePath));
        micPlayer->play();
    }


}

void MainWindow::on_tableWidget_cellDoubleClicked(int row, int column)//if we double click start play sound
{
    Q_UNUSED(column);
    playRow(row);
}

static const char *kAddBackground = "Add background...";//add your background

static const char *kCustomStyle = R"(
QMainWindow { background: #000000; }
#backdrop QWidget { background: transparent; color: #ffffff; }
#backdrop QTableWidget, #backdrop QTextEdit, #backdrop QLineEdit,
#backdrop QDoubleSpinBox, #backdrop QComboBox { background-color: rgba(0, 0, 0, 150); }
#backdrop QPushButton { background-color: rgba(0, 0, 0, 170); border: 1px solid #888888; padding: 4px 10px; }
#backdrop QHeaderView::section { background-color: rgba(0, 0, 0, 190); color: #ffffff; }
QTabBar::tab { background: rgba(0, 0, 0, 170); color: #ffffff; padding: 6px 14px; }
QTabBar::tab:selected { background: rgba(255, 85, 0, 200); }
QMenuBar { background: rgba(0, 0, 0, 200); color: #ffffff; }
QComboBox { background-color: rgba(0, 0, 0, 170); color: #ffffff; }
#backdrop QComboBox QAbstractItemView { background-color: #202020; }
)";//for your theme(makes elements more transparent so you can see your background) rgba(0, 0, 0, 150) - 000 black,150 opacity

// Apply the selected theme; index = item number in the list
void MainWindow::applyTheme(int index)
{
     // "Add background..." selected: open the file dialog
    if (themeBox->itemText(index) == kAddBackground) {
        chooseBackground();
        return;
    }
    // Custom backgrounds store a file path, built-in themes do not
    const QString media = themeBox->itemData(index).toString();
    if (!media.isEmpty()) {
        // Cannot open the background: remove it and go back to Dark
        if (!backdrop->setMedia(media)) {
            QMessageBox::warning(this, "Background", "Cannot open " + media);
            {
                // Block signals so applyTheme is not called
                QSignalBlocker blocker(themeBox);
                themeBox->removeItem(index);
                themeBox->setCurrentIndex(0);
            }
            saveBackgrounds();
            applyTheme(0);
            return;
        }
        // Background opened: use the semi-transparent style
        setStyleSheet(kCustomStyle);
        ui->menubar->setStyleSheet("QMenuBar::item{color:#FF5500;}");
        lastTheme = index;
        return;
    }
    // Built-in themes: remove background and set colors
    backdrop->clearMedia();
    QString bg, fg, accent;
    // 1 - Light, 2 - Blue, otherwise Dark
    switch (index) {
    case 1:  bg = "#f0f0f0"; fg = "#202020"; accent = "#d04000"; break;
    case 2:  bg = "#1e2a3a"; fg = "#dfe8f5"; accent = "#4aa3ff"; break;
    default: bg = "#2d2d2d"; fg = "#e0e0e0"; accent = "#FF5500"; break;
    }
    setStyleSheet(QString("QWidget{background-color:%1; color:%2;}").arg(bg, fg));
    ui->menubar->setStyleSheet(QString("QMenuBar::item{color:%1;}").arg(accent));
    lastTheme = index;
}
// Choose a background file and add it to the list
void MainWindow::chooseBackground()
{
    const QString path = QFileDialog::getOpenFileName(
        this, "Select background", QDir::homePath(), Backdrop::fileFilter());
    // Cancel pressed: restore the previous theme
    if (path.isEmpty()) {
        QSignalBlocker blocker(themeBox);
        themeBox->setCurrentIndex(lastTheme);
        return;
    }
      // Add it only if it is not in the list (before "Add background...")
    int found = themeBox->findData(path);
    if (found < 0) {
        found = themeBox->count() - 1;
        themeBox->insertItem(found, QFileInfo(path).fileName(), path);
        saveBackgrounds();
    }
    themeBox->setCurrentIndex(found);
}
// Save background paths so they stay after restart
void MainWindow::saveBackgrounds()
{
    QStringList paths;
    for (int i = 0; i < themeBox->count(); ++i) {
        const QString p = themeBox->itemData(i).toString();
        if (!p.isEmpty()) paths << p;
    }
    QSettings("soundpadm", "soundpadm").setValue("backgrounds", paths);
}
// Hotkey field in the third column of the row
void MainWindow::setupHotkeyCell(int row)
{
    auto *edit = new QKeySequenceEdit(this);
    ui->tableWidget->setCellWidget(row, 2, edit);

    if (shortcuts.size() <= row) shortcuts.resize(row + 1);
    // Hotkey changed: delete the old one and create a new one
    connect(edit, &QKeySequenceEdit::keySequenceChanged, this,
            [this, row](const QKeySequence &seq) {
                delete shortcuts[row];
                shortcuts[row] = nullptr;
                if (seq.isEmpty()) return;
                // Pressing the hotkey plays the sound of this row
                shortcuts[row] = new QShortcut(seq, this);
                connect(shortcuts[row], &QShortcut::activated, this,
                        [this, row]() { playRow(row); });
            });
}
// Find the Soundpad device and send the second player there
void MainWindow::bindMicOutput()
{
    const auto outs = QMediaDevices::audioOutputs();
    for (const QAudioDevice &d : outs) {
        if (d.id().contains("soundpad_sink")
            || d.description().contains("Soundpad", Qt::CaseInsensitive)) {
            micOutput->setDevice(d);
            micReady = true;
            return;
        }
    }
}
// "About author" tab (not used now)
// QWidget* MainWindow::buildAuthorTab()
// {
//     auto *tab = new QWidget(this);
//     auto *lay = new QVBoxLayout(tab);
//     lay->setAlignment(Qt::AlignCenter);
//     return tab;
// }

// Constructor: runs when the program starts
MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
{
    ui->setupUi(this);

    // Player for headphones
    player = new QMediaPlayer(this);
    audioOutput = new QAudioOutput(this);
    player->setAudioOutput(audioOutput);
    audioOutput->setVolume(1.0);

     // Player for the virtual microphone
    micPlayer = new QMediaPlayer(this);
    micOutput = new QAudioOutput(this);
    micPlayer->setAudioOutput(micOutput);
    micOutput->setVolume(1.0);

    // Create the virtual mic; wait 500 ms until it appears
    devices = new QMediaDevices(this);
    connect(devices, &QMediaDevices::audioOutputsChanged, this, [this]() { bindMicOutput(); });
    if (vmic.start())
        QTimer::singleShot(500, this, [this]() { bindMicOutput(); });

    // Sound table: name, path, hotkey
    ui->tableWidget->setColumnCount(3);
    ui->tableWidget->setHorizontalHeaderLabels({"Name", "Path", "Hotkey"});
    // Two tabs: Sound and Edit
    QWidget *soundTab = takeCentralWidget();
    QWidget *editTab = buildEditTab();
   // QWidget *author = buildAuthorTab();

    auto *tabs = new QTabWidget(this);
    tabs->addTab(soundTab, "Sound");
    tabs->addTab(editTab, "Edit");
   // tabs->addTab(buildAuthorTab(), "About author");
    backdrop = new Backdrop(this);
    auto *backdropLayout = new QVBoxLayout(backdrop);
    backdropLayout->setContentsMargins(0, 0, 0, 0);
    backdropLayout->addWidget(tabs);
    setCentralWidget(backdrop);
  //  Avtor(this).exec();

    // Theme list: built-in, saved backgrounds, "add" item
    themeBox = new QComboBox(this);
    themeBox->addItems({"Dark", "Light", "Blue"});
    const QStringList saved = QSettings("soundpadm", "soundpadm").value("backgrounds").toStringList();
    for (const QString &p : saved)
        if (QFileInfo::exists(p))
            themeBox->addItem(QFileInfo(p).fileName(), p);
    themeBox->addItem(kAddBackground);
    ui->menubar->setCornerWidget(themeBox);
    // Signal "item changed" -> slot applyTheme
    connect(themeBox, &QComboBox::currentIndexChanged,
            this, &MainWindow::applyTheme);
    applyTheme(0);

    Avtor(this).exec();

    auto *btn=new QPushButton("Stop",soundTab);
    btn->setGeometry(1000,200,30,22);
    connect(btn,&QPushButton::clicked,this,[this](){
        player->stop();
        micPlayer->stop();
    });

    // Menu action: remove the current background (not built-in themes)
    auto *removeAct = ui->menubar->addAction("Remove background");
    connect(removeAct, &QAction::triggered, this, [this]() {
        const int i = themeBox->currentIndex();
        if (themeBox->itemData(i).toString().isEmpty()) return;
        {
            QSignalBlocker blocker(themeBox);
            themeBox->removeItem(i);
            themeBox->setCurrentIndex(0);
        }
        saveBackgrounds();
        applyTheme(0);
    });
    // Menu action Task opens the task window
    auto *taskAct = ui->menubar->addAction("Task");
    connect(taskAct, &QAction::triggered, this, [this]() {
        Zavdan(this).exec();
    });


    // Esc stops both players
    auto *stopSc = new QShortcut(QKeySequence(Qt::Key_Escape), this);
    connect(stopSc, &QShortcut::activated, player, &QMediaPlayer::stop);
    connect(stopSc, &QShortcut::activated, micPlayer, &QMediaPlayer::stop);


}



// Destructor: free the UI memory
MainWindow::~MainWindow()
{
    delete ui;
}
