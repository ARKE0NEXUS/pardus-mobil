// Tek satırlık durum günlüğü. Hem stderr'e hem syslog'a ("pardusm-kabuk" kimliğiyle)
// yazılır: oturum PAM ile kendi kapsamına (session-N.scope) taşındığından ve tty'ye bağlı
// çalıştığından stderr günlüğe ulaşmayabilir; syslog her durumda journald'a düşer.
// QEMU denetimi "PARDUSM-…" ile başlayan satırları `journalctl -t pardusm-kabuk` ile okur.
#pragma once

#include <QString>

#include <cstdio>
#include <syslog.h>

inline void gunluk(const QString &s)
{
    static const bool acik = [] {
        openlog("pardusm-kabuk", LOG_PID, LOG_USER);
        return true;
    }();
    (void)acik;
    const QByteArray b = s.toUtf8();
    std::fprintf(stderr, "%s\n", b.constData());
    std::fflush(stderr);
    syslog(LOG_NOTICE, "%s", b.constData());
}
