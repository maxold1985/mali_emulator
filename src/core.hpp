#pragma once
#include <array>
#include <cstdint>
#include <vector>
#include <string>
struct Instruction
{
    std::string op;
    unsigned d=0,a=0,b=0,c=0;
    uint32_t imm=0;
};
struct Core
{
    std::array<uint32_t,64> r
    {
    };
    std::vector<uint8_t> memory=std::vector<uint8_t>(65536);
    size_t pc=0;
    bool halted=false;
    void step(const Instruction& i);
    void run(const std::vector<Instruction>& program);
};
std::vector<Instruction> assemble(const std::string& path);
