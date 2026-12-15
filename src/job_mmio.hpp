#pragma once

#include "job_manager.hpp"
#include <optional>

namespace mali
{
    // Experimental JM register subset, not a complete Valhall hardware model.
    class JobMmio
    {
        JobManager manager;
        std::array<JobManager::Job, JobManager::Count> next{};
        std::uint32_t mask{};

    public:
        std::optional<std::uint32_t> read(std::uint32_t offset) const
        {
            switch (offset)
            {
                case 0x1000: return manager.rawInterrupts();
                case 0x1008: return mask;
                case 0x100c: return manager.interrupts();
            }

            if (offset < 0x1800 || offset >= 0x1980 || (offset & 3))
            {
                return std::nullopt;
            }

            unsigned index = (offset - 0x1800) / 0x80;
            unsigned reg = (offset - 0x1800) % 0x80;
            const auto& job = next[index];
            const auto& active = manager.status(index)->job;
            switch (reg)
            {
                case 0x00: return std::uint32_t(active.head);
                case 0x04: return std::uint32_t(active.head >> 32);
                case 0x10: return std::uint32_t(active.affinity);
                case 0x14: return std::uint32_t(active.affinity >> 32);
                case 0x18: return active.config;
                case 0x40: return std::uint32_t(job.head);
                case 0x44: return std::uint32_t(job.head >> 32);
                case 0x50: return std::uint32_t(job.affinity);
                case 0x54: return std::uint32_t(job.affinity >> 32);
                case 0x58: return job.config;
                default: return std::nullopt;
            }
        }

        bool write(std::uint32_t offset, std::uint32_t value)
        {
            if (offset == 0x1004)
            {
                manager.acknowledge(value);
                return true;
            }
            if (offset == 0x1008)
            {
                mask = value & 0x00070007u;
                manager.setMask(mask);
                return true;
            }
            if (offset < 0x1800 || offset >= 0x1980 || (offset & 3))
            {
                return false;
            }

            unsigned index = (offset - 0x1800) / 0x80;
            unsigned reg = (offset - 0x1800) % 0x80;
            auto& job = next[index];
            switch (reg)
            {
                case 0x40: low(job.head, value); return true;
                case 0x44: high(job.head, value); return true;
                case 0x50: low(job.affinity, value); return true;
                case 0x54: high(job.affinity, value); return true;
                case 0x58: job.config = value; return true;
                case 0x60:
                    if (value == 0)
                    {
                        return true;
                    }
                    return value == 1 && manager.submit(index, job);
                default: return false;
            }
        }

        JobManager& jobs()
        {
            return manager;
        }

    private:
        static void low(std::uint64_t& target, std::uint32_t value)
        {
            target = (target & 0xffffffff00000000ULL) | value;
        }

        static void high(std::uint64_t& target, std::uint32_t value)
        {
            target = (target & 0xffffffffULL) | (std::uint64_t(value) << 32);
        }
    };
}
