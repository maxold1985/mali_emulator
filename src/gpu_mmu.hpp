#pragma once

#include <array>
#include <cstdint>
#include <map>
#include <memory>
#include <algorithm>
#include <span>
#include <limits>

namespace mali
{
    class Mmu
    {
    public:
        using Address = std::uint64_t;
        static constexpr Address PageSize = 4096;

        enum Permission : unsigned
        {
            Read = 1,
            Write = 2,
            Execute = 4
        };

        struct alignas(PageSize) Page
        {
            std::array<unsigned char, PageSize> bytes{};
        };

        using Backing = std::shared_ptr<Page>;

        bool map(Address address, Backing page, unsigned permissions)
        {
            if (address % PageSize || !page || !permissions
                || (permissions & ~7u))
            {
                return false;
            }

            return entries.emplace(address, Entry{page, permissions}).second;
        }

        bool unmap(Address address)
        {
            return entries.erase(address) != 0;
        }

        bool protect(Address address, unsigned permissions)
        {
            auto it = entries.find(address);
            if (it == entries.end() || (permissions & ~7u))
            {
                return false;
            }

            it->second.permissions = permissions;
            return true;
        }

        Backing backing(Address address) const
        {
            auto it = entries.find(address);
            return it == entries.end() ? nullptr : it->second.page;
        }

        bool accessible(Address address, Address size, unsigned permission) const
        {
            if (size && address > std::numeric_limits<Address>::max() - (size - 1))
            {
                return false;
            }

            while (size)
            {
                auto base = address & ~(PageSize - 1);
                auto it = entries.find(base);
                if (it == entries.end()
                    || (it->second.permissions & permission) != permission)
                {
                    return false;
                }

                auto count = std::min(size, PageSize - (address - base));
                size -= count;
                address += count;
            }

            return true;
        }

        bool transfer(Address address, std::span<unsigned char> data, bool write)
        {
            if (!accessible(address, data.size(), write ? Write : Read))
            {
                return false;
            }

            while (!data.empty())
            {
                auto base = address & ~(PageSize - 1);
                auto offset = address - base;
                auto count = std::min<Address>(data.size(), PageSize - offset);
                auto* ptr = entries.at(base).page->bytes.data() + offset;

                if (write)
                {
                    std::copy_n(data.data(), count, ptr);
                }
                else
                {
                    std::copy_n(ptr, count, data.data());
                }

                data = data.subspan(count);
                address += count;
            }

            return true;
        }

    private:
        struct Entry
        {
            Backing page;
            unsigned permissions;
        };

        std::map<Address, Entry> entries;
    };
}
