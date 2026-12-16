#include "fuzz_common.h"

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t *data, std::size_t size)
{
    shell::fuzz::fuzz_notifications(data, size);
    return 0;
}
