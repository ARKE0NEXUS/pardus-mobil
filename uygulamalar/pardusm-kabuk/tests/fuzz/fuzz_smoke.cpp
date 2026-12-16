// Deterministic fuzz smoke runner executing adversarial seeds and 500 mutations
// against all core parsers without requiring libFuzzer (runs in every ASan+UBSan CI job).
#include "fuzz_common.h"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace {

struct XorShift64 {
    std::uint64_t state = 0x5041524455534DULL;
    std::uint64_t next()
    {
        std::uint64_t x = state;
        x ^= x << 13;
        x ^= x >> 7;
        x ^= x << 17;
        state = x;
        return x;
    }
};

void feed(void (*target)(const std::uint8_t *, std::size_t), const std::string &s)
{
    target(reinterpret_cast<const std::uint8_t *>(s.data()), s.size());
}

void run_mutations(const char *name, void (*target)(const std::uint8_t *, std::size_t),
                   const std::vector<std::string> &seeds, XorShift64 &rng)
{
    for (const auto &seed : seeds)
        feed(target, seed);

    std::vector<std::uint8_t> buf;
    for (int round = 0; round < 500; ++round) {
        const std::string &base = seeds[static_cast<std::size_t>(rng.next()) % seeds.size()];
        buf.assign(base.begin(), base.end());
        const int edits = 1 + static_cast<int>(rng.next() % 6);
        for (int k = 0; k < edits; ++k) {
            const std::uint64_t r = rng.next();
            switch (r % 4) {
            case 0:
                if (!buf.empty())
                    buf[static_cast<std::size_t>(rng.next()) % buf.size()] = static_cast<std::uint8_t>(rng.next());
                break;
            case 1:
                if (buf.size() < 4096)
                    buf.push_back(static_cast<std::uint8_t>(rng.next()));
                break;
            case 2:
                if (!buf.empty())
                    buf.pop_back();
                break;
            case 3: {
                const std::size_t new_len = static_cast<std::size_t>(rng.next() % 256);
                buf.resize(new_len);
                for (auto &b : buf)
                    b = static_cast<std::uint8_t>(rng.next());
                break;
            }
            }
        }
        target(buf.data(), buf.size());
    }
    std::printf("  [PASS] fuzz-smoke: %s (%zu seeds + 500 mutations)\n", name, seeds.size());
}

}  // namespace

int main()
{
    XorShift64 rng;

    const std::string huge_desktop = "[Desktop Entry]\nType=Application\nName=" + std::string(16384, 'A')
                                     + "\nExec=\"a \\\"b\\\" $HOME\" %U %i %c %k %%\n";
    run_mutations("desktop", shell::fuzz::fuzz_desktop,
                  {"",
                   std::string("\0\0[Desktop Entry]\0", 18),
                   "[Desktop Entry]\nType=Application\nName[tr_TR]=İğüşöç\nExec=sh -c \"echo \\\"hi\\\"\"\n",
                   "[Desktop Entry]\nType=Application\nName=X\nExec=\"unclosed\n",
                   "[Desktop Entry]\nType=Application\nName=X\nExec=a \\\nOnlyShowIn=;;;GNOME;\n",
                   huge_desktop},
                  rng);

    run_mutations("svg_path", shell::fuzz::fuzz_svg_path,
                  {"",
                   "M0 0L10 10z",
                   "M12 3a0 0 0 1 0 0 18",
                   "M12 3a1e309 1e309 99999 1 1 -1e309 1e309",
                   "M0 0A-5 -5 45 1 0 10 10C1 2 3 4 5 6S7 8 9 10Q1 2 3 4T5 6H7V8Z",
                   "M1e-999 .5..5---+++",
                   "M1 2 " + std::string(2000, '1')},
                  rng);

    run_mutations("text", shell::fuzz::fuzz_text,
                  {"",
                   "İIıiĞğÜüŞşÖöÇç",
                   "\xFF\xFE\xC0\xAF\xE0\x80\x80\xF4\x90\x80\x80",
                   "\xC3",
                   "\xE2\x82",
                   "\xF0\x9F\x98",
                   std::string("a\0b\0İ", 6)},
                  rng);

    run_mutations("notifications", shell::fuzz::fuzz_notifications,
                  {"",
                   std::string(600, '\x00'),
                   std::string("\x00\x05" "AFAD!" "\x04" "Warn\x02\x01\x00\x00\x03\x00\x04", 19),
                   std::string(300, '\xFF')},
                  rng);

    run_mutations("lock_state", shell::fuzz::fuzz_lock_state,
                  {"",
                   "failures=5\nuntil=1700000000\n",
                   "failures=-999\nuntil=9999999999999999999999\n",
                   std::string("hata=1\0bitis=2", 14)},
                  rng);

    run_mutations("emergency_info", shell::fuzz::fuzz_emergency_info,
                  {"",
                   "name=Test\nblood_type=0 Rh-\ncontact=Alice|+905551112233\n",
                   "112",
                   "kisi=||||\n" + std::string(500, 'x')},
                  rng);

    run_mutations("brightness", shell::fuzz::fuzz_brightness,
                  {"",
                   "Volume: 0.72\n",
                   "Volume: 0.45 [MUTED]\n",
                   "Volume: NaN\n",
                   std::string("\x00\xff\xff\x01", 4)},
                  rng);

    run_mutations("wifi_and_qr", shell::fuzz::fuzz_wifi_and_qr,
                  {"",
                   "WIFI:T:WPA;S:Pardus\\;Mobil;P:parola\\:123;;",
                   "https://giris.turkiye.gov.tr/Giris/qr?code=1234",
                   "otpauth://totp/Pardus:egemen?secret=JBSWY3DPEHPK3PXP&issuer=Pardus",
                   "*:eduroam:AA\\:BB\\:CC:78:5180 MHz:WPA2 802.1X\n :Cafe:11\\:22:45:2412 MHz:--\n"},
                  rng);

    std::printf("FUZZ SMOKE RESULT: 8 targets passed\n");
    return 0;
}
