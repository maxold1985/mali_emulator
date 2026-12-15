#include "job_mmio.hpp"

int main()
{
    mali::JobMmio mmio;
    if (!mmio.write(0x1840, 0x1000)
        || !mmio.write(0x1844, 8)
        || !mmio.write(0x1850, 1)
        || !mmio.write(0x1858, 2)
        || !mmio.write(0x1008, 1)
        || !mmio.write(0x1860, 1))
    {
        return 1;
    }

    if (!mmio.jobs().step(0, [](const mali::JobManager::Job& job)
    {
        return job.head == 0x800001000ULL && job.affinity == 1
            && job.config == 2;
    }))
    {
        return 2;
    }

    if (mmio.read(0x1000) != 1 || mmio.read(0x100c) != 1
        || !mmio.write(0x1004, 1) || mmio.read(0x100c) != 0)
    {
        return 3;
    }

    if (mmio.write(0x1980, 1) || mmio.read(0x1841)
        || mmio.write(0x1860, 2))
    {
        return 4;
    }
    return 0;
}
