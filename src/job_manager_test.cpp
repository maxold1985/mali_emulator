#include "job_manager.hpp"

int main()
{
    using J = mali::JobManager;
    J jm;
    if (jm.submit(3, {8, 1, 0}) || jm.submit(0, {3, 1, 0}))
    {
        return 1;
    }
    if (!jm.submit(0, {8, 1, 0}) || jm.submit(0, {16, 1, 0}))
    {
        return 2;
    }
    if (!jm.step(0, [](const J::Job& job) { return job.head == 8; }))
    {
        return 3;
    }
    if (jm.status(0)->state != J::State::Done || jm.rawInterrupts() != 1
        || jm.interrupts() != 0)
    {
        return 4;
    }
    jm.setMask(1);
    if (jm.interrupts() != 1)
    {
        return 5;
    }
    jm.acknowledge(1);
    if (jm.rawInterrupts() || !jm.retire(0))
    {
        return 6;
    }
    if (!jm.submit(1, {16, 1, 0})
        || !jm.step(1, [](const J::Job&) { return false; })
        || jm.status(1)->state != J::State::Fault
        || jm.rawInterrupts() != (1u << 17))
    {
        return 7;
    }
    return 0;
}
