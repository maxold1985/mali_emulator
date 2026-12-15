#include "gpu_mmu.hpp"
#include <array>
#include <iostream>

int main()
{
    mali::Mmu mmu;
    auto first = std::make_shared<mali::Mmu::Page>();
    auto second = std::make_shared<mali::Mmu::Page>();
    constexpr auto rw = mali::Mmu::Read | mali::Mmu::Write;

    if (!mmu.map(0x1000, first, rw) || !mmu.map(0x2000, second, rw))
    {
        return 1;
    }

    if (mmu.map(0x1001, first, rw) || mmu.map(0x1000, second, rw))
    {
        return 2;
    }

    std::array<unsigned char, 4> data{1, 2, 3, 4};
    if (!mmu.transfer(0x1ffe, data, true)
        || first->bytes[4095] != 2 || second->bytes[0] != 3)
    {
        return 3;
    }

    data.fill(0);
    if (!mmu.transfer(0x1ffe, data, false) || data[3] != 4)
    {
        return 4;
    }

    if (!mmu.protect(0x2000, mali::Mmu::Read))
    {
        return 5;
    }

    data.fill(9);
    if (mmu.transfer(0x1ffe, data, true) || first->bytes[4095] != 2)
    {
        return 6;
    }

    if (mmu.accessible(0x2000, 1, mali::Mmu::Execute)
        || mmu.accessible(UINT64_MAX, 2, mali::Mmu::Read))
    {
        return 7;
    }

    if (!mmu.unmap(0x2000) || mmu.transfer(0x1ffe, data, false))
    {
        return 8;
    }

    std::cout << "GPU MMU tests passed\n";
    return 0;
}
