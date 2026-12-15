#pragma once

#include <array>
#include <cstdint>
#include <functional>

namespace mali
{
    // Internal JM model. Register layout is deliberately not exposed as native MMIO.
    class JobManager
    {
    public:
        using U = std::uint64_t;
        enum class State { Idle, Queued, Running, Done, Fault };
        struct Job
        {
            U head{};
            U affinity{};
            std::uint32_t config{};
        };
        struct Slot
        {
            Job job{};
            State state = State::Idle;
        };
        static constexpr unsigned Count = 3;
        using Execute = std::function<bool(const Job&)>;

        bool submit(unsigned index, Job job)
        {
            if (index >= Count || !job.head || (job.head & 7))
            {
                return false;
            }
            auto& slot = slots[index];
            if (slot.state != State::Idle)
            {
                return false;
            }
            slot = Slot{job, State::Queued};
            return true;
        }

        bool step(unsigned index, const Execute& execute)
        {
            if (index >= Count || slots[index].state != State::Queued || !execute)
            {
                return false;
            }
            auto& slot = slots[index];
            slot.state = State::Running;
            bool success = false;
            try
            {
                success = execute(slot.job);
            }
            catch (...)
            {
                success = false;
            }
            slot.state = success ? State::Done : State::Fault;
            pending |= 1u << (index + (success ? 0 : 16));
            return true;
        }

        const Slot* status(unsigned index) const
        {
            return index < Count ? &slots[index] : nullptr;
        }

        bool retire(unsigned index)
        {
            if (index >= Count)
            {
                return false;
            }
            auto& slot = slots[index];
            if (slot.state != State::Done && slot.state != State::Fault)
            {
                return false;
            }
            slot = {};
            return true;
        }

        bool reset()
        {
            for (const auto& slot : slots)
            {
                if (slot.state == State::Running)
                {
                    return false;
                }
            }

            slots = {};
            pending = 0;
            mask = 0;
            return true;
        }

        std::uint32_t rawInterrupts() const
        {
            return pending;
        }

        std::uint32_t interrupts() const
        {
            return pending & mask;
        }

        void setMask(std::uint32_t value)
        {
            mask = value & 0x00070007u;
        }

        void acknowledge(std::uint32_t value)
        {
            pending &= ~value;
        }

    private:
        std::array<Slot, Count> slots{};
        std::uint32_t pending{};
        std::uint32_t mask{};
    };
}
