// Starts the portable test OBS on a separate, non-interactive desktop.
#include <windows.h>
#include <stdio.h>
int main(void)
{
    if (GetFileAttributesW(L"qa-portable-only")==INVALID_FILE_ATTRIBUTES ||
        GetFileAttributesW(L"qa-notice-only")==INVALID_FILE_ATTRIBUTES) return 1;
    wchar_t desk[100];
    swprintf(desk,100,L"Back2Time-Notice-%lu",GetCurrentProcessId());
    HDESK original=GetThreadDesktop(GetCurrentThreadId());
    HDESK desktop=CreateDesktopW(desk,NULL,NULL,0,GENERIC_ALL,NULL);
    if (!desktop || !SetThreadDesktop(desktop)) return 2;
    HWND target=CreateWindowExW(WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW,L"STATIC",L"BK2T game fixture",
        WS_POPUP,50,60,861,452,NULL,NULL,GetModuleHandleW(NULL),NULL);
    if(!target)return 3;
    ShowWindow(target,SW_SHOWNOACTIVATE);
    STARTUPINFOW si={.cb=sizeof(si),.lpDesktop=desk};
    PROCESS_INFORMATION pi;
    wchar_t cmd[]=L"obs64.exe --portable --multi --disable-updater --minimize-to-tray --disable-shutdown-check --disable-missing-files-check";
    if(!CreateProcessW(L".\\obs64.exe",cmd,NULL,NULL,FALSE,0,NULL,NULL,&si,&pi))return 4;
    ULONGLONG limit=GetTickCount64()+27000;
    while (WaitForSingleObject(pi.hProcess,15)==WAIT_TIMEOUT){
        MSG msg;
        while(PeekMessageW(&msg,NULL,0,0,PM_REMOVE))DispatchMessageW(&msg);
        if(GetTickCount64()>=limit){TerminateProcess(pi.hProcess,5);WaitForSingleObject(pi.hProcess,2000);break;}
    }
    DWORD code=6;GetExitCodeProcess(pi.hProcess,&code);
    CloseHandle(pi.hThread);CloseHandle(pi.hProcess);
    DestroyWindow(target);SetThreadDesktop(original);CloseDesktop(desktop);
    return (int)code;
}
