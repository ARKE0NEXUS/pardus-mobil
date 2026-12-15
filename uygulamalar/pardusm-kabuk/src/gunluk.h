// Tek satırlık durum günlüğü (stderr; oturumda systemd journal'a düşer). QEMU denetimi
// "PARDUSM-…" ile başlayan satırları okur.
#pragma once

#include <QString>

#include <cstdio>

inline void gunluk(const QString &s)
{
    std::fprintf(stderr, "%s\n", s.toUtf8().constData());
    std::fflush(stderr);
}
