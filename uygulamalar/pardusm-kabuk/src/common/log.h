// Single-line status logger writing to both stderr and syslog ("pardusm-kabuk").
// Under PAM session units attached to tty7 stderr may bypass the journal, whereas
// syslog(LOG_NOTICE) always lands in `journalctl -t pardusm-kabuk`.
#pragma once

#include <QString>

#include <cstdio>
#include <syslog.h>

namespace shell {

inline void log_line(const QString &message)
{
    static const bool opened = [] {
        openlog("pardusm-kabuk", LOG_PID, LOG_USER);
        return true;
    }();
    (void)opened;
    const QByteArray utf8 = message.toUtf8();
    std::fprintf(stderr, "%s\n", utf8.constData());
    std::fflush(stderr);
    syslog(LOG_NOTICE, "%s", utf8.constData());
}

}  // namespace shell
