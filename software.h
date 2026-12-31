#pragma once
#include <algorithm>
#include <vector>
#include <cmath>
#include <windows.h>
#include "imgui.h"


struct Display{
    static constexpr int W=344,H=424,header=26;
    HWND hwnd=nullptr;
    unsigned char* atlas=nullptr;
    int aw=0,ah=0;
    ImGuiContext* gui=nullptr;
    std::vector<unsigned> pixels;
    BITMAPINFO bmp{};
    ULONGLONG prev=0;
    static ImVec2 logical(POINT p,int w,int h){
        return {float(p.x)*W/std::max(1,w),float(p.y)*H/std::max(1,h)};
    }
    bool init(HWND h){
        hwnd=h;
        pixels.resize(W*H);
        auto& b=bmp.bmiHeader;
        b.biSize=sizeof(b);b.biWidth=W;b.biHeight=-H;
        b.biPlanes=1;b.biBitCount=32;b.biCompression=BI_RGB;
        IMGUI_CHECKVERSION();
        gui=ImGui::CreateContext();
        auto& io=ImGui::GetIO();
        io.IniFilename=io.LogFilename=nullptr;
        io.ConfigFlags|=ImGuiConfigFlags_NoMouseCursorChange;
        io.DisplaySize=ImVec2(float(W),float(H));
        io.Fonts->AddFontDefaultBitmap();
        io.Fonts->GetTexDataAsAlpha8(&atlas,&aw,&ah);
        io.Fonts->SetTexID(1);
        auto& s=ImGui::GetStyle();
        s.FontSizeBase=13;s.WindowPadding={0,0};s.FramePadding={7,5};
        s.WindowBorderSize=s.WindowRounding=s.FrameRounding=s.GrabRounding=0;
        s.GrabMinSize=12;
        auto c=s.Colors;
        c[ImGuiCol_WindowBg]={.045f,.048f,.055f,1};
        c[ImGuiCol_Button]=c[ImGuiCol_FrameBg]={.12f,.21f,.34f,1};
        c[ImGuiCol_ButtonHovered]=c[ImGuiCol_FrameBgHovered]={.17f,.31f,.49f,1};
        c[ImGuiCol_ButtonActive]=c[ImGuiCol_FrameBgActive]={.19f,.36f,.56f,1};
        c[ImGuiCol_CheckMark]={.30f,.65f,1,1};
        c[ImGuiCol_SliderGrab]={.21f,.48f,.80f,1};
        c[ImGuiCol_SliderGrabActive]={.25f,.54f,.89f,1};
        return atlas && aw>0 && ah>0;
    }
    void tri(const ImDrawVert& a,const ImDrawVert& b,const ImDrawVert& c,const ImVec4& clip){
        const auto A=a.pos,B=b.pos,C=c.pos;
        float bx=B.x-A.x,by=B.y-A.y,cx=C.x-A.x,cy=C.y-A.y;
        float det=bx*cy-by*cx;
        if(std::abs(det)<.00001f)return;
        int x0=std::max({0,int(clip.x),int(std::min({A.x,B.x,C.x}))});
        int y0=std::max({0,int(clip.y),int(std::min({A.y,B.y,C.y}))});
        int x1=std::min({W,int(clip.z),int(std::ceil(std::max({A.x,B.x,C.x})))});
        int y1=std::min({H,int(clip.w),int(std::ceil(std::max({A.y,B.y,C.y})))});
        const float inv=1.f/det;
        for(int y=y0;y<y1;y++)for(int x=x0;x<x1;x++){
            float dx=x+.5f-A.x,dy=y+.5f-A.y;
            float v=(dx*cy-dy*cx)*inv,w=(dy*bx-dx*by)*inv,u=1-v-w;
            if(u<-.00001f || v<-.00001f || w<-.00001f)continue;
            int tx=std::clamp(int(aw*(a.uv.x*u+b.uv.x*v+c.uv.x*w)),0,aw-1);
            int ty=std::clamp(int(ah*(a.uv.y*u+b.uv.y*v+c.uv.y*w)),0,ah-1);
            auto component=[&](int bit){
                if(a.col==b.col && a.col==c.col)return int((a.col>>bit)&255);
                return std::clamp(int(((a.col>>bit)&255)*u+((b.col>>bit)&255)*v+((c.col>>bit)&255)*w+.5f),0,255);
            };
            int alpha=component(24)*atlas[ty*aw+tx]/255;
            if(!alpha)continue;
            auto& dst=pixels[y*W+x];
            auto mix=[&](int channel){return (component(channel)*alpha+int((dst>>(16-channel))&255)*(255-alpha)+127)/255;};
            dst=(mix(0)<<16)|(mix(8)<<8)|mix(16);
        }
    }
    bool frame(void(*draw)()){
        if(!gui)return false;
        ImGui::SetCurrentContext(gui);
        auto& io=ImGui::GetIO();
        ULONGLONG now=GetTickCount64();
        io.DeltaTime=std::clamp((now-prev)*.001f,.001f,.1f);prev=now;
        RECT rect{};
        if(!GetClientRect(hwnd,&rect))return false;
        if(!rect.right || !rect.bottom)return true;
        POINT p{};
        bool inside=GetCursorPos(&p) && ScreenToClient(hwnd,&p) && PtInRect(&rect,p);
        auto cursor=logical(p,rect.right,rect.bottom);
        bool active=GetForegroundWindow()==hwnd;
        if(active && (inside || GetCapture()==hwnd))io.AddMousePosEvent(cursor.x,cursor.y);
        else io.AddMousePosEvent(-FLT_MAX,-FLT_MAX);
        CURSORINFO ci{sizeof(CURSORINFO)};
        io.MouseDrawCursor=active && inside && GetCursorInfo(&ci) && !(ci.flags&CURSOR_SHOWING);
        ImGui::NewFrame();draw();ImGui::Render();
        const auto data=ImGui::GetDrawData();
        if(!data || !data->Valid || data->TotalVtxCount==0)return false;
        for(const auto list:data->CmdLists){
            for(const auto& cmd:list->CmdBuffer){
                if(cmd.UserCallback)continue;
                auto idx=list->IdxBuffer.Data+cmd.IdxOffset;
                auto v=list->VtxBuffer.Data+cmd.VtxOffset;
                for(unsigned i=0;i+2<cmd.ElemCount;i+=3)
                    tri(v[idx[i]],v[idx[i+1]],v[idx[i+2]],cmd.ClipRect);
            }
        }
        HDC dc=GetDC(hwnd);
        if(!dc)return false;
        SetStretchBltMode(dc,HALFTONE);
        SetBrushOrgEx(dc,0,0,nullptr);
        auto rows=StretchDIBits(dc,0,0,rect.right,rect.bottom,0,0,W,H,pixels.data(),&bmp,DIB_RGB_COLORS,SRCCOPY);
        ReleaseDC(hwnd,dc);
        return (rows!=0 && rows!=GDI_ERROR) || !IsWindowVisible(hwnd);
    }
    ~Display(){if(gui)ImGui::DestroyContext(gui);}
};


