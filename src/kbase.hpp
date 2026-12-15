#pragma once
#include <cstdint>
#include <map>
#include <vector>
#include <optional>
#include <limits>
namespace mali
{
    using U=uint64_t;
    // Internal GPU VA model, not a verified proprietary KBase ABI.
    class Memory
    {
        struct Region
        {
            U owner, pages, committed, flags;
            std::vector<unsigned char> bytes;
        };
        std::map<U,Region> regions;
        U next=0x800000000ULL, used=0;
        public: static constexpr U page=4096, limit=64*1024*1024;
        U allocate(U owner,U pages,U committed,U flags)
        {
            if(!pages||committed>pages||pages>limit/page||pages*page>limit-used||next>std::numeric_limits<U>::max()-pages*page)return 0;
            U addr=next;
            regions.emplace(addr,Region
            {
                owner,pages,committed,flags,std::vector<unsigned char>(committed*page)
            });
            next+=pages*page;
            used+=pages*page;
            return addr;
        }
        bool release(U owner,U addr)
        {
            auto i=regions.find(addr);
            if(i==regions.end()||i->second.owner!=owner)return false;
            used-=i->second.pages*page;
            regions.erase(i);
            return true;
        }
        void close(U owner)
        {
            for(auto i=regions.begin();i!=regions.end();)
            {
                if(i->second.owner==owner)
                {
                    used-=i->second.pages*page;
                    i=regions.erase(i);
                }
                else ++i;
            }
        }
        std::optional<U> query(U owner,U addr,unsigned q)const
        {
            auto i=regions.find(addr);
            if(i==regions.end()||i->second.owner!=owner)return
            {
            };
            switch(q)
            {
                case 1:return i->second.committed;
                case 2:return i->second.pages;
                case 3:return i->second.flags;
                default:return
                {
                };
            }
        }
        bool transfer(U owner,U addr,unsigned char* data,U n,bool write)
        {
            auto i=regions.upper_bound(addr);
            if(i==regions.begin())return false;
            --i;
            auto& r=i->second;
            U off=addr-i->first;
            if(r.owner!=owner||off>r.bytes.size()||n>r.bytes.size()-off)return false;
            for(U j=0;j<n;++j)
            {
                if(write)r.bytes[off+j]=data[j];
                else data[j]=r.bytes[off+j];
            }
            return true;
        }
    };
    struct Request
    {
        unsigned type,nr,size,dir;
        static Request decode(U x)
        {
            return
            {
                unsigned(x>>8)&255,unsigned(x)&255,unsigned(x>>16)&16383,unsigned(x>>30)&3
            };
        }
    };
}
