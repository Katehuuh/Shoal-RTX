#pragma once
#include <Windows.h>
#include <atomic>
#include <thread>
#include <cmath>

namespace shoal {
// The first OptiX compilation can take several seconds on a cold machine.
// Keep a small, responsive native window while the main thread builds the
// shader pipeline, the acceleration structures and the 3D assets.
class Startup {
    std::atomic<int> stage{0};
    std::atomic<bool> stop{false},aborted{false};
    std::thread thread;
    HINSTANCE module;
    RECT work;
    static constexpr int width=572,height=242;
    void paint(HWND wnd){
        constexpr COLORREF bg=RGB(9,24,29),accent=RGB(139,233,206);
        PAINTSTRUCT ps;
        HDC screen=BeginPaint(wnd,&ps),dc=CreateCompatibleDC(screen);
        HBITMAP buffer=CreateCompatibleBitmap(screen,width,height);
        HGDIOBJ original=SelectObject(dc,buffer);
        SetBkMode(dc,TRANSPARENT);
        auto box=[&](int x,int y,int w,int h,COLORREF color){
            RECT rc{x,y,x+w,y+h};
            SetDCBrushColor(dc,color);
            FillRect(dc,&rc,(HBRUSH)GetStockObject(DC_BRUSH));
        };
        auto label=[&](int x,int y,const wchar_t* text,LPCWSTR face,int px,int weight,COLORREF ink){
            HFONT font=CreateFontW(-px,0,0,0,weight,FALSE,FALSE,0,DEFAULT_CHARSET,OUT_TT_PRECIS,
                                   CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,face);
            auto before=SelectObject(dc,font);
            SetTextColor(dc,ink);TextOutW(dc,x,y,text,lstrlenW(text));
            SelectObject(dc,before);DeleteObject(font);
        };
        box(0,0,width,height,bg);
        float t=GetTickCount64()%3600000*.0007f;
        for(int row=0;row<17;row++){
            float intensity=.12f+.88f*row/16.f;
            HPEN pen=CreatePen(PS_SOLID,1,RGB(14+int(35*intensity),42+int(65*intensity),49+int(57*intensity)));
            auto old=SelectObject(dc,pen);
            for(int j=0;j<=width;j++){
                float s=j/float(width),u=s*7.9f;
                float h=12.f*sinf(u+t+row*.16f)+8.4f*cosf(1.71f*u-.74f*t+row*.201f);
                int y=int(163.8f-row*2.83f-(63.f+h)*s*s+4.f*cosf(t+u*1.14f+row*.281f));
                if(!j)MoveToEx(dc,j,y,nullptr);else LineTo(dc,j,y);
            }
            SelectObject(dc,old);DeleteObject(pen);
        }
        label(31,20,L"S H O A L",L"Segoe UI",34,FW_BOLD,RGB(243,248,247));
        label(33,67,L"RAY-TRACED PHYSICS",L"Consolas",14,FW_NORMAL,accent);
        const wchar_t* labels[]={L"Starting Direct3D and OptiX",L"Building the coast and courtyard",
            L"Preparing mechanisms and vegetation",L"Loading materials and tracing geometry",L"Opening the scene"};
        int n=std::clamp(stage.load(),0,4);
        label(33,183,labels[n],L"Segoe UI",15,FW_NORMAL,RGB(213,226,228));
        wchar_t count[20];swprintf_s(count,L"0%d / 05",n+1);
        label(477,184,count,L"Consolas",14,FW_NORMAL,accent);
        box(34,215,504,2,RGB(42,65,68));
        box(34,215,(n+1)*100+4,2,accent);
        BitBlt(screen,0,0,width,height,dc,0,0,SRCCOPY);
        SelectObject(dc,original);DeleteObject(buffer);DeleteDC(dc);EndPaint(wnd,&ps);
    }
    static LRESULT CALLBACK window(HWND wnd,UINT msg,WPARAM wp,LPARAM lp){
        if(msg==WM_NCCREATE){
            auto info=reinterpret_cast<CREATESTRUCTW*>(lp);
            SetWindowLongPtrW(wnd,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(info->lpCreateParams));
        }
        auto self=reinterpret_cast<Startup*>(GetWindowLongPtrW(wnd,GWLP_USERDATA));
        if(self){
            if(msg==WM_TIMER){
                if(self->stop.load())DestroyWindow(wnd);
                else InvalidateRect(wnd,nullptr,FALSE);
                return 0;
            }
            if(msg==WM_PAINT){self->paint(wnd);return 0;}
            if(msg==WM_ERASEBKGND)return 1;
            if(msg==WM_CLOSE||(msg==WM_KEYDOWN&&wp==VK_ESCAPE)){
                self->aborted=true;DestroyWindow(wnd);return 0;
            }
            if(msg==WM_NCHITTEST)return HTCAPTION;
            if(msg==WM_DESTROY){PostQuitMessage(0);return 0;}
        }
        return DefWindowProcW(wnd,msg,wp,lp);
    }
    void run(){
        WNDCLASSEXW wc{sizeof wc};
        wc.hInstance=module;wc.hCursor=LoadCursor(nullptr,IDC_ARROW);
        wc.lpfnWndProc=window;wc.lpszClassName=L"ShoalStartup";
        if(!RegisterClassExW(&wc))return;
        HWND h=CreateWindowExW(WS_EX_APPWINDOW,wc.lpszClassName,L"Shoal",WS_POPUP,
            (work.left+work.right-width)/2,(work.top+work.bottom-height)/2,
            width,height,nullptr,nullptr,module,this);
        if(h){
            if(!SetTimer(h,1,40,nullptr)){DestroyWindow(h);return;}
            ShowWindow(h,SW_SHOWNORMAL);UpdateWindow(h);
            MSG message;
            while(GetMessageW(&message,nullptr,0,0)>0){
                TranslateMessage(&message);
                DispatchMessageW(&message);
            }
        }
        UnregisterClassW(wc.lpszClassName,module);
    }
public:
    Startup(HINSTANCE app,RECT area,bool enabled):module(app),work(area){
        STARTUPINFOW si{};si.cb=sizeof si;GetStartupInfoW(&si);
        if(enabled&&(!(si.dwFlags&STARTF_USESHOWWINDOW)||si.wShowWindow!=SW_HIDE))
            thread=std::thread([this]{run();});
    }
    void progress(int value){stage=value;}
    bool canceled()const{return aborted.load();}
    void finish(){stop=true;if(thread.joinable())thread.join();}
    ~Startup(){finish();}
};
}
