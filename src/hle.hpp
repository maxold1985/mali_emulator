#pragma once
#include <unicorn/unicorn.h>
#include <unicorn/arm64.h>
#include <cstdint>
#include <map>
#include <string>
#include <vector>
#include <stdexcept>
#include <algorithm>
#include <iostream>
#include "kbase_bridge.hpp"
#include "shared_memory.hpp"
class Hle
{
    using U=uint64_t;
    uc_engine* u;
    U heap=0x500000000ULL, next=heap, tramp=0x600000000ULL;
    std::map<U,std::string> calls;
    std::map<std::string,U> symbols;
    std::map<U,U> allocations;
    uc_hook hook
    {
    };
    std::map<U,std::string> fds;
    U nextfd=100;
    mali::Device gpuDevice;
    mali::Bridge gpuBridge;
    mali::SharedMemory shared;
    U gpuNext = 0x700000000ULL;
    std::map<U, U> gpuMappings;
    uc_hook intr
    {
    };
    U tls=0x620000000ULL;
    static void ck(uc_err e)
    {
        if(e)throw std::runtime_error(uc_strerror(e));
    }
    U reg(int r)
    {
        U v=0;
        ck(uc_reg_read(u,r,&v));
        return v;
    }
    void set(int r,U v)
    {
        ck(uc_reg_write(u,r,&v));
    }
    U alloc(U n)
    {
        if(n>0x1000000) return 0;
        n=std::max<U>(16,(n+15)&~U(15));
        if(next-heap+n>0x1000000)return 0;
        U p=next;
        next+=n;
        allocations[p]=n;
        return p;
    }
    std::string str(U p)
    {
        std::string s;
        for(unsigned i=0;i<65536;++i)
        {
            char c;
            ck(uc_mem_read(u,p+i,&c,1));
            if(!c)return s;
            s+=c;
        }
        throw std::runtime_error("unterminated string");
    }
    U invoke(const std::string& n)
    {
        U a=reg(UC_ARM64_REG_X0),b=reg(UC_ARM64_REG_X1),c=reg(UC_ARM64_REG_X2);
        if(n=="malloc")return alloc(a);
        if(n=="calloc")
        {
            if(b&&a>0x1000000/b)return 0;
            return alloc(a*b);
        }
        if(n=="free")
        {
            allocations.erase(a);
            return 0;
        }
        if(n=="strlen")return str(a).size();
        if(n=="memcpy"||n=="memmove"||n=="memset")
        {
            if(c>0x1000000)throw std::runtime_error("HLE copy limit");
            std::vector<unsigned char> v(c);
            if(n=="memset")std::fill(v.begin(),v.end(),static_cast<unsigned char>(b));
            else ck(uc_mem_read(u,b,v.data(),c));
            ck(uc_mem_write(u,a,v.data(),c));
            return a;
        }
        if(n=="open"||n=="open64")return openPath(str(a));
        if(n=="close")return closeFd(a)?0:U(-1);
        if(n=="ioctl")return ioctl(a,b,c);
        if (n == "mmap" || n == "mmap64")
        {
            U result = mapMemory(a, b, c, reg(UC_ARM64_REG_X3),
                                 reg(UC_ARM64_REG_X4), reg(UC_ARM64_REG_X5));
            return result >= U(-4095) ? U(-1) : result;
        }
        if (n == "munmap")
        {
            return unmapMemory(a, b) == 0 ? 0 : U(-1);
        }
        throw std::runtime_error("unsupported import: "+n);
    }
    U openPath(const std::string& p)
    {
        if(p!="/dev/mali0"&&p!="/dev/mali")return U(-1);
        U fd=nextfd++;
        if (!gpuDevice.open(fd))
        {
            return U(-1);
        }
        fds[fd] = p;
        return fd;
    }
    bool closeFd(U fd)
    {
        if(!fds.erase(fd))return false;
        gpuDevice.close(fd);
        return true;
    }
    U ioctl(U fd,U req,U arg)
    {
        if(!fds.count(fd))return U(-9);
        auto r=mali::Request::decode(req);
        std::cerr<<"KBase request type="<<r.type<<" nr="<<r.nr<<" size="<<r.size<<" dir="<<r.dir<<" arg="<<std::hex<<arg<<std::dec<<'\n';
        return static_cast<U>(gpuBridge.dispatch(
            gpuDevice, fd, req, arg,
            [this](U address, unsigned char* data, U size)
            {
                return uc_mem_read(u, address, data, size) == UC_ERR_OK;
            },
            [this](U address, const unsigned char* data, U size)
            {
                return uc_mem_write(u, address, data, size) == UC_ERR_OK;
            }));
    }
    // Experimental mapping: offset is a GPU virtual address, not a native cookie.
    U mapMemory(U address, U length, U prot, U flags, U fd, U offset)
    {
        if (address || !length || length > 0x1000000 || (prot & ~7ULL)
            || (flags & 0x10))
        {
            return U(-22);
        }

        U size = (length + 4095) & ~U(4095);
        if (flags & 0x20)
        {
            next = (next + 4095) & ~U(4095);
            U p = alloc(size);
            return p ? p : U(-12);
        }

        if (!fds.count(fd))
        {
            return U(-9);
        }

        if (flags != 1 || !prot || offset % 4096
            || offset > UINT64_MAX - size || gpuNext > UINT64_MAX - size)
        {
            return U(-22);
        }

        U base = gpuNext;
        U mapped = 0;
        for (; mapped < size; mapped += 4096)
        {
            auto page = gpuDevice.backing(fd, offset + mapped);
            if (!page || !shared.mapBacking(base + mapped, page, unsigned(prot)))
            {
                while (mapped)
                {
                    mapped -= 4096;
                    if (!shared.unmap(base + mapped))
                    {
                        throw std::runtime_error("GPU mapping rollback failed");
                    }
                }
                return U(-12);
            }
        }

        gpuMappings.emplace(base, size);
        gpuNext += size;
        return base;
    }

    U unmapMemory(U address, U length)
    {
        if (!length || length > 0x1000000 || address % 4096)
        {
            return U(-22);
        }

        auto it = gpuMappings.find(address);
        U size = (length + 4095) & ~U(4095);
        if (it == gpuMappings.end() || it->second != size)
        {
            return U(-22);
        }

        while (it->second)
        {
            U page = address + it->second - 4096;
            if (!shared.unmap(page))
            {
                return U(-5);
            }
            it->second -= 4096;
        }

        gpuMappings.erase(it);
        return 0;
    }

    U syscall()
    {
        U nr=reg(UC_ARM64_REG_X8),a=reg(UC_ARM64_REG_X0),b=reg(UC_ARM64_REG_X1),c=reg(UC_ARM64_REG_X2);
        switch(nr)
        {
            case 56:
            {
                U fd=openPath(str(b));
                return fd==U(-1)?U(-2):fd;
            }
            case 57:return closeFd(a)?0:U(-9);
            case 29:return ioctl(a,b,c);
            case 172:case 178:return 1;
            case 222:
                return mapMemory(a, b, c, reg(UC_ARM64_REG_X3),
                                 reg(UC_ARM64_REG_X4), reg(UC_ARM64_REG_X5));
            case 215:
                return unmapMemory(a, b);
            case 93:case 94:uc_emu_stop(u);
            return 0;
            default:std::cerr<<"Unsupported syscall "<<nr<<'\n';
            return U(-38);
        }
    }
    static void interrupt(uc_engine*,uint32_t,void* data)
    {
        auto& h=*static_cast<Hle*>(data);
        try
        {
            U pc=h.reg(UC_ARM64_REG_PC);
            uint32_t ins=0;
            if(pc<4||uc_mem_read(h.u,pc-4,&ins,4)!=UC_ERR_OK||(ins&0xffe0001f)!=0xd4000001)
            {
                std::cerr<<"Unhandled ARM64 exception\n";
                uc_emu_stop(h.u);
                return;
            }
            h.set(UC_ARM64_REG_X0,h.syscall());
        }
        catch(const std::exception& e)
        {
            std::cerr<<e.what()<<'\n';
            uc_emu_stop(h.u);
        }
    }
    static void callback(uc_engine*,U addr,uint32_t,void* data)
    {
        auto& h=*static_cast<Hle*>(data);
        try
        {
            auto it=h.calls.find(addr);
            if(it==h.calls.end())throw std::runtime_error("invalid HLE trampoline");
            h.set(UC_ARM64_REG_X0,h.invoke(it->second));
        }
        catch(const std::exception& e)
        {
            std::cerr<<e.what()<<'\n';
            uc_emu_stop(h.u);
        }
    }
    public: explicit Hle(uc_engine* engine):u(engine), shared(engine)
    {
        ck(uc_mem_map(u,tls,0x10000,UC_PROT_READ|UC_PROT_WRITE));
        set(UC_ARM64_REG_TPIDR_EL0,tls);
        ck(uc_hook_add(u,&intr,UC_HOOK_INTR,reinterpret_cast<void*>(interrupt),this,1,0));
        ck(uc_mem_map(u,heap,0x1000000,UC_PROT_READ|UC_PROT_WRITE));
        ck(uc_mem_map(u,tramp,0x10000,UC_PROT_ALL));
        ck(uc_hook_add(u,&hook,UC_HOOK_CODE,reinterpret_cast<void*>(callback),this,tramp,tramp+0xffff));
    }
    ~Hle()
    {
        if (!shared.clear())
        {
            std::terminate();
        }
        uc_hook_del(u,hook);
        uc_hook_del(u,intr);
    }
    U resolve(const std::string& n)
    {
        static const std::vector<std::string> supported=
        {
            "malloc","calloc","free","strlen","memcpy","memmove","memset","open","open64","close","ioctl","mmap","mmap64","munmap"
        };
        if(std::find(supported.begin(),supported.end(),n)==supported.end())return 0;
        if(symbols.count(n))return symbols[n];
        U p=tramp+4*calls.size();
        uint32_t ret=0xd65f03c0;
        ck(uc_mem_write(u,p,&ret,4));
        calls[p]=n;
        return symbols[n]=p;
    }
};
