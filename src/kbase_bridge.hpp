#pragma once

#include "kbase_device.hpp"
#include <functional>
#include <utility>

namespace mali
{
    class Bridge
    {
    public:
        using Read = std::function<bool(U, unsigned char*, U)>;
        using Write = std::function<bool(U, const unsigned char*, U)>;

        struct Command
        {
            Operation operation;
            unsigned size;
            bool input;
            bool output;
        };

        bool bind(std::uint32_t request, Command command)
        {
            auto fields = Request::decode(request);
            if (fields.type != abi::Type || fields.size != command.size
                || fields.dir != ((command.input ? 1u : 0u)
                    | (command.output ? 2u : 0u)))
            {
                return false;
            }

            return commands.emplace(request, command).second;
        }

        std::int64_t dispatch(
            Device& device, U fd, U request, U address,
            const Read& read, const Write& write) const
        {
            if (request > UINT32_MAX)
            {
                return abi::UnsupportedIoctl;
            }

            auto it = commands.find(static_cast<std::uint32_t>(request));
            if (it == commands.end())
            {
                return abi::UnsupportedIoctl;
            }

            const auto& command = it->second;
            if (command.size && (!address || address > UINT64_MAX - command.size))
            {
                return abi::BadAddress;
            }

            std::vector<unsigned char> buffer(command.size);
            if (command.input && command.size
                && !read(address, buffer.data(), buffer.size()))
            {
                return abi::BadAddress;
            }

            auto result = device.dispatch(fd, command.operation, buffer);
            if (result >= 0 && command.output && command.size
                && !write(address, buffer.data(), buffer.size()))
            {
                return abi::BadAddress;
            }

            return result;
        }

    private:
        std::map<std::uint32_t, Command> commands;
    };
}
