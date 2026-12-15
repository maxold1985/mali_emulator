#include "kbase_device.hpp"
#include <array>
#include <iostream>

template<class T>
std::span<unsigned char> bytes(T& value)
{
    return {reinterpret_cast<unsigned char*>(&value), sizeof(T)};
}

int main()
{
    using namespace mali;

    // Synthetic test profile, not a native Mali ABI version.
    Device device(Version{1, 2}, {1, 2, 3}, 3);
    Version version{1, 5};
    Allocation allocation{4, 2, 0, 0};

    if (!device.open(100) || !device.open(101) || device.open(100))
    {
        return 1;
    }

    if (device.dispatch(100, Operation::Allocate, bytes(allocation)) != -22)
    {
        return 2;
    }

    if (device.dispatch(100, Operation::Version, bytes(version)) != 0
        || version.minor != 2)
    {
        return 3;
    }

    Version second{1, 2};
    if (device.dispatch(101, Operation::Version, bytes(second)) != 0)
    {
        return 4;
    }

    std::array<unsigned char, 3> props{};
    if (device.dispatch(100, Operation::Properties, {}) != 3
        || device.dispatch(100, Operation::Properties, props) != 3
        || props[2] != 3)
    {
        return 5;
    }

    std::uint32_t flags = 4;
    if (device.dispatch(100, Operation::Configure, bytes(flags)) != -22)
    {
        return 6;
    }

    flags = 3;
    if (device.dispatch(100, Operation::Configure, bytes(flags)) != 0
        || device.dispatch(100, Operation::Allocate, bytes(allocation)) != 0
        || allocation.address == 0)
    {
        return 7;
    }

    Query query{allocation.address, 1, 0};
    if (device.dispatch(100, Operation::Query, bytes(query)) != 0
        || query.value != 2
        || device.dispatch(101, Operation::Query, bytes(query)) != -22)
    {
        return 8;
    }

    std::array<unsigned char, 1> data{42};
    if (!device.transfer(100, allocation.address, data, true)
        || device.transfer(101, allocation.address, data, false)
        || device.transfer(100, allocation.address + 8192, data, false))
    {
        return 9;
    }

    data[0] = 0;
    if (!device.transfer(100, allocation.address, data, false)
        || data[0] != 42)
    {
        return 10;
    }

    if (device.dispatch(100, Operation::Free, bytes(allocation.address)) != 0
        || device.transfer(100, allocation.address, data, false)
        || !device.close(100)
        || device.dispatch(100, Operation::Version, bytes(version)) != -9)
    {
        return 11;
    }

    std::cout << "KBase device tests passed\n";
    return 0;
}
