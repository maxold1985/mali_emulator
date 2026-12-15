#pragma once

#include "job_mmio.hpp"
#include <map>

namespace mali
{
    class GpuControl
    {
    public:
        // Identification values must be supplied by a verified device profile.
        explicit GpuControl(std::optional<std::uint32_t> gpuId = std::nullopt)
        {
            if (gpuId)
            {
                properties.emplace(0, *gpuId);
            }
        }

        bool defineProperty(std::uint32_t offset, std::uint32_t value)
        {
            if ((offset & 3) || offset >= 0x1000)
            {
                return false;
            }

            return properties.emplace(offset, value).second;
        }

        std::optional<std::uint32_t> read(std::uint32_t offset) const
        {
            if (offset >= 0x1000)
            {
                return jm.read(offset);
            }

            auto it = properties.find(offset);
            if (it == properties.end())
            {
                return std::nullopt;
            }

            return it->second;
        }

        bool write(std::uint32_t offset, std::uint32_t value)
        {
            return offset >= 0x1000 && jm.write(offset, value);
        }

        JobManager& jobs()
        {
            return jm.jobs();
        }

    private:
        std::map<std::uint32_t, std::uint32_t> properties;
        JobMmio jm;
    };
}
