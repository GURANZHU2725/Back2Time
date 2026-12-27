// Read-only display capability test. Log no serials, window titles, paths or EDID.
#include "hdr.hpp"
#include <cstdio>
int main(){
    UINT32 paths=0,modes=0;
    if(GetDisplayConfigBufferSizes(QDC_ONLY_ACTIVE_PATHS,&paths,&modes)!=ERROR_SUCCESS||!paths||paths>128||modes>1024)return 2;
    std::vector<DISPLAYCONFIG_PATH_INFO> p(paths);std::vector<DISPLAYCONFIG_MODE_INFO> m(modes);
    if(QueryDisplayConfig(QDC_ONLY_ACTIVE_PATHS,&paths,p.data(),&modes,m.data(),nullptr)!=ERROR_SUCCESS)return 3;
    for(UINT32 i=0;i<paths;i++){
        auto &t=p[i].targetInfo;
        DISPLAYCONFIG_TARGET_DEVICE_NAME name{};
        name.header={DISPLAYCONFIG_DEVICE_INFO_GET_TARGET_NAME,sizeof(name),t.adapterId,t.id};
        const bool found=DisplayConfigGetDeviceInfo(&name.header)==ERROR_SUCCESS;
        struct Modern {DISPLAYCONFIG_DEVICE_INFO_HEADER header;UINT32 flags,encoding,bits,mode;} status{};
        status.header={static_cast<DISPLAYCONFIG_DEVICE_INFO_TYPE>(15),sizeof(status),t.adapterId,t.id};
        const bool known=DisplayConfigGetDeviceInfo(&status.header)==ERROR_SUCCESS;
        unsigned white=found?bt::windowsWhite(QString::fromWCharArray(name.monitorDevicePath),nullptr):0;
        printf("Display %u: HDR available=%s, active=%s, bits=%u, detected HDR SDR-white nits=%u (0 means unavailable)\n",i+1,
            known?(status.flags&16?"yes":"no"):"unknown",known?(status.mode==2?"yes":"no"):"unknown",status.bits,white);
        if(known&&status.mode!=2&&white)return 4;
    }
}
