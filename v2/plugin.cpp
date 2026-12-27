#include "engine.hpp"
#include "brand.hpp"
#if __has_include("studio.hpp")
#include "studio.hpp"
#endif
using namespace bt;
static obs_module_t *module;
static Engine *engine;
static QPointer<QWidget> studio;
static void show(const QIcon &icon){
#ifdef B2T_STUDIO
    if(!engine)return;
    if(!studio){
        auto prefs=Appearance::load(engine->file);
        setAppearance(prefs,QTime::currentTime());
        studio=new Studio(engine,static_cast<QWidget*>(obs_frontend_get_main_window()),prefs,icon);
    }
    studio->showNormal();studio->raise();studio->activateWindow();
#endif
}
static void event(obs_frontend_event e,void*){
    if(e==OBS_FRONTEND_EVENT_FINISHED_LOADING&&!engine){
        auto path=obs_module_get_config_path(module,"settings.json");
        if(path)engine=new Engine(QString::fromUtf8(path));
        bfree(path);
    }else if((e==OBS_FRONTEND_EVENT_SCRIPTING_SHUTDOWN||e==OBS_FRONTEND_EVENT_EXIT)&&engine){
        blog(LOG_INFO,"[Back2Time] Releasing outputs at frontend event %d.",int(e));
        delete studio.data();
        engine->shutdown();delete engine;engine=nullptr;
        blog(LOG_INFO,"[Back2Time] Shutdown complete.");
    }else if(engine)engine->event(e);
}
extern "C" {
EXPORT void obs_module_set_pointer(obs_module_t *v){module=v;}
EXPORT uint32_t obs_module_ver(){return OBS_API_VERSION;}
EXPORT const char *obs_module_name(){return "Back2Time";}
EXPORT const char *obs_module_author(){return "Back2Time";}
EXPORT const char *obs_module_description(){return "自动检测应用，按场景分类录制。";}
EXPORT bool obs_module_load(){
    auto action=static_cast<QAction*>(obs_frontend_add_tools_menu_qaction("Back2Time 自动录屏…"));
    if(!action)return false;
    action->setIcon(brandIcon());
    action->setIconVisibleInMenu(true);
    QObject::connect(action,&QAction::triggered,action,[action]{show(action->icon());});
    obs_frontend_add_event_callback(event,nullptr);
    return true;
}
EXPORT void obs_module_unload(){if(engine)event(OBS_FRONTEND_EVENT_EXIT,nullptr);}
}
