#include <cstdint>
#include <vector>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <algorithm>
using U=uint64_t;
struct Elf
{
    std::vector<unsigned char> b;
    struct Seg
    {
        U off,va,fs,ms;
    };
    std::vector<Seg> seg;
    U get(U p,unsigned n) const
    {
        if(p>b.size()||n>b.size()-p) throw std::runtime_error("ELF bounds");
        U v=0;
        for(unsigned i=0;i<n;i++)v|=U(b[p+i])<<(8*i);
        return v;
    }
    std::string str(U p) const
    {
        std::string s;
        while(p<b.size()&&b[p])s+=char(b[p++]);
        if(p==b.size())throw std::runtime_error("unterminated string");
        return s;
    }
    U offset(U va) const
    {
        for(auto s:seg)if(va>=s.va&&va-s.va<s.fs)return s.off+va-s.va;
        throw std::runtime_error("unmapped VA");
    }
    explicit Elf(const char* path)
    {
        std::ifstream f(path,std::ios::binary);
        if(!f)throw std::runtime_error("open failed");
        b.assign(std::istreambuf_iterator<char>(f),
        {
        });
        if(get(0,4)!=0x464c457f||get(4,1)!=2||get(5,1)!=1||get(18,2)!=183)throw std::runtime_error("expected AArch64 ELF64 LE");
    }
    void inspect()
    {
        U ph=get(32,8), es=get(54,2), count=get(56,2), dyn=0, ds=0;
        if(es<56)throw std::runtime_error("bad phdr");
        for(U i=0;i<count;i++)
        {
            U p=ph+i*es,t=get(p,4);
            Seg s
            {
                get(p+8,8),get(p+16,8),get(p+32,8),get(p+40,8)
            };
            if(s.off>b.size()||s.fs>b.size()-s.off)throw std::runtime_error("segment bounds");
            if(t==1)
            {
                seg.push_back(s);
                std::cout<<"LOAD VA 0x"<<std::hex<<s.va<<" size 0x"<<s.ms<<std::dec<<'\n';
            }
            if(t==2)
            {
                dyn=s.off;
                ds=s.fs;
            }
        }
        U st=0;
        std::vector<U> needed;
        for(U p=dyn;p+16<=dyn+ds;p+=16)
        {
            U t=get(p,8),v=get(p+8,8);
            if(!t)break;
            if(t==5)st=v;
            if(t==1)needed.push_back(v);
            if(t==7||t==8||t==23||t==0x60000011||t==0x60000012)std::cout<<"relocation metadata tag 0x"<<std::hex<<t<<" value 0x"<<v<<std::dec<<'\n';
        }
        if(st)for(U n:needed)std::cout<<"NEEDED "<<str(offset(st+n))<<'\n';
        U sh=get(40,8), se=get(58,2), sn=get(60,2);
        if(se>=64)for(U i=0;i<sn;i++)
        {
            U p=sh+i*se;
            if(get(p+4,4)!=11)continue;
            U o=get(p+24,8),sz=get(p+32,8),ent=get(p+56,8),link=get(p+40,4);
            if(link>=sn||ent<24)continue;
            U strings=get(sh+link*se+24,8);
            for(U j=0;j<sz/ent;j++)
            {
                U q=o+j*ent;
                auto name=str(strings+get(q,4));
                if(name=="eglInitialize"||name=="glCompileShader"||name=="vkGetInstanceProcAddr"||name=="vkCreateInstance")std::cout<<"SYMBOL "<<name<<" VA 0x"<<std::hex<<get(q+8,8)<<std::dec<<'\n';
            }
        }
        std::cout<<"Inspection only; driver not executed.\n";
    }
};
int main(int argc,char**argv)
{
    try
    {
        if(argc!=2)throw std::runtime_error("usage: mali_driver_inspect driver.so");
        Elf e(argv[1]);
        e.inspect();
        return 0;
    }
    catch(const std::exception&e)
    {
        std::cerr<<e.what()<<'\n';
        return 1;
    }
}
