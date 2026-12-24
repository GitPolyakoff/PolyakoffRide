#include <windows.h>
#include <process.h>

#include <atomic>
#include <cstdio>
#include <scssdk_telemetry.h>
#include "signals.h"
#include "software.h"

namespace {
constexpr wchar_t windowClass[]=L"PolyakoffPark_Main";
HANDLE stopEvent,uiThread;
std::atomic<unsigned> options{park::Freeze};
std::atomic<int> intervalMs{park::defaultMs};
std::atomic<bool> visible{false},paused{true};
std::atomic<unsigned> status{0};
uintptr_t base=0;
scs_log_t logger=nullptr;
void report(park::State state){
    unsigned bits=unsigned(state.found) | (state.american<<1) | (state.strobe<<2);
    unsigned changed=status.exchange(bits)^bits;
    if(!logger)return;
    if(changed&2)logger(SCS_LOG_TYPE_message,state.american?
        "[PolyakoffPark] American parking ON":"[PolyakoffPark] American parking OFF");
    if(changed&4)logger(SCS_LOG_TYPE_message,state.strobe?
        "[PolyakoffPark] Indicator strobe ON":"[PolyakoffPark] Indicator strobe OFF");
}
SCSAPI_VOID tick(scs_event_t event,const void*,scs_context_t){
    if(event==SCS_TELEMETRY_EVENT_paused){paused=true;park::frame(base,0);return;}
    if(event==SCS_TELEMETRY_EVENT_started){paused=false;return;}
    if(!paused)report(park::frame(base,options.load(),intervalMs.load()));
}
void panel(){
    using namespace ImGui;
    SetNextWindowPos({0,0});SetNextWindowSize(GetIO().DisplaySize);
    Begin("PolyakoffPark",nullptr,ImGuiWindowFlags_NoDecoration|ImGuiWindowFlags_NoSavedSettings|ImGuiWindowFlags_NoScrollWithMouse);
    auto draw=GetWindowDrawList();
    unsigned flags=status;
    draw->AddRectFilled({0,0},{344,Display::header},IM_COL32(41,72,117,255));
    draw->AddTriangleFilled({10,10},{20,10},{15,16},IM_COL32_WHITE);
    draw->AddText({28,6},IM_COL32_WHITE,"POLYAKOFF PARK");
    const char* state=!base?"LAYOUT":paused?"PAUSED":flags&1?"LIVE":"WAIT";
    draw->AddText({332-CalcTextSize(state).x,6},IM_COL32_WHITE,state);
    auto toggle=[](const char* label,park::Option effect){
        bool enabled=options.load()==effect;
        if(ImGui::Checkbox(label,&enabled))options=enabled?unsigned(effect):0u;
    };
    SetCursorPos({14,40});
    BeginDisabled(!base);
    toggle("American parking",park::Freeze);
    SetCursorPos({14,73});
    toggle("Indicator strobe",park::Strobe);
    SetCursorPos({14,108});
    TextUnformatted("Switch interval");
    int ms=intervalMs.load();
    SetCursorPos({14,128});
    SetNextItemWidth(316);
    if(SliderInt("##interval",&ms,park::minimumMs,park::maximumMs,"",
                 ImGuiSliderFlags_AlwaysClamp|ImGuiSliderFlags_NoInput))intervalMs=ms;
    char value[24];
    sprintf_s(value,"%d ms",ms);
    draw->AddText({330-CalcTextSize(value).x,108},IM_COL32_WHITE,value);
    EndDisabled();
    draw->AddText({14,156},IM_COL32(178,199,225,255),"Fast");
    draw->AddText({302,156},IM_COL32(178,199,225,255),"Slow");
    draw->AddLine({14,179},{330,179},IM_COL32(67,74,85,255));
    SetCursorPos({14,191});
    if(Button("Stock",{153,26}))options=0;
    SameLine(177);
    if(Button("Hide",{153,26}))visible=false;
    draw->AddRectFilled({14,229},{330,250},IM_COL32(31,54,85,255));
    draw->AddText({21,233},IM_COL32_WHITE,!base?"Game layout mismatch":"Ctrl + Shift + F9   Toggle panel");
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
    HWND h=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_LAYERED,windowClass,L"PolyakoffPark",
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
                if(down && !held)visible=!visible;
                held=down;
                if(focused && visible && key(VK_ESCAPE))visible=false;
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
    park::frame(base,0);park::session={};
    logger=nullptr;status=0;base=0;paused=true;
}
SCSAPI_RESULT scs_telemetry_init(scs_u32_t version,const scs_telemetry_init_params_t* params){
    if(version!=SCS_TELEMETRY_VERSION_CURRENT)return SCS_RESULT_unsupported;
    if(!params || stopEvent)return SCS_RESULT_invalid_parameter;
    auto p=static_cast<const scs_telemetry_init_params_v101_t*>(params);
    if(!p->register_for_event || !p->unregister_from_event)return SCS_RESULT_invalid_parameter;
    base=p->common.game_id && !strcmp(p->common.game_id,"eut2")?park::game():0;
    logger=p->common.log;
    options=park::Freeze;intervalMs=park::defaultMs;park::session={};paused=true;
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
    if(logger)logger(base?SCS_LOG_TYPE_message:SCS_LOG_TYPE_warning,base?
        "[PolyakoffPark] 1.0.0 | Ctrl+Shift+F9":"[PolyakoffPark] Game layout mismatch, lights disabled");
    return SCS_RESULT_ok;
}


