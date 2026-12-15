#pragma once

#include "kbase_abi.hpp"
#include <algorithm>
#include <cstdint>
#include <optional>

namespace mali
{
    struct Version
    {
        std::uint16_t major;
        std::uint16_t minor;
    };

    static_assert(sizeof(Version) == 4);

    class Context
    {
        std::optional<Version> negotiated;
        std::optional<Version> supported;
        std::uint32_t flags = 0;

    public:
        explicit Context(std::optional<Version> version = std::nullopt)
            : supported(version)
        {
        }

        std::int64_t negotiate(Version& requested)
        {
            if (!supported)
            {
                return abi::UnsupportedIoctl;
            }

            if (requested.major != supported->major)
            {
                return abi::InvalidArgument;
            }

            requested.minor = std::min(requested.minor, supported->minor);
            negotiated = requested;
            return 0;
        }

        bool ready() const
        {
            return negotiated.has_value();
        }

        std::optional<Version> version() const
        {
            return negotiated;
        }

        std::int64_t configure(std::uint32_t value, std::uint32_t allowedMask)
        {
            if (!ready() || (value & ~allowedMask) != 0)
            {
                return abi::InvalidArgument;
            }

            flags = value;
            return 0;
        }

        std::uint32_t contextFlags() const
        {
            return flags;
        }
    };
}
