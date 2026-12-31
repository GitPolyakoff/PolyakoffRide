#include <windows.h>
#include <process.h>

#include <atomic>
#include <cstdio>
#include <mutex>
#include <vector>
#include <string>
#include <scssdk_telemetry.h>
#include "signals.h"
#include "software.h"
#include "suspension.h"

namespace {
constexpr wchar_t windowClass[]=L"PolyakoffRide_Main";
HANDLE stopEvent,uiThread;
std::atomic<unsigned> options{0};
std::atomic<int> intervalMs{park::defaultMs};
std::atomic<bool> visible{false},paused{true};
std::atomic<unsigned> status{0};
uintptr_t base=0;
scs_log_t logger=nullptr;
std::mutex logMutex;
std::vector<std::string> pendingLogs;
template<class... Args>
void menuLog(const char* format,Args... args){
    char line[160];
    sprintf_s(line,format,args...);
    std::lock_guard<std::mutex> guard(logMutex);
    pendingLogs.emplace_back(std::string("[PolyakoffRide] ")+line);
}
void flushLogs(){
    std::vector<std::string> lines;
    {
        std::lock_guard<std::mutex> guard(logMutex);
        lines.swap(pendingLogs);
    }
    if(logger)for(const auto& line:lines)logger(SCS_LOG_TYPE_message,line.c_str());
}
void adjustHeight(ride::Axis& axis,const char* label,int direction){
    int result=axis.step(direction);
    if(!result)menuLog("%s unavailable",label);
    else if(result<0)menuLog("%s at %s (%.2fx)",label,direction>0?"maximum":"minimum",-result*.01);
    else menuLog("%s %s to %.2fx",label,direction>0?"up":"down",result*.01);
}
void report(park::State state){
    unsigned bits=unsigned(state.found) | (state.american<<1) | (state.strobe<<2);
    unsigned changed=status.exchange(bits)^bits;
    if(!logger)return;
    if(changed&2)logger(SCS_LOG_TYPE_message,state.american?
        "[PolyakoffRide] Hazard hold active":"[PolyakoffRide] Hazard hold released");
    if(changed&4)logger(SCS_LOG_TYPE_message,state.strobe?
        "[PolyakoffRide] Strobe active":"[PolyakoffRide] Strobe stopped");
}
SCSAPI_VOID network(scs_string_t,scs_u32_t,const scs_value_t* value,scs_context_t){
    bool lock=!value || value->type!=SCS_VALUE_TYPE_s32 || value->value_s32.value!=0;
    ride::blocked=lock;
    if(lock)ride::reset();
}
SCSAPI_VOID tick(scs_event_t event,const void*,scs_context_t){
    flushLogs();
    if(event==SCS_TELEMETRY_EVENT_paused){paused=true;park::frame(base,0);return;}
    if(event==SCS_TELEMETRY_EVENT_started){paused=false;return;}
    if(!paused){
        report(park::frame(base,options.load(),intervalMs.load()));
        ride::frame(base);
    }
}
void panel(){
    using namespace ImGui;
    SetNextWindowPos({0,0});SetNextWindowSize(GetIO().DisplaySize);
    Begin("PolyakoffRide",nullptr,ImGuiWindowFlags_NoDecoration|ImGuiWindowFlags_NoSavedSettings|ImGuiWindowFlags_NoScrollWithMouse);
    auto draw=GetWindowDrawList();
    unsigned flags=status;
    draw->AddRectFilled({0,0},{344,Display::header},IM_COL32(41,72,117,255));
    draw->AddTriangleFilled({10,10},{20,10},{15,16},IM_COL32_WHITE);
    draw->AddText({28,6},IM_COL32_WHITE,"POLYAKOFF RIDE");
    const char* state=!base?"LAYOUT":paused?"PAUSED":flags&1?"LIVE":"WAIT";
    draw->AddText({332-CalcTextSize(state).x,6},IM_COL32_WHITE,state);
    auto toggle=[](const char* label,park::Option effect){
        bool enabled=options.load()==effect;
        if(ImGui::Checkbox(label,&enabled)){
            options=enabled?unsigned(effect):0u;
            menuLog("%s %s",label,enabled?"ON":"OFF");
        }
    };
    float y=35;
    auto section=[&](const char* title){
        SetCursorPos({0,y});
        PushStyleColor(ImGuiCol_Header,IM_COL32(32,54,84,255));
        PushStyleVar(ImGuiStyleVar_FramePadding,{9,5});
        PushStyleVar(ImGuiStyleVar_WindowPadding,{0,0});
        bool open=CollapsingHeader(title,ImGuiTreeNodeFlags_DefaultOpen);
        if(IsItemToggledOpen())menuLog("%s %s",title,open?"expanded":"collapsed");
        PopStyleVar(2);PopStyleColor();
        y+=31;
        return open;
    };
    if(section("Indicators & hazards")){
        BeginDisabled(!base);
        SetCursorPos({16,y});toggle("American parking",park::Freeze);
        SetCursorPos({16,y+29});toggle("Indicator strobe",park::Strobe);
        int ms=intervalMs.load();
        SetCursorPos({16,y+60});TextUnformatted("Switch interval");
        char value[24];sprintf_s(value,"%d ms",ms);
        draw->AddText({328-CalcTextSize(value).x,y+60},IM_COL32_WHITE,value);
        SetCursorPos({16,y+80});SetNextItemWidth(312);
        if(SliderInt("##interval",&ms,park::minimumMs,park::maximumMs,"",
                     ImGuiSliderFlags_AlwaysClamp|ImGuiSliderFlags_NoInput))intervalMs=ms;
        if(IsItemDeactivated())menuLog("Switch interval %d ms",ms);
        EndDisabled();
        y+=110;
    }
    if(section("Suspension")){
        bool allowed=ride::layout && !ride::blocked;
        SetCursorPos({16,y+5});
        TextDisabled("Height   %.2fx - %.2fx",ride::minHeight*.01,ride::maxHeight*.01);
        SetCursorPos({217,y});
        if(Button("Reset height",{111,23})){ride::reset();menuLog("Reset height");}
        y+=31;
        const char* labels[]={"Front suspension","Rear suspension","Trailer suspension"};
        for(int i=0;i<3;i++){
            PushID(i);
            auto& axis=ride::axes[i];
            int current=axis.current.load(),target=axis.target.load();
            BeginDisabled(!allowed || !current);
            SetCursorPos({16,y+5});TextUnformatted(labels[i]);
            SetCursorPos({193,y+5});
            if(target)TextColored({.36f,.75f,1,1},"%.2fx",target*.01);
            else if(current)Text("%.2fx",current*.01);
            else TextDisabled("--");
            PushStyleVar(ImGuiStyleVar_FramePadding,{6,6});
            PushItemFlag(ImGuiItemFlags_ButtonRepeat,true);
            SetCursorPos({267,y});
            if(ArrowButton("up",ImGuiDir_Up))adjustHeight(axis,labels[i],1);
            SetCursorPos({303,y});
            if(ArrowButton("down",ImGuiDir_Down))adjustHeight(axis,labels[i],-1);
            PopItemFlag();PopStyleVar();
            EndDisabled();PopID();y+=30;
        }
        SetCursorPos({16,y+2});
        TextDisabled("%s",!ride::layout?"Suspension layout mismatch":!allowed?"Suspension unavailable":
            !ride::axes[0].current?"Waiting for truck":
            !ride::axes[2].current?"No supported trailer attached":"Hold arrows to adjust  /  1.00x stock");
    }

    SetCursorPos({14,355});
    if(Button("Stock",{153,26})){options=0;ride::reset();menuLog("Stock settings selected");}
    SameLine(177);
    if(Button("Hide",{153,26})){visible=false;menuLog("Hide menu");}
    draw->AddRectFilled({14,393},{330,414},IM_COL32(31,54,85,255));
    draw->AddText({21,397},IM_COL32_WHITE,!base?"Game layout mismatch":"Ctrl + Shift + F9   Toggle panel");
    End();
}

LRESULT CALLBACK procedure(HWND h,UINT msg,WPARAM w,LPARAM l){
    if(msg==WM_NCHITTEST){
        POINT pt{(short)LOWORD(l),(short)HIWORD(l)};
        if(ScreenToClient(h,&pt) && pt.y>=0 && pt.y<Display::header)return HTCAPTION;
    }
    if(msg==WM_NCLBUTTONDBLCLK)return 0;
    if(msg==WM_SETCURSOR && LOWORD(l)==HTCLIENT){SetCursor(LoadCursor(nullptr,IDC_ARROW));return TRUE;}
    if(ImGui::GetCurrentContext()){
        auto& io=ImGui::GetIO();
        if(msg==WM_LBUTTONDOWN || msg==WM_LBUTTONUP){
            RECT r{};GetClientRect(h,&r);
            POINT p{(short)LOWORD(l),(short)HIWORD(l)};
            auto q=Display::logical(p,r.right,r.bottom);
            io.AddMousePosEvent(q.x,q.y);
            io.AddMouseButtonEvent(0,msg==WM_LBUTTONDOWN);
            if(msg==WM_LBUTTONDOWN)SetCapture(h);
            else if(GetCapture()==h)ReleaseCapture();
            return 0;
        }
        if(msg==WM_CAPTURECHANGED || msg==WM_KILLFOCUS)io.AddMouseButtonEvent(0,false);
    }
    if(msg==WM_CLOSE){visible=false;return 0;}
    if(msg==WM_ERASEBKGND)return 1;
    return DefWindowProcW(h,msg,w,l);
}
unsigned __stdcall ui(void*){
    HMODULE module=nullptr;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                       reinterpret_cast<LPCWSTR>(&ui),&module);
    WNDCLASSW cls{};cls.hInstance=module;cls.lpfnWndProc=procedure;cls.lpszClassName=windowClass;
    cls.hCursor=LoadCursor(nullptr,IDC_ARROW);
    if(!RegisterClassW(&cls)){return 1;}
    HWND h=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_LAYERED,windowClass,L"PolyakoffRide",
                           WS_POPUP,0,0,Display::W,Display::H,nullptr,nullptr,module,nullptr);
    if(h)SetLayeredWindowAttributes(h,0,224,LWA_ALPHA);
    if(h)try{
        Display display;
        bool held=true,shown=false;
        bool placed=false;
        HWND owner=nullptr;
        auto hide=[&](){
            bool returnFocus=GetForegroundWindow()==h && IsWindow(owner);
            if(GetCapture()==h)ReleaseCapture();
            if(returnFocus)SetForegroundWindow(owner);
            ShowWindow(h,SW_HIDE);
            shown=false;visible=false;
            
        };
        visible=false;
        if(!display.init(h) || !display.frame(panel))visible=false;
        else{
            
            while(WaitForSingleObject(stopEvent,visible?33:22)==WAIT_TIMEOUT){
                MSG msg;
                while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)){
                    TranslateMessage(&msg);DispatchMessageW(&msg);
                }
                HWND game=GetForegroundWindow();DWORD pid=0;
                bool focused=game && GetWindowThreadProcessId(game,&pid) &&
                             pid==GetCurrentProcessId() && !IsIconic(game);
                auto key=[](int k){return (GetAsyncKeyState(k)&0x8000)!=0;};
                bool mod=focused && key(VK_CONTROL) && key(VK_SHIFT);
                bool down=mod && key(VK_F9);
                if(down && !held){visible=!visible;menuLog(visible?"Menu opened":"Menu closed");}
                held=down;
                if(focused && visible && key(VK_ESCAPE)){visible=false;menuLog("Menu closed");}
                if(!visible || !focused){
                    if(shown)hide();
                    continue;
                }
                if(!shown){
                    owner=game;
                    POINT pos{24,52};
                    if(!ClientToScreen(owner,&pos))continue;
                    
                    if(!SetWindowPos(h,HWND_TOPMOST,pos.x,pos.y,0,0,(placed?SWP_NOMOVE:0)|SWP_NOSIZE|SWP_SHOWWINDOW)){
                        visible=false;continue;
                    }
                    placed=true;
                    SetForegroundWindow(h);SetFocus(h);
                    if(GetForegroundWindow()==h){
                        RECT r{};GetClientRect(h,&r);
                        POINT middle{r.right/2,r.bottom/2};
                        ClientToScreen(h,&middle);
                        SetCursorPos(middle.x,middle.y);
                        SetCursor(LoadCursor(nullptr,IDC_ARROW));
                        
                    }
                }
                if(!display.frame(panel)){
                    hide();continue;
                }
                shown=true;
            }
        }
    }catch(...){}
    if(h)DestroyWindow(h);
    UnregisterClassW(windowClass,module);
    return 0;
}
}
SCSAPI_VOID scs_telemetry_shutdown(){
    if(stopEvent)SetEvent(stopEvent);
    if(uiThread){WaitForSingleObject(uiThread,INFINITE);CloseHandle(uiThread);}
    if(stopEvent)CloseHandle(stopEvent);
    stopEvent=uiThread=nullptr;
    ride::frame(base,true);ride::clear();ride::layout=false;ride::blocked=true;
    park::frame(base,0);park::session={};
    flushLogs();
    logger=nullptr;status=0;base=0;paused=true;
}
SCSAPI_RESULT scs_telemetry_init(scs_u32_t version,const scs_telemetry_init_params_t* params){
    if(version!=SCS_TELEMETRY_VERSION_CURRENT)return SCS_RESULT_unsupported;
    if(!params || stopEvent)return SCS_RESULT_invalid_parameter;
    auto p=static_cast<const scs_telemetry_init_params_v101_t*>(params);
    if(!p->register_for_event || !p->unregister_from_event)return SCS_RESULT_invalid_parameter;
    base=p->common.game_id && !strcmp(p->common.game_id,"eut2")?park::game():0;
    logger=p->common.log;
    ride::layout=ride::matches(base);
    options=0;intervalMs=park::defaultMs;park::session={};paused=true;
    stopEvent=CreateEventW(nullptr,TRUE,FALSE,nullptr);
    if(stopEvent)uiThread=(HANDLE)_beginthreadex(nullptr,0,ui,nullptr,0,nullptr);
    if(!uiThread){scs_telemetry_shutdown();return SCS_RESULT_generic_error;}
    scs_event_t ids[]={SCS_TELEMETRY_EVENT_started,SCS_TELEMETRY_EVENT_paused,SCS_TELEMETRY_EVENT_frame_start,SCS_TELEMETRY_EVENT_frame_end};
    for(int i=0;i<4;i++){
        auto rc=p->register_for_event(ids[i],tick,nullptr);
        if(rc!=SCS_RESULT_ok){
            while(i>0)p->unregister_from_event(ids[--i]);
            scs_telemetry_shutdown();return rc;
        }
    }
    if(ride::layout && p->register_for_channel){
        const auto result=p->register_for_channel("multiplayer.time.offset",SCS_U32_NIL,
            SCS_VALUE_TYPE_s32,SCS_TELEMETRY_CHANNEL_FLAG_each_frame,network,nullptr);
        if(logger)logger(SCS_LOG_TYPE_message,result==SCS_RESULT_ok?
            "[PolyakoffRide] Suspension layout OK":"[PolyakoffRide] Suspension unavailable");
    }
    if(logger)logger(base?SCS_LOG_TYPE_message:SCS_LOG_TYPE_warning,base?
        "[PolyakoffRide] 1.1.0 | Ctrl+Shift+F9":"[PolyakoffRide] Game layout mismatch, lights disabled");
    return SCS_RESULT_ok;
}


