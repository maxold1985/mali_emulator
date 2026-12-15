#include <unicorn/unicorn.h>
#include <unicorn/arm64.h>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <vector>
#include <stdexcept>
#include <string>
#include <iterator>
#include <memory>
#include "reloc.hpp"
#include "hle.hpp"
using U=uint64_t;
static void check(uc_err e)
{
    if(e!=UC_ERR_OK)throw std::runtime_error(uc_strerror(e));
}
struct Elf
{
    std::vector<unsigned char>b;
    U get(U p,unsigned n)const
    {
        if(p>b.size()||n>b.size()-p)throw std::runtime_error("ELF bounds");
        U v=0;
        for(unsigned i=0;i<n;i++)v|=U(b[p+i])<<(8*i);
        return v;
    }
    explicit Elf(const char*path)
    {
        std::ifstream f(path,std::ios::binary);
        if(!f)throw std::runtime_error("open failed");
        b.assign(std::istreambuf_iterator<char>(f),
        {
        });
        if(get(0,4)!=0x464c457f||get(4,1)!=2||get(5,1)!=1||get(18,2)!=183||get(16,2)!=3)throw std::runtime_error("expected AArch64 ELF64 ET_DYN");
    }
};
constexpr U base=0x100000000ULL, stack=0x700000000ULL, stop=0x710000000ULL;
int main(int argc,char**argv)
{
    try
    {
        if(argc<2||argc>3)throw std::runtime_error("usage: mali_driver_run driver.so [--probe]");
        Elf e(argv[1]);
        uc_engine*raw=nullptr;
        check(uc_open(UC_ARCH_ARM64,UC_MODE_ARM,&raw));
        std::unique_ptr<uc_engine,decltype(&uc_close)>uc(raw,uc_close);
        U ph=e.get(32,8),ent=e.get(54,2),num=e.get(56,2);
        if(ent<56)throw std::runtime_error("bad phdr");
        std::map<U,U> dyn;
        for(U i=0;i<num;i++)
        {
            U p=ph+i*ent;
            if(e.get(p,4)==2)
            {
                U off=e.get(p+8,8),sz=e.get(p+32,8);
                for(U j=0;j+16<=sz;j+=16)
                {
                    U t=e.get(off+j,8);
                    if(!t)break;
                    dyn[t]=e.get(off+j+8,8);
                }
            }
            if(e.get(p,4)!=1)continue;
            U flags=e.get(p+4,4),off=e.get(p+8,8),va=e.get(p+16,8),fs=e.get(p+32,8),ms=e.get(p+40,8);
            if(!ms)continue;
            if(fs>ms||off>e.b.size()||fs>e.b.size()-off||va>0x40000000||ms>0x40000000-va)throw std::runtime_error("bad segment");
            U lo=(base+va)&~U(4095),hi=(base+va+ms+4095)&~U(4095);
            check(uc_mem_map(raw,lo,hi-lo,UC_PROT_ALL));
            check(uc_mem_write(raw,base+va,e.b.data()+off,fs));
            unsigned prot=((flags&4)?UC_PROT_READ:0)|((flags&2)?UC_PROT_WRITE:0)|((flags&1)?UC_PROT_EXEC:0);
            (void)prot;
            std::cout<<"Mapped PT_LOAD 0x"<<std::hex<<base+va<<" size 0x"<<ms<<'\n';
        }
        check(uc_mem_map(raw,stack,0x100000,UC_PROT_READ|UC_PROT_WRITE));
        U sp=stack+0x100000;
        check(uc_reg_write(raw,UC_ARM64_REG_SP,&sp));
        auto rd=[&](U p,unsigned n)
        {
            unsigned char b[8]
            {
            };
            check(uc_mem_read(raw,p,b,n));
            U v=0;
            for(unsigned i=0;i<n;++i)v|=U(b[i])<<(8*i);
            return v;
        };
        auto wr=[&](U p,U v)
        {
            unsigned char b[8];
            for(unsigned i=0;i<8;++i)b[i]=v>>(8*i);
            check(uc_mem_write(raw,p,b,8));
        };
        Hle hle(raw);
        relocate(base,dyn,rd,wr,[&](const std::string& n)
        {
            return hle.resolve(n);
        });
        std::cout<<"Driver entry not called; some imports may remain unresolved. Experimental RWX mappings.\n";
        if(argc==3)
        {
            if(std::string(argv[2])!="--probe")throw std::runtime_error("unknown option");
            check(uc_mem_map(raw,stop,4096,UC_PROT_ALL));
            uint32_t code[]=
            {
                0xd28000a0,0x91000c00
            };
            check(uc_mem_write(raw,stop,code,sizeof code));
            check(uc_emu_start(raw,stop,stop+8,1000000,2));
            U x=0;
            check(uc_reg_read(raw,UC_ARM64_REG_X0,&x));
            std::cout<<"CPU probe X0="<<std::dec<<x<<'\n';
            if(x!=8)return 2;
        }
        return 0;
    }
    catch(const std::exception&e)
    {
        std::cerr<<e.what()<<'\n';
        return 1;
    }
}
