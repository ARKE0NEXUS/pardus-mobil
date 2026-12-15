#include "guc.h"

#include <QDir>
#include <QSocketNotifier>

#include <cerrno>
#include <climits>
#include <fcntl.h>
#include <linux/input.h>
#include <sys/ioctl.h>
#include <unistd.h>

namespace {

bool bit_var(const unsigned char *bitler, int bit)
{
    return (bitler[bit / CHAR_BIT] >> (bit % CHAR_BIT)) & 1;
}

}  // namespace

GucDugmesi::GucDugmesi(QObject *ebeveyn) : QObject(ebeveyn)
{
    const QDir dizin(QStringLiteral("/dev/input"));
    const auto adlar = dizin.entryList({QStringLiteral("event*")}, QDir::System | QDir::Files);
    for (const QString &ad : adlar) {
        const QByteArray yol = dizin.filePath(ad).toLocal8Bit();
        const int fd = ::open(yol.constData(), O_RDONLY | O_NONBLOCK | O_CLOEXEC);
        if (fd < 0)
            continue;
        unsigned char tuslar[KEY_MAX / CHAR_BIT + 1] = {};
        if (::ioctl(fd, EVIOCGBIT(EV_KEY, sizeof tuslar), tuslar) < 0 || !bit_var(tuslar, KEY_POWER)) {
            ::close(fd);
            continue;
        }
        auto *b = new QSocketNotifier(fd, QSocketNotifier::Read, this);
        connect(b, &QSocketNotifier::activated, this, [this, fd] { oku(fd); });
        aygitlar_.push_back({fd, b});
    }
}

GucDugmesi::~GucDugmesi()
{
    for (const Aygit &a : aygitlar_) {
        a.bildirici->setEnabled(false);
        ::close(a.fd);
    }
}

void GucDugmesi::oku(int fd)
{
    input_event olay{};
    for (;;) {
        const ssize_t n = ::read(fd, &olay, sizeof olay);
        if (n != static_cast<ssize_t>(sizeof olay))
            break;  // EAGAIN: okunacak olay kalmadı
        if (olay.type != EV_KEY || olay.code != KEY_POWER)
            continue;
        if (olay.value == 1) {
            basili_.start();
            Q_EMIT basildi();
        } else if (olay.value == 0 && basili_.isValid()) {
            Q_EMIT birakildi(basili_.elapsed());
            basili_.invalidate();
        }
    }
}
