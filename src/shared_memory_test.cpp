#include "shared_memory.hpp"
#include <array>
#include <memory>
#include <iostream>

int main()
{
    uc_engine* raw = nullptr;
    if (uc_open(UC_ARCH_ARM64, UC_MODE_ARM, &raw) != UC_ERR_OK)
    {
        return 1;
    }

    std::unique_ptr<uc_engine, decltype(&uc_close)> cpu(raw, uc_close);
    mali::SharedMemory shared(raw);
    constexpr auto address = 0x10000ULL;
    constexpr auto rw = mali::Mmu::Read | mali::Mmu::Write;

    int result = 0;
    std::array<unsigned char, 4> data{1, 2, 3, 4};

    if (!shared.map(address, rw))
    {
        return 2;
    }

    if (uc_mem_write(raw, address, data.data(), data.size()) != UC_ERR_OK)
    {
        result = 3;
    }

    data.fill(0);
    if (!shared.transfer(address, data, false) || data[3] != 4)
    {
        result = 4;
    }

    data.fill(42);
    if (!shared.transfer(address, data, true))
    {
        result = 5;
    }

    data.fill(0);
    if (uc_mem_read(raw, address, data.data(), data.size()) != UC_ERR_OK
        || data[0] != 42)
    {
        result = 6;
    }

    if (!shared.protect(address, mali::Mmu::Read)
        || shared.transfer(address, data, true))
    {
        result = 7;
    }

    if (!shared.clear())
    {
        // Close CPU before releasing backing pages on cleanup failure.
        cpu.reset();
        return 8;
    }

    if (result == 0)
    {
        std::cout << "Shared CPU/GPU memory tests passed\n";
    }

    return result;
}
