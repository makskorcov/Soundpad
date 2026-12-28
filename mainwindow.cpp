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
#include <QApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMessageBox>
#include <algorithm>
#include <QSettings>
#include <QStandardPaths>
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
    QString filePath = QFileDialog::getOpenFileName(this, "Choise sound", "/home",
                                                    "Audio/Video(*.mp3 *.wav *.webm *.mp4)");
    if (filePath.isEmpty()) return;
    addSoundRow(filePath);
}
void MainWindow::addSoundRow(const QString &path, const QKeySequence &key)
{
    const int row = ui->tableWidget->rowCount();
    ui->tableWidget->insertRow(row);
    ui->tableWidget->setItem(row, 0, new QTableWidgetItem(QFileInfo(path).fileName()));
    ui->tableWidget->setItem(row, 1, new QTableWidgetItem(path));
    setupHotkeyCell(row);

    if (!key.isEmpty())
        qobject_cast<QKeySequenceEdit*>(ui->tableWidget->cellWidget(row, 2))->setKeySequence(key);
}

void MainWindow::deleteSelected()
{
    QList<int> rows;
    for (const QModelIndex &i : ui->tableWidget->selectionModel()->selectedIndexes())
        if (!rows.contains(i.row())) rows << i.row();

    // з кінця, щоб номери рядків не зсувалися
    std::sort(rows.begin(), rows.end(), std::greater<int>());

    for (int row : rows) {
        auto *edit = qobject_cast<QKeySequenceEdit*>(ui->tableWidget->cellWidget(row, 2));
        delete shortcuts.take(edit);
        ui->tableWidget->removeRow(row);
    }
}

void MainWindow::saveSounds()
{
    QString path = QFileDialog::getSaveFileName(this, "Save sounds", QDir::homePath() + "/sounds.json",
                                                "Sound list (*.json)");
    if (path.isEmpty()) return;
    if (QFileInfo(path).suffix().isEmpty()) path += ".json";

    if (!writeSounds(path))
        QMessageBox::warning(this, "Save", "Cannot save file");
}

void MainWindow::loadSounds()
{
    const QString path = QFileDialog::getOpenFileName(this, "Load sounds", QDir::homePath(),
                                                      "Sound list (*.json)");
    if (path.isEmpty()) return;

    if (!readSounds(path))
        QMessageBox::warning(this, "Load", "Cannot load file");
}

bool MainWindow::writeSounds(const QString &path)
{
    QJsonArray list;
    for (int row = 0; row < ui->tableWidget->rowCount(); ++row) {
        auto *edit = qobject_cast<QKeySequenceEdit*>(ui->tableWidget->cellWidget(row, 2));
        QJsonObject o;
        o["path"] = ui->tableWidget->item(row, 1)->text();
        o["hotkey"] = edit->keySequence().toString(QKeySequence::PortableText);
        list.append(o);
    }

    QFile f(path);
    const QByteArray data = QJsonDocument(list).toJson();
    return f.open(QIODevice::WriteOnly) && f.write(data) == data.size();
}

bool MainWindow::readSounds(const QString &path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return false;

    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
    if (!doc.isArray()) return false;

    // замінюємо поточний список
    qDeleteAll(shortcuts);
    shortcuts.clear();
    ui->tableWidget->setRowCount(0);

    const QJsonArray list = doc.array();
    for (const QJsonValue &v : list) {
        const QJsonObject o = v.toObject();
        const QString sound = o["path"].toString();
        if (sound.isEmpty()) continue;
        addSoundRow(sound, QKeySequence(o["hotkey"].toString(), QKeySequence::PortableText));
    }
    return true;
}

// ~/.local/share/soundpadm/autosave.json
QString MainWindow::autoSavePath()
{
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(dir);
    return dir + "/autosave.json";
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
    bindMicOutput();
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
void MainWindow::setupHotkeyCell(int row)
{
    auto *edit = new QKeySequenceEdit(this);
    ui->tableWidget->setCellWidget(row, 2, edit);

    connect(edit, &QKeySequenceEdit::keySequenceChanged, this,
            [this, edit](const QKeySequence &seq) {
                delete shortcuts.take(edit);
                if (seq.isEmpty()) return;

                auto *sc = new QShortcut(seq, this);
                sc->setEnabled(!globalBox->isChecked());
                shortcuts.insert(edit, sc);

                // номер рядка шукаємо в момент натискання: після видалення він міняється
                connect(sc, &QShortcut::activated, this, [this, edit]() {
                    for (int r = 0; r < ui->tableWidget->rowCount(); ++r)
                        if (ui->tableWidget->cellWidget(r, 2) == edit) { playRow(r); return; }
                });
            });
}

void MainWindow::setGlobalHotkeys(bool on)
{
    if (on && !globalKeys->start()) {
        globalBox->setChecked(false);
        QMessageBox::warning(this, "Global hotkeys",
                             "No access to the keyboard.\nRun:  sudo usermod -aG input $USER\n"
                             "then log out and log in again.");
        return;
    }
    if (!on) globalKeys->stop();

    // щоб звук не запускався двічі, звичайні хоткеї вимикаємо
    for (QShortcut *sc : std::as_const(shortcuts))
        sc->setEnabled(!on);
}

void MainWindow::onGlobalKey(Qt::KeyboardModifiers mods, int key)
{
    // поки користувач призначає хоткей - не граємо
    for (QWidget *w = QApplication::focusWidget(); w; w = w->parentWidget())
        if (qobject_cast<QKeySequenceEdit*>(w)) return;

    if (key == Qt::Key_Escape && !mods) {
        player->stop();
        micPlayer->stop();
        return;
    }

    const QKeySequence pressed(QKeyCombination(mods, Qt::Key(key)));
    for (int row = 0; row < ui->tableWidget->rowCount(); ++row) {
        auto *edit = qobject_cast<QKeySequenceEdit*>(ui->tableWidget->cellWidget(row, 2));
        if (edit->keySequence() == pressed) { playRow(row); return; }
    }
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
   //     QTimer::singleShot(500, this, [this]() { bindMicOutput(); });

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

    // Theme list: built-in, saved backgrounds, "add" item
    themeBox = new QComboBox(this);
    themeBox->addItems({"Dark", "Light", "Blue"});
    const QStringList saved = QSettings("soundpadm", "soundpadm").value("backgrounds").toStringList();
    for (const QString &p : saved)
        if (QFileInfo::exists(p))
            themeBox->addItem(QFileInfo(p).fileName(), p);
    themeBox->addItem(kAddBackground);
    globalBox = new QCheckBox("Global hotkeys", this);
    auto *corner = new QWidget(this);
    auto *cornerLay = new QHBoxLayout(corner);
    cornerLay->setContentsMargins(0, 0, 0, 0);
    cornerLay->addWidget(globalBox);
    cornerLay->addWidget(themeBox);
    ui->menubar->setCornerWidget(corner);

    globalKeys = new GlobalHotkeys(this);
    globalKeys->onKey = [this](Qt::KeyboardModifiers m, int k) { onGlobalKey(m, k); };
    connect(globalBox, &QCheckBox::toggled, this, &MainWindow::setGlobalHotkeys);
    // Signal "item changed" -> slot applyTheme
    connect(themeBox, &QComboBox::currentIndexChanged,
            this, &MainWindow::applyTheme);
    applyTheme(0);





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
    // Выделение целых строк; Ctrl+клик и Shift+клик выделяют несколько
    ui->tableWidget->setSelectionBehavior(QAbstractItemView::SelectRows);
    ui->tableWidget->setSelectionMode(QAbstractItemView::ExtendedSelection);
    // Двойной клик только играет звук, без редактирования ячейки
    ui->tableWidget->setEditTriggers(QAbstractItemView::NoEditTriggers);

    // Delete удаляет выделенные звуки
    auto *deleteSc = new QShortcut(QKeySequence(Qt::Key_Delete), ui->tableWidget);
    deleteSc->setContext(Qt::WidgetWithChildrenShortcut);
    connect(deleteSc, &QShortcut::activated, this, &MainWindow::deleteSelected);
    readSounds(autoSavePath());

}



// Destructor: free the UI memory
MainWindow::~MainWindow()
{
    writeSounds(autoSavePath());
    QSettings("soundpad", "soundpadm").setValue("globalHotkeys", globalBox->isChecked());
    delete ui;
}
