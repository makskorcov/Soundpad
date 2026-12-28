#pragma once
#include <QDir>
#include <QHash>
#include <QObject>
#include <QSet>
#include <QSocketNotifier>
#include <QVector>
#include <functional>
#include <fcntl.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <linux/input.h>

// Глобальні хоткеї для Linux (працює і в X11, і в Wayland):
// читаємо клавіатуру напряму з /dev/input. Потрібна група "input".
class GlobalHotkeys : public QObject
{
public:
    std::function<void(Qt::KeyboardModifiers, int)> onKey;

    using QObject::QObject;
    ~GlobalHotkeys() override { stop(); }

    // false = не вдалося відкрити жодної клавіатури (немає прав)
    bool start()
    {
        stop();
        const QStringList names = QDir("/dev/input").entryList({"event*"}, QDir::System);
        for (const QString &name : names) {
            const QByteArray path = "/dev/input/" + name.toLatin1();
            const int fd = ::open(path.constData(), O_RDONLY | O_NONBLOCK | O_CLOEXEC);
            if (fd < 0) continue;
            if (!isKeyboard(fd)) { ::close(fd); continue; }

            auto *n = new QSocketNotifier(fd, QSocketNotifier::Read, this);
            connect(n, &QSocketNotifier::activated, this, [this, fd, n]() { readEvents(fd, n); });
            devices.append({fd, n});
        }
        return !devices.isEmpty();
    }

    void stop()
    {
        for (const Device &d : devices) {
            delete d.notifier;
            ::close(d.fd);
        }
        devices.clear();
        pressed.clear();
    }

private:
    struct Device { int fd; QSocketNotifier *notifier; };
    QVector<Device> devices;
    QSet<int> pressed;   // затиснуті модифікатори

    static bool isKeyboard(int fd)
    {
        unsigned char bits[KEY_MAX / 8 + 1] = {};
        if (ioctl(fd, EVIOCGBIT(EV_KEY, sizeof(bits)), bits) < 0) return false;
        auto has = [&bits](int k) { return bits[k / 8] & (1 << (k % 8)); };
        return has(KEY_A) || has(KEY_KP1) || has(KEY_F13);
    }

    void readEvents(int fd, QSocketNotifier *n)
    {
        input_event ev;
        ssize_t got;
        while ((got = ::read(fd, &ev, sizeof(ev))) == sizeof(ev)) {
            if (ev.type == EV_KEY) handleKey(ev.code, ev.value);
        }
        if (got < 0 && errno != EAGAIN) n->setEnabled(false);   // клавіатуру від'єднали
    }

    // value: 1 = натиснули, 0 = відпустили, 2 = автоповтор
    void handleKey(int code, int value)
    {
        switch (code) {
        case KEY_LEFTCTRL:  case KEY_RIGHTCTRL:
        case KEY_LEFTSHIFT: case KEY_RIGHTSHIFT:
        case KEY_LEFTALT:   case KEY_RIGHTALT:
        case KEY_LEFTMETA:  case KEY_RIGHTMETA:
            if (value == 0) pressed.remove(code);
            else pressed.insert(code);
            return;
        }
        if (value != 1) return;

        const int key = toQtKey(code);
        if (key == 0 || !onKey) return;

        auto down = [this](int l, int r) { return pressed.contains(l) || pressed.contains(r); };
        Qt::KeyboardModifiers mods;
        if (down(KEY_LEFTCTRL, KEY_RIGHTCTRL))   mods |= Qt::ControlModifier;
        if (down(KEY_LEFTSHIFT, KEY_RIGHTSHIFT)) mods |= Qt::ShiftModifier;
        if (down(KEY_LEFTALT, KEY_RIGHTALT))     mods |= Qt::AltModifier;
        if (down(KEY_LEFTMETA, KEY_RIGHTMETA))   mods |= Qt::MetaModifier;
        onKey(mods, key);
    }

    static int toQtKey(int code)
    {
        static const QHash<int, int> map = {
            {KEY_A, Qt::Key_A}, {KEY_B, Qt::Key_B}, {KEY_C, Qt::Key_C}, {KEY_D, Qt::Key_D},
            {KEY_E, Qt::Key_E}, {KEY_F, Qt::Key_F}, {KEY_G, Qt::Key_G}, {KEY_H, Qt::Key_H},
            {KEY_I, Qt::Key_I}, {KEY_J, Qt::Key_J}, {KEY_K, Qt::Key_K}, {KEY_L, Qt::Key_L},
            {KEY_M, Qt::Key_M}, {KEY_N, Qt::Key_N}, {KEY_O, Qt::Key_O}, {KEY_P, Qt::Key_P},
            {KEY_Q, Qt::Key_Q}, {KEY_R, Qt::Key_R}, {KEY_S, Qt::Key_S}, {KEY_T, Qt::Key_T},
            {KEY_U, Qt::Key_U}, {KEY_V, Qt::Key_V}, {KEY_W, Qt::Key_W}, {KEY_X, Qt::Key_X},
            {KEY_Y, Qt::Key_Y}, {KEY_Z, Qt::Key_Z},
            {KEY_0, Qt::Key_0}, {KEY_1, Qt::Key_1}, {KEY_2, Qt::Key_2}, {KEY_3, Qt::Key_3},
            {KEY_4, Qt::Key_4}, {KEY_5, Qt::Key_5}, {KEY_6, Qt::Key_6}, {KEY_7, Qt::Key_7},
            {KEY_8, Qt::Key_8}, {KEY_9, Qt::Key_9},
            {KEY_KP0, Qt::Key_0}, {KEY_KP1, Qt::Key_1}, {KEY_KP2, Qt::Key_2},
            {KEY_KP3, Qt::Key_3}, {KEY_KP4, Qt::Key_4}, {KEY_KP5, Qt::Key_5},
            {KEY_KP6, Qt::Key_6}, {KEY_KP7, Qt::Key_7}, {KEY_KP8, Qt::Key_8},
            {KEY_KP9, Qt::Key_9}, {KEY_KPPLUS, Qt::Key_Plus}, {KEY_KPMINUS, Qt::Key_Minus},
            {KEY_KPASTERISK, Qt::Key_Asterisk}, {KEY_KPSLASH, Qt::Key_Slash},
            {KEY_KPDOT, Qt::Key_Period}, {KEY_KPENTER, Qt::Key_Enter},
            {KEY_F1, Qt::Key_F1}, {KEY_F2, Qt::Key_F2}, {KEY_F3, Qt::Key_F3},
            {KEY_F4, Qt::Key_F4}, {KEY_F5, Qt::Key_F5}, {KEY_F6, Qt::Key_F6},
            {KEY_F7, Qt::Key_F7}, {KEY_F8, Qt::Key_F8}, {KEY_F9, Qt::Key_F9},
            {KEY_F10, Qt::Key_F10}, {KEY_F11, Qt::Key_F11}, {KEY_F12, Qt::Key_F12},
            {KEY_ESC, Qt::Key_Escape}, {KEY_TAB, Qt::Key_Tab}, {KEY_SPACE, Qt::Key_Space},
            {KEY_ENTER, Qt::Key_Return}, {KEY_BACKSPACE, Qt::Key_Backspace},
            {KEY_INSERT, Qt::Key_Insert}, {KEY_DELETE, Qt::Key_Delete},
            {KEY_HOME, Qt::Key_Home}, {KEY_END, Qt::Key_End},
            {KEY_PAGEUP, Qt::Key_PageUp}, {KEY_PAGEDOWN, Qt::Key_PageDown},
            {KEY_UP, Qt::Key_Up}, {KEY_DOWN, Qt::Key_Down},
            {KEY_LEFT, Qt::Key_Left}, {KEY_RIGHT, Qt::Key_Right},
            {KEY_GRAVE, Qt::Key_QuoteLeft}, {KEY_MINUS, Qt::Key_Minus},
            {KEY_EQUAL, Qt::Key_Equal}, {KEY_LEFTBRACE, Qt::Key_BracketLeft},
            {KEY_RIGHTBRACE, Qt::Key_BracketRight}, {KEY_BACKSLASH, Qt::Key_Backslash},
            {KEY_SEMICOLON, Qt::Key_Semicolon}, {KEY_APOSTROPHE, Qt::Key_Apostrophe},
            {KEY_COMMA, Qt::Key_Comma}, {KEY_DOT, Qt::Key_Period}, {KEY_SLASH, Qt::Key_Slash}
        };
        return map.value(code, 0);
    }
};
