#include "platform/power_key.h"

#include <QDir>
#include <QSocketNotifier>

#include <cerrno>
#include <climits>
#include <fcntl.h>
#include <linux/input.h>
#include <sys/ioctl.h>
#include <unistd.h>

namespace {

bool test_bit(const unsigned char *bits, int bit)
{
    return (bits[bit / CHAR_BIT] >> (bit % CHAR_BIT)) & 1;
}

}  // namespace

PowerKeyListener::PowerKeyListener(QObject *parent) : QObject(parent)
{
    const QDir dir(QStringLiteral("/dev/input"));
    const auto names = dir.entryList({QStringLiteral("event*")}, QDir::System | QDir::Files);
    for (const QString &name : names) {
        const QByteArray path = dir.filePath(name).toLocal8Bit();
        const int fd = ::open(path.constData(), O_RDONLY | O_NONBLOCK | O_CLOEXEC);
        if (fd < 0)
            continue;
        unsigned char keys[KEY_MAX / CHAR_BIT + 1] = {};
        if (::ioctl(fd, EVIOCGBIT(EV_KEY, sizeof keys), keys) < 0 || !test_bit(keys, KEY_POWER)) {
            ::close(fd);
            continue;
        }
        const std::size_t idx = devices_.size();
        auto *notifier = new QSocketNotifier(fd, QSocketNotifier::Read, this);
        connect(notifier, &QSocketNotifier::activated, this, [this, idx] { read_device(idx); });
        devices_.push_back({fd, notifier, {}});
    }
}

PowerKeyListener::~PowerKeyListener()
{
    for (InputDevice &dev : devices_) {
        if (dev.notifier)
            dev.notifier->setEnabled(false);
        if (dev.fd >= 0) {
            ::close(dev.fd);
            dev.fd = -1;
        }
    }
}

void PowerKeyListener::read_device(std::size_t index)
{
    if (index >= devices_.size())
        return;
    InputDevice &dev = devices_[index];
    if (dev.fd < 0)
        return;

    input_event ev{};
    for (;;) {
        const ssize_t n = ::read(dev.fd, &ev, sizeof ev);
        if (n < 0) {
            if (errno == EINTR)
                continue;
            if (errno == EAGAIN || errno == EWOULDBLOCK)
                break;
            dev.notifier->setEnabled(false);
            ::close(dev.fd);
            dev.fd = -1;
            dev.held_timer.invalidate();
            break;
        }
        if (n == 0) {
            dev.notifier->setEnabled(false);
            ::close(dev.fd);
            dev.fd = -1;
            dev.held_timer.invalidate();
            break;
        }
        if (n != static_cast<ssize_t>(sizeof ev))
            break;
        if (ev.type != EV_KEY || ev.code != KEY_POWER)
            continue;
        if (ev.value == 1) {
            dev.held_timer.start();
            Q_EMIT pressed();
        } else if (ev.value == 0 && dev.held_timer.isValid()) {
            Q_EMIT released(dev.held_timer.elapsed());
            dev.held_timer.invalidate();
        }
    }
}
