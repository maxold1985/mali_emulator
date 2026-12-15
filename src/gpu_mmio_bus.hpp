#pragma once

#include "gpu_control.hpp"
#include <unicorn/unicorn.h>

namespace mali
{
    // Caller owns the engine and must detach before destroying this adapter.
    class GpuMmioBus
    {
    public:
        explicit GpuMmioBus(GpuControl& control) : gpu(control)
        {
        }

        GpuMmioBus(const GpuMmioBus&) = delete;
        GpuMmioBus& operator=(const GpuMmioBus&) = delete;

        bool attach(uc_engine* cpu, std::uint64_t address)
        {
            if (engine || !cpu || (address & 4095)
                || address > UINT64_MAX - Size)
            {
                return false;
            }

            if (uc_mmio_map(cpu, address, Size, read, this, write, this)
                != UC_ERR_OK)
            {
                return false;
            }

            engine = cpu;
            base = address;
            return true;
        }

        bool detach()
        {
            if (!engine)
            {
                return true;
            }

            if (uc_mem_unmap(engine, base, Size) != UC_ERR_OK)
            {
                return false;
            }

            engine = nullptr;
            return true;
        }

        bool faulted() const
        {
            return fault;
        }

        void clearFault()
        {
            fault = false;
        }

    private:
        static constexpr std::uint64_t Size = 0x2000;
        GpuControl& gpu;
        uc_engine* engine{};
        std::uint64_t base{};
        bool fault{};

        static std::uint64_t read(uc_engine* cpu, std::uint64_t offset,
                                  unsigned size, void* data)
        {
            auto& self = *static_cast<GpuMmioBus*>(data);
            if (size == 4 && offset < Size && !(offset & 3))
            {
                auto value = self.gpu.read(static_cast<std::uint32_t>(offset));
                if (value)
                {
                    return *value;
                }
            }

            self.fault = true;
            uc_emu_stop(cpu);
            return 0;
        }

        static void write(uc_engine* cpu, std::uint64_t offset,
                          unsigned size, std::uint64_t value, void* data)
        {
            auto& self = *static_cast<GpuMmioBus*>(data);
            if (size == 4 && offset < Size && !(offset & 3)
                && self.gpu.write(static_cast<std::uint32_t>(offset),
                                  static_cast<std::uint32_t>(value)))
            {
                return;
            }

            self.fault = true;
            uc_emu_stop(cpu);
        }
    };
}
