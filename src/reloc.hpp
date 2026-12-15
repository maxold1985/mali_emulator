#pragma once
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <stdexcept>
#include <iostream>
#include <functional>
using U=uint64_t;
// Memory callbacks use guest virtual addresses, not host pointers.
template<class Read,class Write> void relocate(U base,const std::map<U,U>& d,Read read,Write write,std::function<U(const std::string&)> resolve=
{
})
{
    auto tag=[&](U t)
    {
        auto i=d.find(t);
        return i==d.end()?U(0):i->second;
    };
    U count=0, unresolved=0, unsupported=0;
    std::set<std::string> names;
    auto rel=[&](U off,U info,U add)
    {
        U type=uint32_t(info),sym=info>>32;
        if(type==0)return;
        if(type==1027)
        {
            write(base+off,base+add);
            ++count;
            return;
        }
        if(type!=257&&type!=1025&&type!=1026)
        {
            ++unsupported;
            return;
        }
        U s=base+tag(6)+sym*24;
        U name=read(s,4),sh=read(s+6,2),val=read(s+8,8);
        if(!sh)
        {
            std::string n;
            for(U j=name;j<tag(10);++j)
            {
                char c=char(read(base+tag(5)+j,1));
                if(!c)break;
                n+=c;
            }
            if(resolve)
            {
                U addr=resolve(n);
                if(addr)
                {
                    write(base+off,addr+add);
                    ++count;
                    return;
                }
            }
            names.insert(n);
            ++unresolved;
            return;
        }
        write(base+off,(sh==0xfff1?val:base+val)+add);
        ++count;
    };
    auto rela=[&](U addr,U size)
    {
        if(size%24)throw std::runtime_error("bad RELA size");
        for(U i=0;i<size;i+=24)
        {
            U p=base+addr+i;
            rel(read(p,8),read(p+8,8),read(p+16,8));
        }
    };
    if(tag(8))rela(tag(7),tag(8));
    if(tag(2))
    {
        if(tag(20)!=7)throw std::runtime_error("non-RELA PLT");
        rela(tag(23),tag(2));
    }
    U cursor=0;
    if(tag(35)%8)throw std::runtime_error("bad RELR size");
    for(U i=0;i<tag(35);i+=8)
    {
        U x=read(base+tag(36)+i,8);
        if(!(x&1))
        {
            cursor=base+x;
            write(cursor,read(cursor,8)+base);
            cursor+=8;
            ++count;
        }
        else
        {
            if(!cursor)throw std::runtime_error("bad RELR bitmap");
            for(unsigned b=1;b<64;++b)if(x&(U(1)<<b))
            {
                U p=cursor+(b-1)*8;
                write(p,read(p,8)+base);
                ++count;
            }
            cursor+=63*8;
        }
    }
    // Android APS2 packed RELA: signed LEB128 groups.
    if(tag(0x60000012))
    {
        U p=base+tag(0x60000011),end=p+tag(0x60000012);
        if(read(p,4)!=0x32535041)throw std::runtime_error("bad APS2 magic");
        p+=4;
        auto leb=[&]()
        {
            U v=0;
            unsigned shift=0;
            U b;
            do
            {
                if(p>=end||shift>=64)throw std::runtime_error("bad SLEB128");
                b=read(p++,1);
                v|=(b&127)<<shift;
                shift+=7;
            }
            while(b&128);
            if(shift<64&&(b&64))v|=(~U(0))<<shift;
            return v;
        };
        U left=leb(),off=leb(),add=0;
        if(left>10000000)throw std::runtime_error("APS2 count");
        while(left)
        {
            U n=leb(),f=leb();
            if(!n||n>left||f>15||((f&4)&&!(f&8)))throw std::runtime_error("APS2 group");
            U delta=(f&2)?leb():0,info=(f&1)?leb():0,ad=(f&8)&&(f&4)?leb():0;
            for(U i=0;i<n;++i)
            {
                off+=(f&2)?delta:leb();
                U ri=(f&1)?info:leb();
                if(f&8)add+=(f&4)?ad:leb();
                else add=0;
                rel(off,ri,add);
            }
            left-=n;
        }
    }
    std::cout<<std::dec<<"Applied relocations: "<<count<<"\nUnresolved imports: "<<unresolved<<"\nUnsupported relocations: "<<unsupported<<'\n';
    for(auto& n:names)std::cout<<"IMPORT "<<n<<'\n';
}
