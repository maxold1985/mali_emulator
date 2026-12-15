#include "core.hpp"
#include <iostream>
#include <bit>
#include <iomanip>
int main(int argc,char** argv)
{
    try
    {
        if(argc!=2)
        {
            std::cerr<<"usage: maliemu program.asm\n";
            return 1;
        }
        Core c;
        c.run(assemble(argv[1]));
        for(unsigned i=0;i<64;i++) if(c.r[i]) std::cout<<"R"<<i<<" = 0x"<<std::hex<<c.r[i]<<std::dec<<" uint="<<c.r[i]<<" float="<<std::bit_cast<float>(c.r[i])<<'\n';
        return 0;
    }
    catch(const std::exception& e)
    {
        std::cerr<<e.what()<<'\n';
        return 1;
    }
}
