// Belirlenimli bulanık sınama (fuzz smoke) koşucusu: libFuzzer olmadan da her CI çalışmasında
// (özellikle ASan + UBSan ile, GL6.05 / Q1.06) dört ayrıştırıcıya karşı zorlayıcı tohumlar ve
// 2000 mutasyonlu girdi çalıştırır.

#include "fuzz_ortak.h"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace {

struct XorShift64 {
    std::uint64_t durum = 0x5041524455534DULL;
    std::uint64_t sonraki()
    {
        std::uint64_t x = durum;
        x ^= x << 13;
        x ^= x >> 7;
        x ^= x << 17;
        durum = x;
        return x;
    }
};

void besle(void (*hedef)(const std::uint8_t *, std::size_t), const std::string &s)
{
    hedef(reinterpret_cast<const std::uint8_t *>(s.data()), s.size());
}

void mutasyon_kos(const char *ad, void (*hedef)(const std::uint8_t *, std::size_t),
                  const std::vector<std::string> &tohumlar, XorShift64 &rng)
{
    for (const auto &t : tohumlar)
        besle(hedef, t);

    std::vector<std::uint8_t> tampon;
    for (int tur = 0; tur < 500; ++tur) {
        const std::string &taban = tohumlar[static_cast<std::size_t>(rng.sonraki()) % tohumlar.size()];
        tampon.assign(taban.begin(), taban.end());
        const int degisim = 1 + static_cast<int>(rng.sonraki() % 6);
        for (int k = 0; k < degisim; ++k) {
            const std::uint64_t r = rng.sonraki();
            switch (r % 4) {
            case 0:
                if (!tampon.empty())
                    tampon[static_cast<std::size_t>(rng.sonraki()) % tampon.size()] = static_cast<std::uint8_t>(rng.sonraki());
                break;
            case 1:
                if (tampon.size() < 4096)
                    tampon.push_back(static_cast<std::uint8_t>(rng.sonraki()));
                break;
            case 2:
                if (!tampon.empty())
                    tampon.pop_back();
                break;
            case 3: {
                const std::size_t yeni = static_cast<std::size_t>(rng.sonraki() % 256);
                tampon.resize(yeni);
                for (auto &b : tampon)
                    b = static_cast<std::uint8_t>(rng.sonraki());
                break;
            }
            }
        }
        hedef(tampon.data(), tampon.size());
    }
    std::printf("  [GEÇTİ] fuzz-duman: %s (%zu tohum + 500 mutasyon)\n", ad, tohumlar.size());
}

}  // namespace

int main()
{
    XorShift64 rng;

    const std::string dev_desktop = "[Desktop Entry]\nType=Application\nName=" + std::string(16384, 'A')
                                    + "\nExec=\"a \\\"b\\\" $HOME\" %U %i %c %k %%\n";
    mutasyon_kos("masaustu", kabuk::fuzz::masaustu_veri,
                 {"",
                  std::string("\0\0[Desktop Entry]\0", 18),
                  "[Desktop Entry]\nType=Application\nName[tr_TR]=İğüşöç\nExec=sh -c \"echo \\\"hi\\\"\"\n",
                  "[Desktop Entry]\nType=Application\nName=X\nExec=\"kapanmamis\n",
                  "[Desktop Entry]\nType=Application\nName=X\nExec=a \\\nOnlyShowIn=;;;GNOME;\n",
                  dev_desktop},
                 rng);

    mutasyon_kos("yol", kabuk::fuzz::yol_veri,
                 {"",
                  "M0 0L10 10z",
                  "M12 3a0 0 0 1 0 0 18",
                  "M12 3a1e309 1e309 99999 1 1 -1e309 1e309",
                  "M0 0A-5 -5 45 1 0 10 10C1 2 3 4 5 6S7 8 9 10Q1 2 3 4T5 6H7V8Z",
                  "M1e-999 .5..5---+++",
                  "M1 2 " + std::string(2000, '1')},
                 rng);

    mutasyon_kos("metin", kabuk::fuzz::metin_veri,
                 {"",
                  "İIıiĞğÜüŞşÖöÇç",
                  "\xFF\xFE\xC0\xAF\xE0\x80\x80\xF4\x90\x80\x80",
                  "\xC3",
                  "\xE2\x82",
                  "\xF0\x9F\x98",
                  std::string("a\0b\0İ", 6)},
                 rng);

    mutasyon_kos("bildirim", kabuk::fuzz::bildirim_veri,
                 {"",
                  std::string(600, '\x00'),
                  std::string("\x00\x05" "AFAD!" "\x04" "Acil\x02\x01\x00\x00\x03\x00\x04", 19),
                  std::string(300, '\xFF')},
                 rng);

    mutasyon_kos("kilit_durumu", kabuk::fuzz::kilit_durumu_veri,
                 {"",
                  "hata=5\nbitis=1700000000\n",
                  "hata=-999\nbitis=9999999999999999999999\n",
                  std::string("hata=1\0bitis=2", 14)},
                 rng);

    std::printf("FUZZ DUMAN SONUÇ: 5 hedef geçti\n");
    return 0;
}
