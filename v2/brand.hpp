#pragma once
#include <windows.h>
#include <QIcon>
#include <QImage>
#include <QPixmap>

extern "C" IMAGE_DOS_HEADER __ImageBase;
namespace bt {
inline constexpr int brandSizes[] = {16, 20, 24, 28, 32, 40, 48, 64, 96, 128, 256};

// The installer and the plugin both embed Back2Time.ico as resource 103.
inline QIcon brandIcon(){
    QIcon icon;
    auto dll=reinterpret_cast<HMODULE>(&__ImageBase);
    for(int px:brandSizes){
        auto handle=static_cast<HICON>(LoadImageW(dll,MAKEINTRESOURCEW(103),IMAGE_ICON,px,px,0));
        if(!handle)continue;
        icon.addPixmap(QPixmap::fromImage(QImage::fromHICON(handle)));
        DestroyIcon(handle);
    }
    return icon;
}
}
