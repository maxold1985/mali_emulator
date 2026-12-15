#pragma once

#include <cstdint>

namespace mali::abi
{
    enum class Direction : std::uint32_t
    {
        None = 0,
        Write = 1,
        Read = 2,
        ReadWrite = 3
    };

    constexpr std::uint32_t Type = 0x80;

    constexpr std::uint32_t encode(
        Direction direction,
        std::uint8_t number,
        std::uint16_t size)
    {
        return (static_cast<std::uint32_t>(direction) << 30)
            | ((static_cast<std::uint32_t>(size) & 0x3fff) << 16)
            | (Type << 8)
            | number;
    }

    constexpr bool matches(
        std::uint64_t request,
        Direction direction,
        std::uint8_t number,
        std::uint16_t size)
    {
        return size <= 0x3fff && request == encode(direction, number, size);
    }

    constexpr std::int64_t InvalidArgument = -22;
    constexpr std::int64_t BadDescriptor = -9;
    constexpr std::int64_t BadAddress = -14;
    constexpr std::int64_t OutOfMemory = -12;
    constexpr std::int64_t UnsupportedIoctl = -25;

    static_assert(encode(Direction::ReadWrite, 0, 4) == 0xc0048000);
}
