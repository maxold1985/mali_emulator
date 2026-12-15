#include "gpu_control.hpp"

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
    if (mmio.read(0x1800) != 0x1000 || mmio.read(0x1804) != 8
        || mmio.read(0x1810) != 1 || mmio.read(0x1818) != 2)
    {
        return 5;
    }

    mali::GpuControl unknown;
    mali::GpuControl configured(0x12345678);
    if (unknown.read(0) || configured.read(0) != 0x12345678
        || configured.write(0, 0) || configured.defineProperty(1, 0)
        || !configured.write(0x1008, 1) || configured.read(0x1008) != 1)
    {
        return 6;
    }

    return 0;
}
