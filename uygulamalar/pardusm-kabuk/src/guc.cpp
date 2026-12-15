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
        const std::size_t sira = aygitlar_.size();
        auto *b = new QSocketNotifier(fd, QSocketNotifier::Read, this);
        connect(b, &QSocketNotifier::activated, this, [this, sira] { oku(sira); });
        aygitlar_.push_back({fd, b, {}});
    }
}

GucDugmesi::~GucDugmesi()
{
    for (Aygit &a : aygitlar_) {
        if (a.bildirici)
            a.bildirici->setEnabled(false);
        if (a.fd >= 0) {
            ::close(a.fd);
            a.fd = -1;
        }
    }
}

void GucDugmesi::oku(std::size_t sira)
{
    if (sira >= aygitlar_.size())
        return;
    Aygit &a = aygitlar_[sira];
    if (a.fd < 0)
        return;
    input_event olay{};
    for (;;) {
        const ssize_t n = ::read(a.fd, &olay, sizeof olay);
        if (n < 0) {
            if (errno == EINTR)
                continue;
            if (errno == EAGAIN || errno == EWOULDBLOCK)
                break;
            // Aygıt söküldü (ENODEV vb.): bildiriciyi kapatıp sonsuz döngüyü önle
            a.bildirici->setEnabled(false);
            ::close(a.fd);
            a.fd = -1;
            a.basili.invalidate();
            break;
        }
        if (n == 0) {
            a.bildirici->setEnabled(false);
            ::close(a.fd);
            a.fd = -1;
            a.basili.invalidate();
            break;
        }
        if (n != static_cast<ssize_t>(sizeof olay))
            break;
        if (olay.type != EV_KEY || olay.code != KEY_POWER)
            continue;
        if (olay.value == 1) {
            a.basili.start();
            Q_EMIT basildi();
        } else if (olay.value == 0 && a.basili.isValid()) {
            Q_EMIT birakildi(a.basili.elapsed());
            a.basili.invalidate();
        }
    }
}
