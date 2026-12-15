#pragma once

#include "kbase.hpp"
#include "kbase_context.hpp"
#include <map>
#include <span>
#include <cstring>

namespace mali
{
    // Internal protocol only. Native r32p1 command numbers are not assumed.
    enum class Operation
    {
        Version,
        Properties,
        Configure,
        Allocate,
        Free,
        Query
    };

    struct Allocation
    {
        U pages;
        U committed;
        U flags;
        U address;
    };

    struct Query
    {
        U address;
        U selector;
        U value;
    };

    class Device
    {
        Memory memory;
        std::map<U, Context> contexts;
        std::optional<Version> supported;
        std::vector<unsigned char> properties;
        std::uint32_t allowedFlags;

    public:
        explicit Device(
            std::optional<Version> version = std::nullopt,
            std::vector<unsigned char> props = {},
            std::uint32_t mask = 0)
            : supported(version), properties(std::move(props)), allowedFlags(mask)
        {
        }

        bool open(U fd)
        {
            return contexts.try_emplace(fd, supported).second;
        }

        bool close(U fd)
        {
            memory.close(fd);
            return contexts.erase(fd) != 0;
        }

        std::int64_t dispatch(U fd, Operation op, std::span<unsigned char> bytes)
        {
            auto it = contexts.find(fd);
            if (it == contexts.end())
            {
                return abi::BadDescriptor;
            }

            auto& ctx = it->second;
            if (op == Operation::Version)
            {
                return exchange<Version>(bytes, [&](Version& v)
                {
                    return ctx.negotiate(v);
                });
            }

            if (!ctx.ready())
            {
                return abi::InvalidArgument;
            }

            switch (op)
            {
                case Operation::Properties:
                    if (properties.empty())
                    {
                        return abi::UnsupportedIoctl;
                    }
                    if (bytes.empty())
                    {
                        return properties.size();
                    }
                    if (bytes.size() < properties.size())
                    {
                        return abi::InvalidArgument;
                    }
                    std::memcpy(bytes.data(), properties.data(), properties.size());
                    return properties.size();

                case Operation::Configure:
                    return exchange<std::uint32_t>(bytes, [&](std::uint32_t& flags)
                    {
                        return ctx.configure(flags, allowedFlags);
                    });

                case Operation::Allocate:
                    return exchange<Allocation>(bytes, [&](Allocation& a)
                    {
                        if (!a.pages || a.committed > a.pages)
                        {
                            return abi::InvalidArgument;
                        }
                        a.address = memory.allocate(fd, a.pages, a.committed, a.flags);
                        return a.address ? std::int64_t(0) : abi::OutOfMemory;
                    });

                case Operation::Free:
                    return exchange<U>(bytes, [&](U& address)
                    {
                        return memory.release(fd, address)
                            ? std::int64_t(0) : abi::InvalidArgument;
                    });

                case Operation::Query:
                    return exchange<Query>(bytes, [&](Query& q)
                    {
                        if (q.selector < 1 || q.selector > 3)
                        {
                            return abi::InvalidArgument;
                        }
                        auto value = memory.query(fd, q.address, unsigned(q.selector));
                        if (!value)
                        {
                            return abi::InvalidArgument;
                        }
                        q.value = *value;
                        return std::int64_t(0);
                    });

                default:
                    return abi::UnsupportedIoctl;
            }
        }

        bool transfer(U fd, U address, std::span<unsigned char> bytes, bool write)
        {
            return contexts.count(fd)
                && memory.transfer(fd, address, bytes.data(), bytes.size(), write);
        }

        Mmu::Backing backing(U fd, U address) const
        {
            if (!contexts.count(fd))
            {
                return nullptr;
            }

            return memory.backing(fd, address);
        }

    private:
        template<class T, class F>
        static std::int64_t exchange(std::span<unsigned char> bytes, F fn)
        {
            if (bytes.size() != sizeof(T))
            {
                return abi::InvalidArgument;
            }

            T value{};
            std::memcpy(&value, bytes.data(), sizeof(T));
            auto result = fn(value);
            if (result >= 0)
            {
                std::memcpy(bytes.data(), &value, sizeof(T));
            }
            return result;
        }
    };
}
