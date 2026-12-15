#pragma once

#include "gpu_mmu.hpp"
#include <unicorn/unicorn.h>

namespace mali
{
    class SharedMemory
    {
        uc_engine* engine;
        Mmu mmu;

    public:
        explicit SharedMemory(uc_engine* cpu) : engine(cpu)
        {
        }

        SharedMemory(const SharedMemory&) = delete;
        SharedMemory& operator=(const SharedMemory&) = delete;

        bool map(Mmu::Address address, unsigned permissions)
        {
            return mapBacking(address, std::make_shared<Mmu::Page>(), permissions);
        }

        bool mapBacking(Mmu::Address address, Mmu::Backing page,
                        unsigned permissions)
        {
            if (!mmu.map(address, page, permissions))
            {
                return false;
            }

            auto result = uc_mem_map_ptr(
                engine, address, Mmu::PageSize, cpuPermissions(permissions),
                page->bytes.data());

            if (result != UC_ERR_OK)
            {
                mmu.unmap(address);
                return false;
            }

            mappings.emplace(address, std::move(page));
            return true;
        }

        bool unmap(Mmu::Address address)
        {
            if (!mappings.count(address))
            {
                return false;
            }

            if (uc_mem_unmap(engine, address, Mmu::PageSize) != UC_ERR_OK)
            {
                return false;
            }

            mmu.unmap(address);
            mappings.erase(address);
            return true;
        }

        bool protect(Mmu::Address address, unsigned permissions)
        {
            if (!mappings.count(address) || (permissions & ~7u))
            {
                return false;
            }

            if (uc_mem_protect(engine, address, Mmu::PageSize,
                               cpuPermissions(permissions)) != UC_ERR_OK)
            {
                return false;
            }

            return mmu.protect(address, permissions);
        }

        bool transfer(Mmu::Address address,
                      std::span<unsigned char> data, bool write)
        {
            return mmu.transfer(address, data, write);
        }

        // Call before destroying the engine or releasing this object.
        bool clear()
        {
            while (!mappings.empty())
            {
                if (!unmap(mappings.begin()->first))
                {
                    return false;
                }
            }

            return true;
        }

    private:
        std::map<Mmu::Address, Mmu::Backing> mappings;

        static unsigned cpuPermissions(unsigned permissions)
        {
            unsigned result = 0;
            if (permissions & Mmu::Read)
            {
                result |= UC_PROT_READ;
            }
            if (permissions & Mmu::Write)
            {
                result |= UC_PROT_WRITE;
            }
            if (permissions & Mmu::Execute)
            {
                result |= UC_PROT_EXEC;
            }
            return result;
        }
    };
}
