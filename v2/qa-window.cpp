#include "model.hpp"
#include <cstdio>
// The test desktop cannot be the user's input desktop. Stand in only for
// foreground selection; real window, handle checks, PrintWindow and JPEG.
static HWND selected;
static HWND WINAPI testFocus(){return selected;}
#define GetForegroundWindow testFocus
#include "vision.hpp"
#undef GetForegroundWindow

static LRESULT CALLBACK paint(HWND hwnd,UINT msg,WPARAM w,LPARAM l){
    if(msg==WM_PRINT || msg==WM_PRINTCLIENT || msg==WM_PAINT){
        PAINTSTRUCT paint{};
        auto dc=msg==WM_PAINT ? BeginPaint(hwnd,&paint):(HDC)w;
        RECT rc{0,0,1360,800};
        FillRect(dc,&rc,(HBRUSH)GetStockObject(WHITE_BRUSH));
        rc.right=680;
        FillRect(dc,&rc,(HBRUSH)GetStockObject(BLACK_BRUSH));
        if(msg==WM_PAINT)EndPaint(hwnd,&paint);
        return 0;
    }
    return DefWindowProcW(hwnd,msg,w,l);
}
static int run(){
    WNDCLASSW wc{}; wc.lpfnWndProc=paint; wc.lpszClassName=L"B2TTestCapture";
    wc.hInstance=GetModuleHandleW(nullptr);
    if(!RegisterClassW(&wc))return 2;
    HWND demo=CreateWindowExW(WS_EX_TOOLWINDOW,wc.lpszClassName,L"Back2Time demo",WS_POPUP,
                              20,20,1360,800,nullptr,nullptr,wc.hInstance,nullptr);
    if(!demo)return 3;
    ShowWindow(demo,SW_SHOWNOACTIVATE);
    UpdateWindow(demo);
    GdiFlush();
    bt::Window w{GetCurrentProcessId(),demo,"qa-window.exe","Back2Time demo",true};
    if(!bt::picture(w).isEmpty())return 4;
    selected=demo;
    auto blob=bt::picture(w);
    QImage result=QImage::fromData(blob,"JPEG");
    if(result.isNull()||result.width()!=1024||result.height()>768||
       result.pixelColor(40,40).red()>20||result.pixelColor(900,40).red()<235)return 5;
    printf("PASS  Win32 PrintWindow + JPEG %d x %d with test focus on private desktop\n",result.width(),result.height());
    w.pid++;
    if(!bt::picture(w).isEmpty())return 6;
    w.pid--;
    SetWindowTextW(demo,L"Different page");
    if(!bt::picture(w).isEmpty())return 8;
    DestroyWindow(demo);
    if(!bt::picture(w).isEmpty())return 7;
    puts("PASS  unselected, PID mismatch, changed title and destroyed windows rejected");
    return 0;
}
int main(int argc,char **argv){
    QCoreApplication app(argc,argv);
    auto result=std::async(std::launch::async,[] {
        wchar_t name[64];
        swprintf(name,64,L"B2T-Window-Test-%lu",GetCurrentProcessId());
        HDESK orig=GetThreadDesktop(GetCurrentThreadId());
        HDESK desk=CreateDesktopW(name,nullptr,nullptr,0,GENERIC_ALL,nullptr);
        if(!desk || !SetThreadDesktop(desk))return 1;
        int code=run();
        SetThreadDesktop(orig);CloseDesktop(desk);
        return code;
    });
    return result.get();
}
