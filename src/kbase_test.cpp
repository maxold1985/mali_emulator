#include "kbase.hpp"
#include <iostream>
int main()
{
    mali::Memory m;
    auto p=m.allocate(1,4,2,7);
    unsigned char a=42,b=0;
    if(!p||m.query(1,p,1)!=2||m.query(1,p,2)!=4||m.query(2,p,1)||!m.transfer(1,p,&a,1,true)||!m.transfer(1,p,&b,1,false)||b!=42||m.transfer(1,p+8192,&b,1,false)||m.release(2,p))return 1;
    m.close(1);
    if(m.query(1,p,1)||m.allocate(1,0,0,0))return 2;
    auto r=mali::Request::decode(0xc0048000);
    if(r.type!=128||r.nr!=0||r.size!=4||r.dir!=3)return 3;
    std::cout<<"KBase internal memory tests passed\n";
}
