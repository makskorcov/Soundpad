#pragma once
#include <QProcess>
#include <QString>
#include <QStringList>

// Віртуальний мікрофон через pactl (працює і в PipeWire завдяки pipewire-pulse).
// Створює: soundpad_sink (віртуальний приймач), soundpad_mic (віртуальний мікрофон)
// та loopback зі справжнього мікрофона в soundpad_sink, щоб голос теж ішов у "мікрофон".
class VirtualMic
{
public:
    ~VirtualMic() { stop(); }

    bool start()
    {
        if (!m_ids.isEmpty()) return true;
        cleanupOld();   // прибрати залишки після аварійного завершення

        QString sink = load({"module-null-sink", "sink_name=soundpad_sink",
                             "sink_properties=device.description=Soundpad_Sink"});
        if (sink.isEmpty()) return false;

        QString mic = load({"module-remap-source", "master=soundpad_sink.monitor",
                            "source_name=soundpad_mic",
                            "source_properties=device.description=Soundpad_Mic"});
        if (mic.isEmpty()) { stop(); return false; }

        // голос зі справжнього мікрофона -> у віртуальний приймач
        load({"module-loopback", "source=@DEFAULT_SOURCE@", "sink=soundpad_sink",
              "latency_msec=20"});
        return true;
    }

    void stop()
    {
        for (int i = m_ids.size() - 1; i >= 0; --i)
            QProcess::execute("pactl", {"unload-module", m_ids[i]});
        m_ids.clear();
    }

private:
    QStringList m_ids;

    QString load(const QStringList &args)
    {
        QProcess p;
        p.start("pactl", QStringList{"load-module"} + args);
        if (!p.waitForFinished(3000) || p.exitCode() != 0) return QString();
        QString id = QString::fromUtf8(p.readAllStandardOutput()).trimmed();
        if (!id.isEmpty()) m_ids << id;
        return id;
    }

    void cleanupOld()
    {
        QProcess p;
        p.start("pactl", {"list", "short", "modules"});
        if (!p.waitForFinished(3000)) return;
        const QStringList lines = QString::fromUtf8(p.readAllStandardOutput()).split('\n');
        for (const QString &l : lines) {
            if (!l.contains("soundpad_")) continue;
            QString id = l.section('\t', 0, 0).trimmed();
            if (!id.isEmpty()) QProcess::execute("pactl", {"unload-module", id});
        }
    }
};