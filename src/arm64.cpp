#include <unicorn/unicorn.h>
#include <unicorn/arm64.h>
#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <memory>
static void check(uc_err e)
{
    if(e!=UC_ERR_OK)throw std::runtime_error(uc_strerror(e));
}
int main()
{
    try
    {
        uc_engine* raw=nullptr;
        check(uc_open(UC_ARCH_ARM64,UC_MODE_ARM,&raw));
        std::unique_ptr<uc_engine,decltype(&uc_close)> uc(raw,uc_close);
        constexpr uint64_t base=0x100000, stack=0x200000;
        check(uc_mem_map(raw,base,0x1000,UC_PROT_ALL));
        check(uc_mem_map(raw,stack,0x10000,UC_PROT_READ|UC_PROT_WRITE));
        uint64_t sp=stack+0x10000;
        check(uc_reg_write(raw,UC_ARM64_REG_SP,&sp));
        const uint32_t code[]=
        {
            0xD28000A0,0x91000C00
        };
        check(uc_mem_write(raw,base,code,sizeof(code)));
        check(uc_emu_start(raw,base,base+sizeof(code),1000000,2));
        uint64_t x0=0;
        check(uc_reg_read(raw,UC_ARM64_REG_X0,&x0));
        std::cout<<"X0 = "<<x0<<'\n';
        return x0==8?0:1;
    }
    catch(const std::exception& e)
    {
        std::cerr<<e.what()<<'\n';
        return 1;
    }
}
