#pragma once
#include <windows.h>
#include <cstdint>
#include <cmath>
#include <cstring>

namespace park {
struct Timer {
    uintptr_t type;
    BYTE pad[0xD0-8];
    float dark,lit;
};
struct Truck {
    uintptr_t type;
    BYTE pad[24];
    Timer* timer;
    BYTE body[0x1BC-0x28];
    volatile BYTE powered;
    BYTE rest[0x24C-0x1BD];
    volatile BYTE flags;
    BYTE tail[15];
    volatile float elapsed;
};
static_assert(offsetof(Truck,elapsed)==0x25C && offsetof(Truck,flags)==0x24C);
static_assert(offsetof(Truck,timer)==0x20);
static_assert(offsetof(Timer,lit)==0xD4);
struct State {
    bool found=false,american=false,strobe=false;
};
constexpr uintptr_t managerOffset=0x3717168;
inline bool compatible(const BYTE* p,const IMAGE_NT_HEADERS64& nt){
    constexpr BYTE reader[]={0xf3,0x0f,0x10,0x80,0xd4,0,0,0};
    return nt.Signature==IMAGE_NT_SIGNATURE && nt.FileHeader.Machine==IMAGE_FILE_MACHINE_AMD64 &&
           nt.OptionalHeader.Magic==IMAGE_NT_OPTIONAL_HDR64_MAGIC &&
           nt.OptionalHeader.SizeOfImage>=managerOffset+sizeof(uintptr_t) &&
           !memcmp(p+0x961163,reader,sizeof(reader));
}
inline uintptr_t game(){
    wchar_t file[1024]{};
    if(!GetModuleFileNameW(nullptr,file,1024))return 0;
    auto leaf=wcsrchr(file,L'\\');
    if(!leaf || _wcsicmp(leaf+1,L"eurotrucks2.exe"))return 0;
    auto p=(const BYTE*)GetModuleHandleW(nullptr);
    if(!p)return 0;
    __try{
        auto dos=reinterpret_cast<const IMAGE_DOS_HEADER*>(p);
        if(dos->e_magic!=IMAGE_DOS_SIGNATURE || dos->e_lfanew<=0)return 0;
        auto nt=reinterpret_cast<const IMAGE_NT_HEADERS64*>(p+dos->e_lfanew);
        if(!compatible(p,*nt))return 0;
    }__except(EXCEPTION_EXECUTE_HANDLER){return 0;}
    return uintptr_t(p);
}
constexpr int minimumMs=100,maximumMs=1000,defaultMs=500;
enum Option:unsigned { Freeze=1,Strobe=2 };
struct Session {
    Truck* owner=nullptr;
    BYTE original=0,last=0;
    ULONGLONG start=0;
    void release(){
        if(owner && (owner->flags&28)==last)
            owner->flags=BYTE((owner->flags&~28)|original);
        *this={};
    }
};
inline Session session;
inline State run(Truck* truck,uintptr_t base,unsigned options,ULONGLONG now,int interval=defaultMs){
    if(!truck || !base || truck->type!=base+0x22BE5E8 || !truck->timer ||
       truck->timer->type!=base+0x22AD618){session={};return {};}
    if(session.owner!=truck)session={};
    auto t=truck->timer;
    bool valid=t->lit>0 && t->lit<=10 && t->dark>=0 && t->dark<=10;
    bool flash=(options&Strobe) && truck->powered && valid;
    if(flash){
        BYTE flags=truck->flags;
        if(!session.owner || (flags&28)!=session.last){
            session={truck,BYTE(flags&28),0,now};
        }
        if(interval<minimumMs)interval=minimumMs;
        if(interval>maximumMs)interval=maximumMs;
        if(!session.last)session.last=4;
        auto steps=(now-session.start)/interval;
        if(steps%2)session.last=session.last==4?8:4;
        session.start+=steps*interval;
        if((flags&28)!=session.last)truck->flags=BYTE((flags&~28)|session.last);
    }else if(session.owner)session.release();
    bool hazard=(truck->flags&16)!=0;
    bool hold=(options&Freeze) && hazard && valid;
    if(hold || flash)truck->elapsed=0.f;
    return {true,hold,flash};
}
inline State frame(uintptr_t base,unsigned options,int interval=defaultMs){
    if(!base)return {};
    __try{
        auto manager=*(uintptr_t*)(base+managerOffset);
        if(!manager){session={};return {};}
        return run(*(Truck**)(manager+0x31B0),base,options,GetTickCount64(),interval);
    }__except(EXCEPTION_EXECUTE_HANDLER){session={};return {};}
}
}
