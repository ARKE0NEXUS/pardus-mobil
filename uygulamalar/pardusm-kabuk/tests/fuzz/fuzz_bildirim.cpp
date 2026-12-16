#include "fuzz_ortak.h"

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t *veri, std::size_t boy)
{
    kabuk::fuzz::bildirim_veri(veri, boy);
    return 0;
}
