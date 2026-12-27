#include "mainwindow.h"
#include "Zastavka.h"
#include <QApplication>

int main(int argc, char *argv[])
{
    QApplication a(argc, argv);
    MainWindow w;
    Zastavka z;
    z.onFinished = [&w]() { w.show(); };
    z.start();

    w.show();
    return QApplication::exec();
}



