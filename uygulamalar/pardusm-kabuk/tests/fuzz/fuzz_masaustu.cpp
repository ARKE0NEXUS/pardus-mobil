#include "fuzz_ortak.h"

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t *veri, std::size_t boy)
{
    kabuk::fuzz::masaustu_veri(veri, boy);
    return 0;
}
