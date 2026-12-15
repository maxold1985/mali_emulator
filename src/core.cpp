#include "core.hpp"
#include <bit>
#include <cmath>
#include <fstream>
#include <sstream>
#include <stdexcept>
void Core::step(const Instruction& i)
{
    auto& d=r.at(i.d);
    auto a=r.at(i.a), b=r.at(i.b), c=r.at(i.c);
    auto f=[](uint32_t x)
    {
        return std::bit_cast<float>(x);
    };
    auto bits=[](float x)
    {
        return std::bit_cast<uint32_t>(x);
    };
    size_t next=pc+1;
    if(i.op=="MOV") d=i.imm;
    else if(i.op=="FADD") d=bits(f(a)+f(b));
    else if(i.op=="FMIN") d=bits(std::fmin(f(a),f(b)));
    else if(i.op=="FMA") d=bits(std::fma(f(a),f(b),f(c)));
    else if(i.op=="IADD") d=a+b;
    else if(i.op=="ISUB") d=a-b;
    else if(i.op=="IMUL") d=a*b;
    else if(i.op=="FRCP") d=bits(1.0f/f(a));
    else if(i.op=="FRSQ") d=bits(1.0f/std::sqrt(f(a)));
    else if(i.op=="LOAD" || i.op=="STORE")
    {
        uint64_t addr=uint64_t(a)+i.imm;
        if(addr+4>memory.size()) throw std::runtime_error("memory fault");
        if(i.op=="LOAD")
        {
            d=0;
            for(unsigned j=0;j<4;j++) d|=uint32_t(memory[addr+j])<<(8*j);
        }
        else for(unsigned j=0;j<4;j++) memory[addr+j]=uint8_t(d>>(8*j));
    }
    else if(i.op=="BZ")
    {
        if(a==0) next=i.imm;
    }
    else if(i.op=="END") halted=true;
    else if(i.op!="NOP") throw std::runtime_error("unknown instruction: "+i.op);
    pc=next;
}
void Core::run(const std::vector<Instruction>& p)
{
    for(unsigned n=0;!halted;n++)
    {
        if(n==1000000 || pc>=p.size()) throw std::runtime_error("execution limit or invalid PC");
        step(p[pc]);
    }
}
std::vector<Instruction> assemble(const std::string& path)
{
    std::ifstream in(path);
    if(!in) throw std::runtime_error("cannot open source");
    std::vector<Instruction> p;
    std::string line;
    while(std::getline(in,line))
    {
        line=line.substr(0,line.find(';'));
        for(char& ch:line) if(ch==',') ch=' ';
        std::istringstream s(line);
        Instruction i;
        if(!(s>>i.op)) continue;
        auto token=[&]()
        {
            std::string t;
            if(!(s>>t)) throw std::runtime_error("missing operand");
            return t;
        };
        auto num=[](const std::string& t)
        {
            size_t end;
            auto v=std::stoull(t,&end,0);
            if(end!=t.size()||v>0xffffffffULL) throw std::runtime_error("invalid number");
            return uint32_t(v);
        };
        auto reg=[&]()
        {
            auto t=token();
            if(t.size()<2||t[0]!='R') throw std::runtime_error("expected register");
            auto v=num(t.substr(1));
            if(v>=64) throw std::runtime_error("invalid register");
            return unsigned(v);
        };
        if(i.op=="MOV")
        {
            i.d=reg();
            i.imm=num(token());
        }
        else if(i.op=="BZ")
        {
            i.a=reg();
            i.imm=num(token());
        }
        else if(i.op=="LOAD"||i.op=="STORE")
        {
            i.d=reg();
            i.a=reg();
            i.imm=num(token());
        }
        else if(i.op=="FRCP"||i.op=="FRSQ")
        {
            i.d=reg();
            i.a=reg();
        }
        else if(i.op=="FADD"||i.op=="FMIN"||i.op=="FMA"||i.op=="IADD"||i.op=="ISUB"||i.op=="IMUL")
        {
            i.d=reg();
            i.a=reg();
            i.b=reg();
            if(i.op=="FMA") i.c=reg();
        }
        else if(i.op!="END"&&i.op!="NOP") throw std::runtime_error("unknown opcode: "+i.op);
        std::string extra;
        if(s>>extra) throw std::runtime_error("extra operand");
        p.push_back(i);
    }
    return p;
}
