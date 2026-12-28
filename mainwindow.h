#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QMediaPlayer>
#include <QAudioOutput>
#include <QComboBox>
#include <QPushButton>
#include <QTextEdit>
#include <QLabel>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QVector>
#include <QShortcut>
#include <QLineEdit>
#include <QDoubleSpinBox>
#include <QTextEdit>
#include <QProcess>
#include "VirtualMic.h"
#include "Backdrop.h"
#include <QMediaDevices>
#include <QAudioDevice>
#include <QHash>
#include <QCheckBox>
#include <QKeySequenceEdit>
#include "GlobalHotkeys.h"
#include <QEvent>
#include <QKeyEvent>

QT_BEGIN_NAMESPACE
namespace Ui {
class MainWindow;
}
QT_END_NAMESPACE

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

private slots:
    void on_btnAddSound_clicked();
    void on_tableWidget_cellDoubleClicked(int row,int colume);


private:

    QLineEdit *editFile;
    QDoubleSpinBox *startBox;
    QDoubleSpinBox *endBox;
    QComboBox *modeBox;
    QTextEdit *logBox;

    QHash<QKeySequenceEdit*, QShortcut*> shortcuts;

    GlobalHotkeys *globalKeys = nullptr;
    QCheckBox *globalBox = nullptr;

    void addSoundRow(const QString &path, const QKeySequence &key = QKeySequence());
    void deleteSelected();
    void saveSounds();
    void loadSounds();
    bool writeSounds(const QString &path);
    bool readSounds(const QString &path);
    static QString autoSavePath();
    void setGlobalHotkeys(bool on);
    void onGlobalKey(Qt::KeyboardModifiers mods, int key);


    QWidget* buildEditTab();
    void runEdit();

    Ui::MainWindow *ui;
    QMediaPlayer *player;
    QAudioOutput *audioOutput;

    QWidget* buildAuthorTab();

    QComboBox *taskSelector;
    QTextEdit *outputDisplay;
    QPushButton *runButton;

    void playRow(int row);
    QComboBox *themeBox;


    VirtualMic vmic;
    QMediaPlayer *micPlayer;
    QAudioOutput *micOutput;
    QMediaDevices *devices;
    bool micReady = false;
    void bindMicOutput();


   // void playRow(int row);
    void applyTheme(int index);
    Backdrop *backdrop;
    int lastTheme = 0;
    void chooseBackground();
    void saveBackgrounds();
    void setupHotkeyCell(int row);

};
#endif // MAINWINDOW_H






