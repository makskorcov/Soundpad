
#pragma once
#include <QDialog>
#include <QTextEdit>
#include <QMenuBar>
#include <QVBoxLayout>
#include <QFileDialog>
#include <QFontDialog>
#include <QColorDialog>
#include <QMessageBox>
#include <QFile>
#include <QFileInfo>
#include <QDir>
#include <QTextCursor>
#include <QTextCharFormat>
#include <QTextDocument>


class Zavdan : public QDialog
{
public:
    explicit Zavdan(QWidget *parent = nullptr) : QDialog(parent)
    {
        setWindowTitle("Task description");
        resize(700, 500);

        auto *lay = new QVBoxLayout(this);
        auto *bar = new QMenuBar(this);
        lay->setMenuBar(bar);
        edit = new QTextEdit(this);
        lay->addWidget(edit);

        connect(bar->addAction("Show task"),   &QAction::triggered, this, [this]() { openTask(); });
        connect(bar->addAction("Change font"), &QAction::triggered, this, [this]() { changeFont(); });
        connect(bar->addAction("Change color"),&QAction::triggered, this, [this]() { changeColor(); });
        connect(bar->addAction("Save changes"),&QAction::triggered, this, [this]() { saveTask(); });
        connect(bar->addAction("Exit"),        &QAction::triggered, this, [this]() { exitForm(); });
    }

private:
    QTextEdit *edit;


    void openTask()
    {
        QString path = QFileDialog::getOpenFileName(this, "Open task", QDir::homePath(),
                                                    "Text files (*.txt *.html *.htm *.md)");
        if (path.isEmpty()) return;
        QFile f(path);
        if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) {
            QMessageBox::warning(this, "Task", "Cannot open file");
            return;
        }
        const QString text = QString::fromUtf8(f.readAll());
        const QString ext = QFileInfo(path).suffix().toLower();
        if (ext == "html" || ext == "htm") edit->setHtml(text);
        else if (ext == "md") edit->setMarkdown(text);
        else edit->setPlainText(text);
        edit->document()->setModified(false);
    }


    void changeFont()
    {
        bool ok = false;
        QFont font = QFontDialog::getFont(&ok, edit->currentFont(), this, "Font");
        if (!ok) return;
        if (!edit->textCursor().hasSelection()) edit->selectAll();
        QTextCharFormat fmt;
        fmt.setFont(font);
        edit->mergeCurrentCharFormat(fmt);
    }

    void changeColor()
    {
        QColor c = QColorDialog::getColor(edit->textColor(), this, "Color");
        if (!c.isValid()) return;
        if (!edit->textCursor().hasSelection()) edit->selectAll();
        QTextCharFormat fmt;
        fmt.setForeground(c);
        edit->mergeCurrentCharFormat(fmt);
    }


    bool saveTask()
    {
        QString path = QFileDialog::getSaveFileName(this, "Save task", QDir::homePath(),
                                                    "HTML (*.html);;Text (*.txt)");
        if (path.isEmpty()) return false;
        if (QFileInfo(path).suffix().isEmpty()) path += ".html";
        QFile f(path);
        if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text)) {
            QMessageBox::warning(this, "Task", "Cannot save file");
            return false;
        }
        const QString ext = QFileInfo(path).suffix().toLower();
        const bool html = (ext == "html" || ext == "htm");
        f.write((html ? edit->toHtml() : edit->toPlainText()).toUtf8());
        edit->document()->setModified(false);
        return true;
    }


    void exitForm()
    {
        if (edit->document()->isModified()) {
            auto r = QMessageBox::question(this, "Close", "Text was changed.\nSave changes?");
            if (r == QMessageBox::Yes && !saveTask()) return;
        }
        accept();
    }
};
