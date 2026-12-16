// Bulanık sınama (fuzzing) ortak giriş noktaları (Q1.06, GL6.05).
// Hem libFuzzer (KABUK_FUZZ=ON) hem de belirlenimli duman sınaması (fuzz-duman) kullanır.
#pragma once

#include "bildirim.h"
#include "kilit_durumu.h"
#include "masaustu.h"
#include "metin.h"
#include "yol.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace kabuk::fuzz {

inline void masaustu_veri(const std::uint8_t *veri, std::size_t boy)
{
    const std::string icerik(reinterpret_cast<const char *>(veri), boy);
    masaustu::Ortam ortam;
    ortam.diller = {"tr_TR", "tr"};
    ortam.masaustleri = {"X-PardusM", "GNOME"};
    ortam.calistirilabilir = [](const std::string &a) { return !a.empty() && a[0] != '!'; };
    const auto u = masaustu::coz(icerik, "fuzz.desktop", "/tmp/fuzz.desktop", ortam);
    if (u) {
        (void)masaustu::komut(*u);
        (void)u->arama_alanlari();
    }
}

inline void yol_veri(const std::uint8_t *veri, std::size_t boy)
{
    const std::string d(reinterpret_cast<const char *>(veri), boy);
    (void)yol::coz(d);
}

inline void metin_veri(const std::uint8_t *veri, std::size_t boy)
{
    const std::string s(reinterpret_cast<const char *>(veri), boy);
    const auto u32 = metin::coz(s);
    (void)metin::kodla(u32);
    (void)metin::kucult(s);
    (void)metin::sadelestir(s);
    (void)metin::sira_anahtari(s);
    const std::size_t orta = boy / 2;
    const std::string sorgu(reinterpret_cast<const char *>(veri), orta);
    const std::string alan(reinterpret_cast<const char *>(veri + orta), boy - orta);
    (void)metin::eslesir(sorgu, {alan, s});
}

inline void bildirim_veri(const std::uint8_t *veri, std::size_t boy)
{
    bildirim::BildirimKutusu kutu;
    std::size_t i = 0;
    while (i < boy) {
        const std::uint8_t op = veri[i++] % 5;
        if (op == 0) {
            bildirim::Bildirim b;
            const std::size_t u_boy = (i < boy) ? (veri[i++] % 24) : 0;
            const std::size_t gercek_u = std::min(u_boy, boy - i);
            b.uygulama.assign(reinterpret_cast<const char *>(veri + i), gercek_u);
            i += gercek_u;
            const std::size_t b_boy = (i < boy) ? (veri[i++] % 40) : 0;
            const std::size_t gercek_b = std::min(b_boy, boy - i);
            b.baslik.assign(reinterpret_cast<const char *>(veri + i), gercek_b);
            i += gercek_b;
            b.aciliyet = bildirim::aciliyet_coz((i < boy) ? static_cast<int>(veri[i++]) : 1);
            b.kalici = (i < boy) && ((veri[i++] & 1u) != 0);
            b.sure_ms = (i < boy) ? static_cast<std::int32_t>(static_cast<std::int8_t>(veri[i++])) * 200 : -1;
            const std::uint32_t degistir = (i < boy) ? static_cast<std::uint32_t>(veri[i++] % 8) : 0;
            b.eylemler = bildirim::eylemleri_coz({b.uygulama, b.baslik, "k"});
            const std::uint32_t id = kutu.ekle(std::move(b), degistir);
            if (const auto kayit = kutu.bul(id)) {
                (void)kutu.balon_goster(*kayit);
                (void)kutu.zaman_asimi_ms(*kayit);
            }
        } else if (op == 1) {
            const std::uint32_t id = (i < boy) ? static_cast<std::uint32_t>(veri[i++] % 64) : 0;
            (void)kutu.kapat(id);
        } else if (op == 2) {
            kutu.rahatsiz_etme((i < boy) && ((veri[i++] & 1u) != 0));
        } else if (op == 3) {
            (void)kutu.tumunu_temizle((i < boy) && ((veri[i++] & 1u) != 0));
        } else {
            (void)kutu.uygulamalar();
        }
    }
}

inline void kilit_durumu_veri(const std::uint8_t *veri, std::size_t boy)
{
    const std::string icerik(reinterpret_cast<const char *>(veri), boy);
    const auto d = kilit::coz(icerik);
    (void)kilit::kodla(d);
    (void)kilit::kalan_ceza_sn(d, 1000000);
}

}  // namespace kabuk::fuzz
