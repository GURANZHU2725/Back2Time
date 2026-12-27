#include <QtWidgets/QtWidgets>
#include "obs.hpp"
#include <windows.h>
static void event(obs_frontend_event ev,void*){
    if(ev!=OBS_FRONTEND_EVENT_FINISHED_LOADING||!QFileInfo::exists("qa-portable-only"))return;
    auto main=static_cast<QMainWindow*>(obs_frontend_get_main_window());
    auto tick=new QTimer(main);
    QObject::connect(tick,&QTimer::timeout,main,[main]{
        if(QFile::remove("qa-hotkey")){
            ATOM id=GlobalFindAtomW(L"Back2Time.2.1.SaveReplay");
            HWND w=(HWND)obs_frontend_get_main_window_handle();
            DWORD pid=0;GetWindowThreadProcessId(w,&pid);
            if(pid==GetCurrentProcessId()&&id&&PostMessageW(w,WM_HOTKEY,id,MAKELPARAM(MOD_CONTROL|MOD_SHIFT,VK_F10)))
                blog(LOG_INFO,"[Replay-QA] Shortcut sent to test window.");
            else blog(LOG_ERROR,"[Replay-QA] Could not send shortcut.");
        }
        if(QFile::remove("qa-clip")){
            if(auto b=main->findChild<QPushButton*>("b2tSaveReplay")){
                blog(LOG_INFO,"[Replay-QA] Saving from status button.");b->click();
            }else blog(LOG_ERROR,"[Replay-QA] No status button.");
        }
    });
    tick->start(100);
}
extern "C" {
EXPORT void obs_module_set_pointer(obs_module_t*){}
EXPORT uint32_t obs_module_ver(){return OBS_API_VERSION;}
EXPORT bool obs_module_load(){obs_frontend_add_event_callback(event,nullptr);return true;}
}
