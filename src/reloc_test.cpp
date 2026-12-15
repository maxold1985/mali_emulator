#include "reloc.hpp"
#include <cassert>
int main()
{
    std::map<U,U> m
    {
        {
            0x1100,0x400
        },
        {
            0x1108,1027
        },
        {
            0x1110,0x55
        },
        {
            0x1200,0x300
        },
        {
            0x1208,3
        },
        {
            0x1300,7
        },
        {
            0x1308,9
        }
    };
    std::map<U,U>d
    {
        {
            7,0x100
        },
        {
            8,24
        },
        {
            36,0x200
        },
        {
            35,16
        }
    };
    relocate(0x1000,d,[&](U p,unsigned)
    {
        return m[p];
    }
    ,[&](U p,U v)
    {
        m[p]=v;
    });
    if(m[0x1400]!=0x1055||m[0x1300]!=0x1007||m[0x1308]!=0x1009)return 1;
}
