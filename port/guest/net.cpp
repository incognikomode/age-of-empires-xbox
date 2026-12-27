// Multiplayer used DirectPlay, which does not exist here: every entry point reports "not available".
#define INITGUID
#include <windows.h>
#include <mmsystem.h>
#include <ddraw.h>
#include <dsound.h>
#include <dplay.h>
#include <dplobby.h>
#include <winsock.h>
extern "C" const GUID GUID_NULL = {0, 0, 0, {0, 0, 0, 0, 0, 0, 0, 0}};
extern "C" { HRESULT WINAPI DirectPlayCreate(LPGUID, LPDIRECTPLAY* p, IUnknown*) { if (p) *p = 0; return DPERR_UNAVAILABLE; } HRESULT WINAPI DirectPlayEnumerateA(LPDPENUMDPCALLBACKA, LPVOID) { return 0; } HRESULT WINAPI DirectPlayLobbyCreateA(LPGUID, LPDIRECTPLAYLOBBY* p, IUnknown*, LPVOID, DWORD) { if (p) *p = 0; return DPERR_UNAVAILABLE; }
struct hostent* PASCAL gethostbyname(const char*) { return 0; }
int PASCAL WSAStartup(WORD, LPWSADATA) { return 1; } int PASCAL WSACleanup() { return 0; } }
