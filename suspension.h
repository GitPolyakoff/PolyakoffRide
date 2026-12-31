#pragma once
#include <atomic>
#include <algorithm>
#include <cmath>
#include "signals.h"

namespace ride {
inline bool layout=false;
inline std::atomic<bool> blocked{true};
inline bool matches(uintptr_t base){
    if(!base)return false;
    constexpr BYTE front[]={0xf3,0x0f,0x11,0x81,0xd0,4,0,0};
    constexpr BYTE rear[]={0xf3,0x0f,0x11,0x81,0xd4,4,0,0};
    constexpr BYTE trailer[]={0xf3,0x0f,0x11,0x83,0xd4,4,0,0};
    __try{
        return !memcmp((void*)(base+0x85D3C2),front,8) &&
               !memcmp((void*)(base+0x85D3FD),rear,8) &&
               !memcmp((void*)(base+0x777588),trailer,8);
    }__except(EXCEPTION_EXECUTE_HANDLER){return false;}
}
struct Vehicle {
    uintptr_t type;
    BYTE a[0x1f8-8];
    uintptr_t chassis;
    BYTE b[0x258-0x200];
    volatile BYTE dirty;
    BYTE c[0x4d0-0x259];
    volatile float front,rear;
};
static_assert(offsetof(Vehicle,front)==0x4d0 && offsetof(Vehicle,rear)==0x4d4);
static_assert(offsetof(Vehicle,dirty)==0x258 && offsetof(Vehicle,chassis)==0x1f8);

constexpr int minHeight=20,maxHeight=1000;
struct Axis {
    std::atomic<int> current{0},target{0};
    Vehicle* owner=nullptr;
    uintptr_t chassis=0;
    float original=0,last=0;
    void forget(){
        current=0;target=0;owner=nullptr;chassis=0;original=last=0;
    }
    int step(int direction){
        int pending=target.load();
        int value=pending?pending:current.load();
        if(!value)return 0;
        bool high=value>200 || (value==200 && direction>0);
        int increment=high?25:5;
        int next=std::clamp(value+direction*increment,minHeight,maxHeight);
        if(next==value)return -value;
        return target.compare_exchange_strong(pending,next)?next:0;
    }
    void apply(Vehicle* v,bool back,bool enabled){
        if(!v || !v->chassis){forget();return;}
        if(v!=owner || chassis!=v->chassis){
            forget();owner=v;chassis=v->chassis;
        }
        volatile float& field=back?v->rear:v->front;
        float value=field;
        if(!(value>=minHeight/100.f && value<=maxHeight/100.f)){forget();return;}
        int request=enabled?target.load():0;
        if(!enabled)target=0;
        float next=value;
        if(request){
            if(!original)original=value;
            last=next=request/100.f;
        }else if(original){
            if(value==last)next=original;
            original=last=0;
        }
        if(next!=value){field=next;v->dirty=1;}
        current=int(std::lround(next*100));
    }
};
inline Axis axes[3];
inline void reset(){
    for(auto& axis:axes)axis.target=0;
}
inline void clear(){
    for(auto& axis:axes)axis.forget();
}
inline uintptr_t ptr(uintptr_t address){
    return *reinterpret_cast<const uintptr_t*>(address);
}
inline void frame(uintptr_t base,bool shutdown=false){
    if(!base || !layout)return;
    __try{
        auto manager=ptr(base+park::managerOffset);
        auto controller=manager?ptr(manager+0x31B0):0;
        if(!controller || ptr(controller)!=base+0x22BE5E8){clear();return;}
        auto truck=ptr(controller+0x18);
        if(!truck || ptr(truck)!=base+0x2334908){clear();return;}
        bool enabled=!shutdown && !blocked.load();
        axes[0].apply((Vehicle*)truck,false,enabled);
        axes[1].apply((Vehicle*)truck,true,enabled);
        auto trailer=ptr(truck+0x1580);
        if(trailer && (trailer!=ptr(controller+0xc8) || ptr(trailer)!=base+0x22D6D08))trailer=0;
        axes[2].apply((Vehicle*)trailer,true,enabled);
    }__except(EXCEPTION_EXECUTE_HANDLER){clear();}
}
}
