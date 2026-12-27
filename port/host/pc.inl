// PC test version: a window, plus "-script file" that plays back input and takes screenshots.
//   <seconds> move x y | click x y | rclick x y | drag x y x2 y2 | key code | text words | pad lx=1 a=1 ... | shot name.bmp | quit
#include <windowsx.h>
struct Step { double at; std::string line; }; static std::vector<Step> gScript; static size_t gNext; static HWND gWnd;
static void keyboard(bool s, const std::string& t) { say("keyboard %s '%s'", s ? "wanted" : "closed", t.c_str()); }
IDXGISwapChain1* hostSwap(IDXGIFactory2* f, ID3D11Device* d, const DXGI_SWAP_CHAIN_DESC1& c) { IDXGISwapChain1* s = nullptr; f->CreateSwapChainForHwnd(d, gWnd, &c, nullptr, nullptr, &s); return s; }
static LRESULT CALLBACK proc(HWND w, UINT m, WPARAM a, LPARAM b) {
    if (m == WM_CLOSE) { gStop = true; return 0; } if (m == WM_SIZE) { resize(LOWORD(b), HIWORD(b)); return 0; } if (gScript.empty()) switch (m) {
        case WM_MOUSEMOVE: { float x, y, W, H; area(x, y, W, H); moveTo((GET_X_LPARAM(b) - x) * gW / W, (GET_Y_LPARAM(b) - y) * gH / H); return 0; } case WM_LBUTTONDOWN: SetCapture(w); button(false, true); return 0; case WM_LBUTTONUP: ReleaseCapture(); button(false, false); return 0; case WM_RBUTTONDOWN: button(true, true); return 0; case WM_RBUTTONUP: button(true, false); return 0;
        case WM_KEYDOWN: case WM_KEYUP: case WM_CHAR: push(m, uint32_t(a), uint32_t(b)); return 0; case WM_SYSKEYDOWN: case WM_SYSKEYUP: if (a == VK_F10) { push(m, uint32_t(a), uint32_t(b)); return 0; } break; case WM_SETCURSOR: if (LOWORD(b) == HTCLIENT) { SetCursor(nullptr); return 1; } }
    return DefWindowProcA(w, m, a, b);
}
int main(int argc, char** argv) {
    SetProcessDPIAware(); setvbuf(stdout, nullptr, _IONBF, 0); gSave = "save"; { char me[MAX_PATH]; GetModuleFileNameA(nullptr, me, MAX_PATH); gBank = fs::path(me).parent_path() / "music.sf2"; } for (int i = 1; i + 1 < argc; i++) { if (!strcmp(argv[i], "-root")) gRoot = argv[i + 1]; if (!strcmp(argv[i], "-speed")) gSpeed = atoi(argv[i + 1]); if (!strcmp(argv[i], "-save")) gSave = argv[i + 1]; if (!strcmp(argv[i], "-script")) { std::ifstream f(argv[i + 1]); std::string l; while (std::getline(f, l)) { std::istringstream s(l); Step t; if (s >> t.at) { std::getline(s >> std::ws, t.line); gScript.push_back(t); } } } }
    if (!isFile(gRoot / "data2/empires.dat")) { puts("use -root <Age of Empires folder>"); return 1; }
    WNDCLASSA c{}; c.lpfnWndProc = proc; c.hInstance = GetModuleHandleA(nullptr); c.lpszClassName = "AoePort"; RegisterClassA(&c); const bool t = !gScript.empty(); RECT r{0, 0, 1024, 768}; AdjustWindowRect(&r, WS_OVERLAPPEDWINDOW, FALSE); gWnd = CreateWindowExA(t ? WS_EX_NOACTIVATE : 0, "AoePort", "Age of Empires (PC test)", WS_OVERLAPPEDWINDOW, 40, 40, r.right - r.left, r.bottom - r.top, nullptr, nullptr, c.hInstance, nullptr);
    if (t) SetWindowPos(gWnd, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE); ShowWindow(gWnd, t ? SW_SHOWNOACTIVATE : SW_SHOW); GetClientRect(gWnd, &r); if (!gfxOpen(r.right, r.bottom)) { puts("no graphics"); return 1; } startGame(); Pad p; std::deque<std::pair<uint32_t, Ev>> later; int frames = 0; uint32_t since = now();
    while (!gDone) {
        MSG m; while (PeekMessageA(&m, nullptr, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageA(&m); }
        show(); frames++; if (now() - since > 10000) { say("fps %d", int(frames * 1000. / (now() - since))); frames = 0; since = now(); }
        static uint32_t up; static int upWhat; if (upWhat && int(now() - up) >= 0) { if (upWhat < 3) button(upWhat == 2, false); else key(upWhat - 1000, false); upWhat = 0; }
        for (; !upWhat && gNext < gScript.size() && now() >= gScript[gNext].at * 1000; gNext++) { std::istringstream in(gScript[gNext].line); std::string cmd, kv; in >> cmd; float x = 0, y = 0;
            if (cmd == "quit") gStop = true; else if (cmd == "shot") { in >> kv; saveShot(kv); } else if (cmd == "move") { in >> x >> y; moveTo(x, y); } else if (cmd == "click" || cmd == "rclick") { in >> x >> y; moveTo(x, y); button(cmd[0] == 'r', true); upWhat = cmd[0] == 'r' ? 2 : 1; up = now() + 120; } else if (cmd == "down") button(false, true); else if (cmd == "up") button(false, false); else if (cmd == "key") { int k; in >> k; key(k, true); upWhat = 1000 + k; up = now() + 80; } else if (cmd == "text") { std::getline(in >> std::ws, kv); for (char ch : kv) push(WM_CHAR, u8(ch), 1); }
            else if (cmd == "pad") { p = {}; while (in >> kv) { auto q = kv.find('='); const std::string k = kv.substr(0, q); const float v = std::stof(kv.substr(q + 1)); std::map<std::string, float*> f{{"lx", &p.lx}, {"ly", &p.ly}, {"rx", &p.rx}, {"ry", &p.ry}, {"lt", &p.lt}, {"rt", &p.rt}}; std::map<std::string, bool*> b{{"a", &p.a}, {"b", &p.b}, {"x", &p.x}, {"y", &p.y}, {"lb", &p.lb}, {"rb", &p.rb}, {"view", &p.view}, {"menu", &p.menu}, {"up", &p.up}, {"down", &p.down}, {"left", &p.left}, {"right", &p.right}}; if (f.count(k)) *f[k] = v; else if (b.count(k)) *b[k] = v > 0; } } }
        pad(p); static uint32_t stopAt; if (gStop) { if (!stopAt) stopAt = now(); if (now() - stopAt > 3000) break; }
    }
    say("closed"); fflush(stdout); TerminateProcess(GetCurrentProcess(), 0); return 0;
}
