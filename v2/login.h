#pragma once
#ifdef __cplusplus
extern "C" {
#endif
#define BT_LINK_NAME L"OBS Studio - Back2Time.lnk"
enum BtLinkState { BT_DISABLED, BT_ENABLED, BT_CONFLICT, BT_FAILED };
enum BtLinkAction { BT_QUERY, BT_ENABLE, BT_DISABLE };
/* NULL directory selects the current user's Windows Startup folder.
   Only the uninstaller may remove an owned shortcut without an exact OBS path. */
int bt_login(const wchar_t *directory,const wchar_t *exe,int portable,int action);
#ifdef __cplusplus
}
#endif
