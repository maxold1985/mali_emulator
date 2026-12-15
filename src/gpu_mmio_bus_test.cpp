#include "gpu_mmio_bus.hpp"
#include <unicorn/arm64.h>
#include <array>
#include <memory>

int main()
{
    uc_engine* raw = nullptr;
    if (uc_open(UC_ARCH_ARM64, UC_MODE_ARM, &raw) != UC_ERR_OK)
    {
        return 1;
    }

    mali::GpuControl gpu(0x12345678);
    mali::GpuMmioBus bus(gpu);
    std::unique_ptr<uc_engine, decltype(&uc_close)> cpu(raw, uc_close);
    constexpr std::uint64_t code = 0x10000;
    constexpr std::uint64_t base = 0x20000;
    constexpr std::array<std::uint32_t, 2> instructions{
        0xb9400020, // LDR W0, [X1]
        0xb9000043  // STR W3, [X2]
    };

    if (!bus.attach(raw, base)
        || uc_mem_map(raw, code, 4096, UC_PROT_ALL) != UC_ERR_OK
        || uc_mem_write(raw, code, instructions.data(), sizeof(instructions)) != UC_ERR_OK)
    {
        return 2;
    }

    std::uint64_t x1 = base;
    std::uint64_t x2 = base + 0x1008;
    std::uint64_t x3 = 1;
    std::uint64_t x0 = 0;
    if (uc_reg_write(raw, UC_ARM64_REG_X1, &x1) != UC_ERR_OK
        || uc_reg_write(raw, UC_ARM64_REG_X2, &x2) != UC_ERR_OK
        || uc_reg_write(raw, UC_ARM64_REG_X3, &x3) != UC_ERR_OK
        || uc_emu_start(raw, code, code + sizeof(instructions), 0, 2) != UC_ERR_OK
        || uc_reg_read(raw, UC_ARM64_REG_X0, &x0) != UC_ERR_OK
        || x0 != 0x12345678 || gpu.read(0x1008) != 1 || bus.faulted())
    {
        return 3;
    }

    if (!bus.detach())
    {
        return 4;
    }

    return 0;
}
