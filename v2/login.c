#define COBJMACROS
#include <windows.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <strsafe.h>
#include "login.h"

static const wchar_t owner[] = L"Back2Time | OBS Studio | Sign-in shortcut";
static const wchar_t normal[] = L"--minimize-to-tray";
static const wchar_t portable_args[] = L"--portable --minimize-to-tray";

static int exe_folder(const wchar_t *path,wchar_t *dir)
{
    const wchar_t *leaf=wcsrchr(path,L'\\');
    if(!leaf || _wcsicmp(leaf+1,L"obs64.exe") || leaf==path)return 0;
    return SUCCEEDED(StringCchCopyNW(dir,MAX_PATH,path,(size_t)(leaf-path)));
}

static int change_link(IShellLinkW *link,IPersistFile *file,const wchar_t *dir,
                       const wchar_t *exe,int portable,int action)
{
    wchar_t path[MAX_PATH],cwd[MAX_PATH],target[MAX_PATH],title[256],args[256],parent[MAX_PATH];
    const wchar_t *flags=portable?portable_args:normal;
    if(!dir || !*dir || FAILED(StringCchPrintfW(path,MAX_PATH,L"%ls\\%ls",dir,BT_LINK_NAME)))
        return BT_FAILED;
    if(exe&&!exe_folder(exe,parent))return BT_FAILED;
    DWORD attr=GetFileAttributesW(path);
    if(attr!=INVALID_FILE_ATTRIBUTES){
        if((attr&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_DIRECTORY)) ||
           FAILED(IPersistFile_Load(file,path,STGM_READ)) ||
           FAILED(IShellLinkW_GetDescription(link,title,ARRAYSIZE(title))) || wcscmp(title,owner) ||
           FAILED(IShellLinkW_GetPath(link,target,MAX_PATH,NULL,SLGP_RAWPATH)) ||
           !exe_folder(target,parent) || (exe&&_wcsicmp(target,exe)) ||
           FAILED(IShellLinkW_GetWorkingDirectory(link,cwd,MAX_PATH)) || _wcsicmp(cwd,parent) ||
           FAILED(IShellLinkW_GetArguments(link,args,ARRAYSIZE(args))) ||
           (exe?wcscmp(args,flags):(wcscmp(args,normal)&&wcscmp(args,portable_args))))
            return BT_CONFLICT;
        if(action==BT_DISABLE)return DeleteFileW(path)?BT_DISABLED:BT_FAILED;
        return BT_ENABLED;
    }
    if(GetLastError()!=ERROR_FILE_NOT_FOUND)return BT_FAILED;
    if(action!=BT_ENABLE)return BT_DISABLED;
    if(!exe || GetFileAttributesW(exe)==INVALID_FILE_ATTRIBUTES ||
       FAILED(IShellLinkW_SetPath(link,exe)) ||
       FAILED(IShellLinkW_SetWorkingDirectory(link,parent)) ||
       FAILED(IShellLinkW_SetArguments(link,flags)) ||
       FAILED(IShellLinkW_SetDescription(link,owner)))return BT_FAILED;
    // Save to a fresh file, then move without replacing another program's shortcut.
    wchar_t temp[MAX_PATH];
    if(!GetTempFileNameW(dir,L"b2t",0,temp))return BT_FAILED;
    if(FAILED(IPersistFile_Save(file,temp,FALSE)) || !MoveFileW(temp,path)){
        DeleteFileW(temp);return BT_FAILED;
    }
    return BT_ENABLED;
}

int bt_login(const wchar_t *directory,const wchar_t *exe,int portable,int action)
{
    if(!exe&&action!=BT_DISABLE)return BT_FAILED;
    wchar_t startup[MAX_PATH];
    if(!directory){
        if(SHGetFolderPathW(NULL,CSIDL_STARTUP,NULL,SHGFP_TYPE_CURRENT,startup)!=S_OK)return BT_FAILED;
        directory=startup;
    }
    HRESULT init=CoInitializeEx(NULL,COINIT_APARTMENTTHREADED);
    if(FAILED(init)&&init!=RPC_E_CHANGED_MODE)return BT_FAILED;
    IShellLinkW *link=NULL; IPersistFile *file=NULL;
    int result=BT_FAILED;
    if(SUCCEEDED(CoCreateInstance(&CLSID_ShellLink,NULL,CLSCTX_INPROC_SERVER,&IID_IShellLinkW,(void**)&link))){
        if(SUCCEEDED(IShellLinkW_QueryInterface(link,&IID_IPersistFile,(void**)&file))){
            result=change_link(link,file,directory,exe,portable,action);
            IPersistFile_Release(file);
        }
        IShellLinkW_Release(link);
    }
    if(SUCCEEDED(init))CoUninitialize();
    return result;
}
