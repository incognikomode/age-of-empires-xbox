// The program around the game: screen, sound, fonts, files and input. The same file builds the PC test version and the Xbox app (UWP defined).
// The game itself runs on its own thread; this thread shows its 256-colour picture and collects input.
#include <algorithm>
#include <atomic>
#include <cmath>
#include <deque>
#include <filesystem>
#include <fstream>
#include <map>
#include <mutex>
#include <set>
#include <sstream>
#include <string>
#include <thread>
#include <vector>
#include <windows.h>
#include <d3d11_1.h>
#include <dxgi1_4.h>
#include <dwrite_3.h>
#include <xaudio2.h>
#include <wrl/client.h>
#include "screen_vs.h"
#include "screen_ps.h"
#define TSF_IMPLEMENTATION
#define TML_IMPLEMENTATION
#define TSF_NO_STDIO
#define TML_NO_STDIO
#include "../../third_party/tsf/tsf.h"
#include "../../third_party/tsf/tml.h"
extern "C" {
#include "aoe.h"
#include "wasm-rt-exceptions.h"
}
using Microsoft::WRL::ComPtr; namespace fs = std::filesystem; typedef uint8_t u8;
struct w2c_host { int x; }; struct w2c_wasi__snapshot__preview1 { int x; };
static w2c_aoe gGame; static fs::path gRoot, gSave; static std::atomic<bool> gDone{false}, gStop{false};
static u8* mem(u32 p) { return w2c_aoe_memory(&gGame)->data + p; }
template <class T> static T& at(u32 p) { return *(T*)mem(p); }
static uint32_t now() { static LARGE_INTEGER f, s; LARGE_INTEGER n; QueryPerformanceCounter(&n); if (!f.QuadPart) { QueryPerformanceFrequency(&f); s = n; } return uint32_t((n.QuadPart - s.QuadPart) * 1000 / f.QuadPart); }
static void say(const char* f, ...) { static std::mutex m; std::lock_guard<std::mutex> l(m); static int lines; if (++lines > 5000) return; printf("%7.2f ", now() / 1000.); va_list a; va_start(a, f); vprintf(f, a); va_end(a); putchar('\n'); }

// ---- input queue. The cursor lives here, in game pixels
struct Ev { uint32_t m, w, l; }; static std::mutex gEvLock; static std::deque<Ev> gEvents; static float gCx = 512, gCy = 384;
static std::mutex gScreenLock; static u8 *gPixels, *gPalette; static int gW = 1024, gH = 768, gPitch;
static void push(uint32_t m, uint32_t w, uint32_t l) { std::lock_guard<std::mutex> g(gEvLock); if (m == WM_MOUSEMOVE && !gEvents.empty() && gEvents.back().m == m) gEvents.pop_back(); if (gEvents.size() < 500) gEvents.push_back({m, w, l}); }
static uint32_t gButtons; static uint32_t where() { return uint32_t(int(gCx) & 0xffff) | uint32_t(int(gCy)) << 16; }
static void moveTo(float x, float y) { x = std::clamp(x, 0.f, gW - 1.f); y = std::clamp(y, 0.f, gH - 1.f); const bool moved = int(x) != int(gCx) || int(y) != int(gCy); gCx = x; gCy = y; if (moved) push(WM_MOUSEMOVE, gButtons, where()); }
static void button(bool right, bool down) { const uint32_t b = right ? MK_RBUTTON : MK_LBUTTON; if (down) gButtons |= b; else gButtons &= ~b; push(right ? (down ? WM_RBUTTONDOWN : WM_RBUTTONUP) : (down ? WM_LBUTTONDOWN : WM_LBUTTONUP), gButtons, where()); }
static void key(int k, bool down) { push(k == VK_F10 ? (down ? WM_SYSKEYDOWN : WM_SYSKEYUP) : (down ? WM_KEYDOWN : WM_KEYUP), k, 1); if (down && (k == VK_RETURN || k == VK_ESCAPE)) push(WM_CHAR, k == VK_RETURN ? 13 : 27, 1); }
static void hold(bool& was, bool is, int k) { if (was != is) { was = is; key(k, is); } }
struct Pad { float lx = 0, ly = 0, rx = 0, ry = 0, lt = 0, rt = 0; bool a = 0, b = 0, x = 0, y = 0, lb = 0, rb = 0, view = 0, menu = 0, up = 0, down = 0, left = 0, right = 0, ls = 0, rs = 0; };
static void pad(const Pad& p) {
    static Pad o; static uint32_t last = now(); const uint32_t t = now(); const float dt = std::min(.1f, (t - last) / 1000.f); last = t;
    const float len = std::hypot(p.lx, p.ly); if (len > .18f) { const float k = std::min(1.f, (len - .18f) / .8f), v = (90 + 900 * k * k) * (p.lt > .4f ? .35f : 1) * gW / 1024; moveTo(gCx + p.lx / len * v * dt, gCy - p.ly / len * v * dt); }
    static bool l, r, u, d, sh, ct; hold(l, p.rx < -.4f, VK_LEFT); hold(r, p.rx > .4f, VK_RIGHT); hold(u, p.ry > .4f, VK_UP); hold(d, p.ry < -.4f, VK_DOWN); hold(sh, p.rt > .4f, VK_SHIFT); hold(ct, p.lb, VK_CONTROL);
    if (p.a != o.a) button(false, p.a); if (p.b != o.b) button(true, p.b);
    auto tap = [&](bool a, bool b, int k) { if (a != b) key(k, a); };
    tap(p.x, o.x, VK_OEM_PERIOD); tap(p.y, o.y, 'H'); tap(p.view, o.view, VK_ESCAPE); tap(p.menu, o.menu, VK_F10); tap(p.up, o.up, '1'); tap(p.right, o.right, '2'); tap(p.down, o.down, '3'); tap(p.left, o.left, '4'); tap(p.rb, o.rb, VK_SPACE); tap(p.ls, o.ls, VK_F3); tap(p.rs, o.rs, VK_DELETE); o = p;
}
static void keyboard(bool show, const std::string& text);

// ---- files: reads look in the save folder first, then the game folder; writes only ever go to the save folder
static std::string clean(std::string n) { for (char& c : n) if (c == '\\') c = '/'; if (n.size() > 1 && n[1] == ':') n.erase(0, 2); std::string o; std::stringstream s(n); std::string part; while (std::getline(s, part, '/')) { if (part.empty() || part == "." || part == "..") continue; if (part.find(':') != std::string::npos) continue; if (!o.empty()) o += '/'; o += part; } return o; }
static bool isFile(const fs::path& p) { std::error_code e; return fs::is_regular_file(p, e); }
static fs::path locate(const std::string& n) { return isFile(gSave / n) ? gSave / n : gRoot / n; }
static FILE* gFiles[256];
struct Found { std::string name; int size, attr, time; };
static bool match(const char* p, const char* s) { for (; *p; p++, s++) { if (*p == '*') { if (p[1] == '.' && p[2] == '*' && !p[3]) return true; for (;; s++) { if (match(p + 1, s)) return true; if (!*s) return false; } } if (!*s || (*p != '?' && tolower(u8(*p)) != tolower(u8(*s)))) return false; } return !*s; }
static std::vector<Found> list(const std::string& pattern) {
    const std::string p = clean(pattern); const size_t k = p.rfind('/'); const std::string dir = k == std::string::npos ? "" : p.substr(0, k), pat = k == std::string::npos ? p : p.substr(k + 1); std::map<std::string, Found> out; std::error_code e;
    if (dir.empty() && match(pat.c_str(), "empires.exe")) out["empires.exe"] = {"empires.exe", 1, 32, 0};   // the game looks for itself; the .exe is not needed
    for (const fs::path& base : {gSave, gRoot}) for (auto it = fs::directory_iterator(base / dir, e); !e && it != fs::directory_iterator(); it.increment(e)) { std::error_code e2; const std::string n = it->path().filename().string(); if (!match(pat.c_str(), n.c_str())) continue; std::string low = n; for (char& c : low) c = char(tolower(u8(c))); if (out.count(low)) continue; const bool d = it->is_directory(e2); out[low] = {n, d ? 0 : int(it->file_size(e2)), d ? 16 : 32, int(it->last_write_time(e2).time_since_epoch().count() / 10000000 - 11644473600ll)}; }
    std::vector<Found> v; for (auto& f : out) v.push_back(f.second); return v;
}
extern "C" {
typedef w2c_wasi__snapshot__preview1 WS;
#define WASI(n) w2c_wasi__snapshot__preview1_##n
u32 WASI(clock_time_get)(WS*, u32 id, u64, u32 out) { FILETIME t; GetSystemTimeAsFileTime(&t); LARGE_INTEGER f, n; QueryPerformanceFrequency(&f); QueryPerformanceCounter(&n); at<u64>(out) = id == 0 ? ((u64(t.dwHighDateTime) << 32 | t.dwLowDateTime) - 116444736000000000ull) * 100 : u64(double(n.QuadPart) / f.QuadPart * 1e9); return 0; }
u32 WASI(environ_get)(WS*, u32, u32) { return 0; }
u32 WASI(environ_sizes_get)(WS*, u32 a, u32 b) { at<u32>(a) = 0; at<u32>(b) = 0; return 0; }
u32 WASI(fd_close)(WS*, u32 f) { if (f >= 256 || !gFiles[f]) return 8; fclose(gFiles[f]); gFiles[f] = nullptr; return 0; }
u32 WASI(fd_fdstat_get)(WS*, u32 f, u32 out) { if (f > 3 && (f >= 256 || !gFiles[f])) return 8; memset(mem(out), 0, 24); at<u8>(out) = f < 3 ? 2 : f == 3 ? 3 : 4; at<u64>(out + 8) = at<u64>(out + 16) = ~0ull; return 0; }
u32 WASI(fd_fdstat_set_flags)(WS*, u32, u32) { return 0; }
u32 WASI(fd_prestat_get)(WS*, u32 f, u32 out) { if (f != 3) return 8; at<u32>(out) = 0; at<u32>(out + 4) = 1; return 0; }
u32 WASI(fd_prestat_dir_name)(WS*, u32 f, u32 p, u32 n) { if (f != 3 || !n) return 8; at<u8>(p) = '/'; return 0; }
u32 WASI(fd_read)(WS*, u32 f, u32 v, u32 n, u32 out) { if (f >= 256 || !gFiles[f]) return 8; u32 got = 0; fseek(gFiles[f], 0, SEEK_CUR); for (u32 i = 0; i < n; i++) { const u32 p = at<u32>(v + i * 8), z = at<u32>(v + i * 8 + 4), r = u32(fread(mem(p), 1, z, gFiles[f])); got += r; if (r < z) break; } at<u32>(out) = got; return 0; }
u32 WASI(fd_write)(WS*, u32 f, u32 v, u32 n, u32 out) { u32 put = 0; if (f != 1 && f != 2 && (f >= 256 || !gFiles[f])) return 8; std::string s; for (u32 i = 0; i < n; i++) { const u32 p = at<u32>(v + i * 8), z = at<u32>(v + i * 8 + 4); if (f < 3) s.append((char*)mem(p), z); else { fseek(gFiles[f], 0, SEEK_CUR); if (fwrite(mem(p), 1, z, gFiles[f]) != z) return 51; } put += z; } if (!s.empty() && s != "\n") { if (s.back() == '\n') s.pop_back(); say("game: %s", s.c_str()); } at<u32>(out) = put; return 0; }
u32 WASI(fd_seek)(WS*, u32 f, u64 o, u32 w, u32 out) { if (f >= 256 || !gFiles[f]) return f < 3 ? 70 : 8; if (_fseeki64(gFiles[f], int64_t(o), int(w))) return 28; at<u64>(out) = u64(_ftelli64(gFiles[f])); return 0; }
u32 WASI(path_open)(WS*, u32, u32, u32 path, u32 len, u32 oflags, u64 rights, u64, u32 fdflags, u32 out) {
    const std::string n = clean(std::string((char*)mem(path), len)); const bool write = (rights >> 6 & 1) != 0; if (n.empty()) return 44; fs::path p = locate(n); std::error_code e;
    if (write) { const fs::path to = gSave / n; if (!isFile(p) && !(oflags & 1)) return 44; fs::create_directories(to.parent_path(), e); if (!isFile(to) && isFile(p) && !(oflags & 8)) { fs::copy_file(p, to, e); if (e) return 29; } p = to; } else if (!isFile(p)) { static std::set<std::string> told; if (told.insert(n).second) say("no file %s", n.c_str()); return 44; }
    FILE* f = _wfopen(p.c_str(), !write ? L"rb" : fdflags & 1 ? L"ab+" : (oflags & 8) || !isFile(p) ? L"wb+" : L"rb+"); if (!f) return 2; for (u32 i = 4; i < 256; i++) if (!gFiles[i]) { gFiles[i] = f; at<u32>(out) = i; return 0; } fclose(f); return 33; }
u32 WASI(path_unlink_file)(WS*, u32, u32 path, u32 len) { const fs::path p = gSave / clean(std::string((char*)mem(path), len)); std::error_code e; return isFile(p) && fs::remove(p, e) ? 0 : 44; }
u32 WASI(poll_oneoff)(WS*, u32, u32, u32, u32 out) { Sleep(1); at<u32>(out) = 1; return 0; }
void WASI(proc_exit)(WS*, u32 c) { say("game exit %u", c); gDone = true; ExitThread(0); }

// ---- small requests
typedef w2c_host H; static std::atomic<bool> gArrow{true}; void w2c_host_h_arrow(H*, u32 on) { gArrow = on != 0; }
void w2c_host_h_log(H*, u32 t) { say("%s", (char*)mem(t)); } static std::atomic<int> gSpeed{1}; u32 w2c_host_h_time(H*) { static uint32_t last = now(), t = 100000; const uint32_t n = now(); t += (n - last) * gSpeed; last = n; return t; } void w2c_host_h_quit(H*) { gDone = true; }
void w2c_host_h_wait(H*, u32 ms) { if (gStop) { gDone = true; ExitThread(0); } Sleep(ms); }
u32 w2c_host_h_event(H*, u32 out) { std::lock_guard<std::mutex> g(gEvLock); if (gEvents.empty()) return 0; const Ev e = gEvents.front(); gEvents.pop_front(); at<u32>(out) = e.m; at<u32>(out + 4) = e.w; at<u32>(out + 8) = e.l; return 1; }
void w2c_host_h_cursor(H*, u32 p) { at<int>(p) = int(gCx); at<int>(p + 4) = int(gCy); } void w2c_host_h_set_cursor(H*, u32 x, u32 y) { gCx = std::clamp(float(int(x)), 0.f, gW - 1.f); gCy = std::clamp(float(int(y)), 0.f, gH - 1.f); }
void w2c_host_h_screen(H*, u32 p, u32 w, u32 h, u32 pitch, u32 pal) { std::lock_guard<std::mutex> g(gScreenLock); gPixels = mem(p); gPalette = mem(pal); gW = int(w); gH = int(h); gPitch = int(pitch); say("screen %dx%d", gW, gH); }
u32 w2c_host_h_find(H*, u32 pat, u32 index, u32 name, u32 info) { static std::map<std::string, std::vector<Found>> cache; const std::string p = (char*)mem(pat); if (!index || !cache.count(p)) cache[p] = list(p); auto& v = cache[p]; if (index >= v.size()) return 0; const Found& f = v[index]; strcpy_s((char*)mem(name), 250, f.name.c_str()); at<int>(info) = f.size; at<int>(info + 4) = f.attr; at<int>(info + 8) = f.time; return 1; }
void w2c_host_h_keyboard(H*, u32 show, u32 text) { keyboard(show != 0, text ? (char*)mem(text) : ""); }
}

// ---- fonts: DirectWrite without smoothing, so letters look like the 1997 ones. Font files in <game folder>\fonts are used first
struct FontRef { ComPtr<IDWriteFontFace> face; float em; }; static std::vector<FontRef> gFonts; static ComPtr<IDWriteFactory> gDW;
static ComPtr<IDWriteFontFace> face(const std::string& name, bool bold) {
    static std::vector<std::pair<std::string, ComPtr<IDWriteFontFace>>> own; static bool looked; ComPtr<IDWriteFontFace> f;
    if (!looked) { looked = true; std::error_code e; for (auto it = fs::directory_iterator(gRoot / "fonts", e); !e && it != fs::directory_iterator(); it.increment(e)) { ComPtr<IDWriteFontFile> file; BOOL ok; DWRITE_FONT_FILE_TYPE t; DWRITE_FONT_FACE_TYPE ft; UINT32 n; if (SUCCEEDED(gDW->CreateFontFileReference(it->path().c_str(), nullptr, &file)) && SUCCEEDED(file->Analyze(&ok, &t, &ft, &n)) && ok && SUCCEEDED(gDW->CreateFontFace(ft, 1, file.GetAddressOf(), 0, DWRITE_FONT_SIMULATIONS_NONE, &f))) { std::string s = it->path().stem().string(); for (char& c : s) c = char(tolower(u8(c))); own.push_back({s, f}); f.Reset(); } } }
    std::string low; for (char c : name) if (c != ' ') low += char(tolower(u8(c))); for (const std::string& want : {low + (bold ? "bold" : ""), low}) for (auto& o : own) if (o.first == want) return o.second;
    ComPtr<IDWriteFontCollection> c; gDW->GetSystemFontCollection(&c); for (const std::string& n : {name, std::string("Arial"), std::string("Segoe UI"), std::string("Verdana")}) { UINT32 i; BOOL ok = FALSE; if (!c || FAILED(c->FindFamilyName(std::wstring(n.begin(), n.end()).c_str(), &i, &ok)) || !ok) continue; ComPtr<IDWriteFontFamily> fam; ComPtr<IDWriteFont> fo; if (SUCCEEDED(c->GetFontFamily(i, &fam)) && SUCCEEDED(fam->GetFirstMatchingFont(bold ? DWRITE_FONT_WEIGHT_BOLD : DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STRETCH_NORMAL, DWRITE_FONT_STYLE_NORMAL, &fo)) && SUCCEEDED(fo->CreateFontFace(&f))) { if (n != name) say("font %s missing, using %s", name.c_str(), n.c_str()); return f; } }
    if (!own.empty()) return own[0].second; say("no usable font for %s", name.c_str()); return f;
}
extern "C" u32 w2c_host_h_font(H*, u32 nameP, u32 h, u32 weight, u32 out) {
    if (!gDW) DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory), &gDW); FontRef r; r.face = face((char*)mem(nameP), int(weight) >= 600); int height = int(h); int* m = &at<int>(out); m[0] = 12; m[1] = 3; m[2] = 7;
    if (r.face) { DWRITE_FONT_METRICS k; r.face->GetMetrics(&k); r.em = height < 0 ? float(-height) : std::round(float(height ? height : 16) * k.designUnitsPerEm / (k.ascent + k.descent)); r.face->GetGdiCompatibleMetrics(r.em, 1, nullptr, &k); m[0] = int(std::lround(k.ascent * r.em / k.designUnitsPerEm)); m[1] = int(std::lround(k.descent * r.em / k.designUnitsPerEm)); m[2] = std::max(1, int(r.em * .45f)); }
    say("font %s %d %d", (char*)mem(nameP), height, int(weight)); gFonts.push_back(r); return u32(gFonts.size() - 1); }
extern "C" u32 w2c_host_h_glyph(H*, u32 font, u32 ch, u32 boxP, u32 bits, u32 max) {
    int* box = &at<int>(boxP); box[0] = box[1] = box[2] = box[3] = 0; if (font >= gFonts.size() || !gFonts[font].face) return 6; const FontRef& r = gFonts[font]; wchar_t wc = 0; const char c = char(ch); MultiByteToWideChar(1252, 0, &c, 1, &wc, 1); const UINT32 cp = wc; if (cp < 32) return 0;
    UINT16 g = 0; r.face->GetGlyphIndices(&cp, 1, &g); DWRITE_FONT_METRICS k; r.face->GetMetrics(&k); DWRITE_GLYPH_METRICS gm; r.face->GetGdiCompatibleGlyphMetrics(r.em, 1, nullptr, FALSE, &g, 1, &gm, FALSE); const int adv = int(std::lround(gm.advanceWidth * r.em / k.designUnitsPerEm));
    DWRITE_FONT_METRICS gk; r.face->GetGdiCompatibleMetrics(r.em, 1, nullptr, &gk); const int ascent = int(std::lround(gk.ascent * r.em / gk.designUnitsPerEm)); const FLOAT a = 0; DWRITE_GLYPH_RUN run{r.face.Get(), r.em, 1, &g, &a, nullptr, FALSE, 0}; ComPtr<IDWriteGlyphRunAnalysis> an;
    if (FAILED(gDW->CreateGlyphRunAnalysis(&run, 1, nullptr, DWRITE_RENDERING_MODE_ALIASED, DWRITE_MEASURING_MODE_GDI_CLASSIC, 0, 0, &an))) return u32(adv); RECT b{}; an->GetAlphaTextureBounds(DWRITE_TEXTURE_ALIASED_1x1, &b); const int w = b.right - b.left, h = b.bottom - b.top; if (w <= 0 || h <= 0 || u32(w * h) > max) return u32(adv);
    if (SUCCEEDED(an->CreateAlphaTexture(DWRITE_TEXTURE_ALIASED_1x1, &b, mem(bits), w * h))) { box[0] = w; box[1] = h; box[2] = b.left; box[3] = ascent + b.top; } return u32(adv); }

// ---- sound
static ComPtr<IXAudio2> gXA; static IXAudio2MasteringVoice* gMaster; static std::mutex gSndLock; struct Snd { IXAudio2SourceVoice* v = nullptr; std::vector<u8> data; int ch, rate; float vol = 1; }; static std::map<u32, Snd> gSnd; static u32 gNextSnd = 1; static Snd gSpeech; static UINT32 gOutCh = 2;
static bool audio() { static bool tried; if (!tried) { tried = true; if (FAILED(XAudio2Create(&gXA)) || FAILED(gXA->CreateMasteringVoice(&gMaster))) { say("no sound device"); gXA.Reset(); gMaster = nullptr; } else { XAUDIO2_VOICE_DETAILS d; gMaster->GetVoiceDetails(&d); gOutCh = d.InputChannels; say("sound: %u channels", gOutCh); } } return gMaster != nullptr; }
static bool voice(Snd& s, const WAVEFORMATEX* f) { s.ch = f->nChannels; s.rate = int(f->nSamplesPerSec); return SUCCEEDED(gXA->CreateSourceVoice(&s.v, f, 0, 8)); }
static void start(Snd& s, bool loop) { s.v->Stop(); s.v->FlushSourceBuffers(); XAUDIO2_BUFFER b{}; b.AudioBytes = UINT32(s.data.size()); b.pAudioData = s.data.data(); b.Flags = XAUDIO2_END_OF_STREAM; b.LoopCount = loop ? XAUDIO2_LOOP_INFINITE : 0; if (!b.AudioBytes) return; s.v->SubmitSourceBuffer(&b); s.v->Start(); }
static bool busy(Snd& s) { if (!s.v) return false; XAUDIO2_VOICE_STATE st; s.v->GetState(&st, XAUDIO2_VOICE_NOSAMPLESPLAYED); return st.BuffersQueued > 0; }
extern "C" {
u32 w2c_host_h_snd_new(H*, u32 d, u32 n, u32 ch, u32 rate, u32 bits) { std::lock_guard<std::mutex> g(gSndLock); if (!audio()) return 0; Snd s; s.data.assign(mem(d), mem(d) + n); WAVEFORMATEX f{1, WORD(ch), rate, rate * ch * bits / 8, WORD(ch * bits / 8), WORD(bits), 0}; s.data.resize(n / f.nBlockAlign * f.nBlockAlign); if (!voice(s, &f)) return 0; const u32 id = gNextSnd++; gSnd[id] = std::move(s); return id; }
void w2c_host_h_snd_play(H*, u32 id, u32 loop) { std::lock_guard<std::mutex> g(gSndLock); auto i = gSnd.find(id); if (i != gSnd.end()) { static int n; if (n++ < 3) say("playing sound %u", id); start(i->second, loop != 0); } }
void w2c_host_h_snd_stop(H*, u32 id) { std::lock_guard<std::mutex> g(gSndLock); auto i = gSnd.find(id); if (i != gSnd.end()) { i->second.v->Stop(); i->second.v->FlushSourceBuffers(); } }
void w2c_host_h_snd_set(H*, u32 id, u32 vol, u32 pan, u32 rate) { std::lock_guard<std::mutex> g(gSndLock); auto i = gSnd.find(id); if (i == gSnd.end()) return; Snd& s = i->second; const int v = int(vol), p = int(pan); s.v->SetVolume(v <= -10000 ? 0 : std::pow(10.f, std::min(v, 0) / 2000.f)); if (rate) s.v->SetFrequencyRatio(std::clamp(float(rate) / s.rate, .01f, 2.f)); if (gOutCh >= 2 && s.ch <= 2) { float m[16 * 2] = {}; const float L = p > 0 ? std::pow(10.f, -p / 2000.f) : 1, R = p < 0 ? std::pow(10.f, p / 2000.f) : 1; if (s.ch == 1) { m[0] = L; m[1] = R; } else { m[0] = L; m[3] = R; } if (gOutCh <= 16) s.v->SetOutputMatrix(gMaster, s.ch, gOutCh, m); } }
u32 w2c_host_h_snd_busy(H*, u32 id) { std::lock_guard<std::mutex> g(gSndLock); auto i = gSnd.find(id); return i != gSnd.end() && busy(i->second); }
void w2c_host_h_snd_free(H*, u32 id) { std::lock_guard<std::mutex> g(gSndLock); auto i = gSnd.find(id); if (i != gSnd.end()) { i->second.v->DestroyVoice(); gSnd.erase(i); } }
void w2c_host_h_file_stop(H*) { std::lock_guard<std::mutex> g(gSndLock); if (gSpeech.v) { gSpeech.v->DestroyVoice(); gSpeech.v = nullptr; } }
u32 w2c_host_h_file_play(H* h, u32 path, u32 vol) { w2c_host_h_file_stop(h); std::lock_guard<std::mutex> g(gSndLock); if (!audio()) return 0; const std::string n = clean((char*)mem(path)); std::ifstream in(locate(n), std::ios::binary); std::vector<u8> d((std::istreambuf_iterator<char>(in)), {}); if (d.size() < 44 || memcmp(&d[0], "RIFF", 4)) { say("cannot play %s", n.c_str()); return 0; } std::vector<u8> fmt; gSpeech.data.clear(); for (size_t i = 12; i + 8 <= d.size();) { const size_t z = *(uint32_t*)&d[i + 4], e = std::min(d.size(), i + 8 + z); if (!memcmp(&d[i], "fmt ", 4)) fmt.assign(&d[i + 8], &d[i + 8] + (e - i - 8)); if (!memcmp(&d[i], "data", 4)) gSpeech.data.assign(d.begin() + i + 8, d.begin() + e); i += 8 + z + (z & 1); }
    if (fmt.size() < 16) return 0; fmt.resize(std::max<size_t>(fmt.size(), sizeof(WAVEFORMATEX))); if (!voice(gSpeech, (WAVEFORMATEX*)fmt.data())) return 0; const int v = int(vol); gSpeech.v->SetVolume(v <= -10000 ? 0 : std::pow(10.f, std::min(v, 0) / 2000.f)); start(gSpeech, false); return 1; }
u32 w2c_host_h_file_busy(H*) { std::lock_guard<std::mutex> g(gSndLock); return busy(gSpeech); }
}

// ---- music: TinySoundFont plays the MIDI files with the GeneralUser GS instruments, on its own thread
static fs::path gBank; static std::mutex gMusLock; static tsf* gSynth; static tml_message *gTune, *gNext_; static double gTuneMs; static bool gPlaying; static std::atomic<float> gMusVol{.5f}; static std::string gTuneName;
static void tuneReset() { tsf_reset(gSynth); tsf_channel_set_bank_preset(gSynth, 9, 128, 0); tsf_set_output(gSynth, TSF_STEREO_INTERLEAVED, 44100, -6); tsf_set_max_voices(gSynth, 96); gNext_ = gTune; gTuneMs = 0; }
static void tuneStep(tml_message* m) { switch (m->type) { case TML_PROGRAM_CHANGE: tsf_channel_set_presetnumber(gSynth, m->channel, m->program, m->channel == 9); break; case TML_NOTE_ON: tsf_channel_note_on(gSynth, m->channel, m->key, m->velocity / 127.f); break; case TML_NOTE_OFF: tsf_channel_note_off(gSynth, m->channel, m->key); break; case TML_PITCH_BEND: tsf_channel_set_pitchwheel(gSynth, m->channel, m->pitch_bend); break; case TML_CONTROL_CHANGE: tsf_channel_midi_control(gSynth, m->channel, m->control, m->control_value); break; } }
static void musicThread() {
    CoInitializeEx(nullptr, COINIT_MULTITHREADED); std::ifstream in(gBank, std::ios::binary); std::vector<char> d((std::istreambuf_iterator<char>(in)), {}); tsf* t = d.empty() ? nullptr : tsf_load_memory(d.data(), int(d.size())); std::vector<char>().swap(d); if (!t) { say("no instrument file, music is off"); return; } { std::lock_guard<std::mutex> g(gMusLock); gSynth = t; if (gTune) tuneReset(); }
    IXAudio2SourceVoice* v = nullptr; const WAVEFORMATEX f{WAVE_FORMAT_IEEE_FLOAT, 2, 44100, 44100 * 8, 8, 32, 0}; { std::lock_guard<std::mutex> g(gSndLock); if (!audio() || FAILED(gXA->CreateSourceVoice(&v, &f))) return; } v->Start(); static float buf[4][2048 * 2]; int k = 0; float peak = 0; int blocks = 0;
    while (!gDone) { XAUDIO2_VOICE_STATE st; v->GetState(&st, XAUDIO2_VOICE_NOSAMPLESPLAYED); if (st.BuffersQueued >= 3) { Sleep(10); continue; } float* o = buf[k]; k = (k + 1) % 4; memset(o, 0, sizeof buf[0]);
        { std::lock_guard<std::mutex> g(gMusLock); if (gPlaying && gTune) for (int i = 0; i < 2048; i += 64) { gTuneMs += 64 * 1000. / 44100; for (; gNext_ && gTuneMs >= gNext_->time; gNext_ = gNext_->next) tuneStep(gNext_); tsf_render_float(gSynth, o + i * 2, 64, 0); if (!gNext_ && !tsf_active_voice_count(gSynth)) { gPlaying = false; say("tune finished: %s", gTuneName.c_str()); push(0x3B9, 1, 1); break; } } }
        const float g = gMusVol; for (int i = 0; i < 4096; i++) { o[i] *= g; peak = std::max(peak, std::fabs(o[i])); } if (++blocks % 200 == 0 && blocks < 2000) { if (peak > 0) say("music level %.2f", peak); peak = 0; } XAUDIO2_BUFFER b{}; b.AudioBytes = 2048 * 8; b.pAudioData = (BYTE*)o; v->SubmitSourceBuffer(&b); } }
extern "C" u32 w2c_host_h_music(H*, u32 op, u32 path, u32 value) {
    static bool started; if (!started) { started = true; std::thread(musicThread).detach(); } if (op == 4) { gMusVol = std::clamp(int(value), 0, 10000) / 10000.f; return 1; }
    if (op == 0) { gTuneName = clean((char*)mem(path)); std::ifstream in(locate(gTuneName), std::ios::binary); std::vector<char> d((std::istreambuf_iterator<char>(in)), {}); tml_message* t = d.empty() ? nullptr : tml_load_memory(d.data(), int(d.size())); if (!t) { say("cannot read %s", gTuneName.c_str()); return 0; } std::lock_guard<std::mutex> g(gMusLock); tml_free(gTune); gTune = t; gPlaying = false; if (gSynth) tuneReset(); say("tune %s", gTuneName.c_str()); return 1; }
    std::lock_guard<std::mutex> g(gMusLock); if (op == 1) gPlaying = gTune != nullptr; else if (op == 2) { if (gPlaying) push(0x3B9, 4, 1); gPlaying = false; if (gSynth) tsf_note_off_all(gSynth); } else if (op == 3) gPlaying = false; else if (op == 5) return u32(gTuneMs); else if (op == 6 && gTune && gSynth) { tuneReset(); gTuneMs = value; for (; gNext_ && gNext_->time <= value; gNext_ = gNext_->next) if (gNext_->type != TML_NOTE_ON) tuneStep(gNext_); } return 1; }

// ---- screen
static ComPtr<ID3D11Device> gDev; static ComPtr<ID3D11DeviceContext> gCtx; static ComPtr<IDXGISwapChain1> gSwap; static ComPtr<ID3D11Texture2D> gTex; static ComPtr<ID3D11ShaderResourceView> gView; static ComPtr<ID3D11RenderTargetView> gTarget; static ComPtr<ID3D11VertexShader> gVS; static ComPtr<ID3D11PixelShader> gPS; static ComPtr<ID3D11SamplerState> gSampler; static int gTexW, gTexH, gOutW, gOutH; static std::vector<uint32_t> gImage;
IDXGISwapChain1* hostSwap(IDXGIFactory2*, ID3D11Device*, const DXGI_SWAP_CHAIN_DESC1&);
static bool gfxOpen(int w, int h) { gOutW = w; gOutH = h; if (FAILED(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, D3D11_CREATE_DEVICE_BGRA_SUPPORT, nullptr, 0, D3D11_SDK_VERSION, &gDev, nullptr, &gCtx)) && FAILED(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, D3D11_CREATE_DEVICE_BGRA_SUPPORT, nullptr, 0, D3D11_SDK_VERSION, &gDev, nullptr, &gCtx))) return false; ComPtr<IDXGIFactory2> f; if (FAILED(CreateDXGIFactory1(IID_PPV_ARGS(&f)))) return false; DXGI_SWAP_CHAIN_DESC1 d{}; d.Width = w; d.Height = h; d.Format = DXGI_FORMAT_B8G8R8A8_UNORM; d.SampleDesc.Count = 1; d.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT; d.BufferCount = 2; d.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD; gSwap.Attach(hostSwap(f.Get(), gDev.Get(), d)); if (!gSwap) return false; gDev->CreateVertexShader(s_vs, sizeof s_vs, nullptr, &gVS); gDev->CreatePixelShader(s_ps, sizeof s_ps, nullptr, &gPS); D3D11_SAMPLER_DESC s{}; s.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR; s.AddressU = s.AddressV = s.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP; gDev->CreateSamplerState(&s, &gSampler); return true; }
static void area(float& x, float& y, float& w, float& h) { const float k = std::min(float(gOutW) / gW, float(gOutH) / gH); w = gW * k; h = gH * k; x = (gOutW - w) / 2; y = (gOutH - h) / 2; }
static void arrow() {
    static const char* a[] = {"#", "##", "#.#", "#..#", "#...#", "#....#", "#.....#", "#......#", "#.......#", "#........#", "#.........#", "#......#####", "#...#..#", "#..##..#", "#.#  #..#", "##   #..#", "#     #..#", "      #..#", "       ##"};
    for (int y = 0; y < 19; y++) for (int x = 0; a[y][x]; x++) { const int X = int(gCx) + x, Y = int(gCy) + y; if (a[y][x] != ' ' && X < gW && Y < gH) gImage[size_t(Y) * gW + X] = a[y][x] == '#' ? 0xff000000 : 0xffffffff; }
}
static void show() {
    { std::lock_guard<std::mutex> g(gScreenLock); gImage.assign(size_t(gW) * gH, 0xff000000); if (gPixels) { uint32_t pal[256]; for (int i = 0; i < 256; i++) pal[i] = 0xff000000 | gPalette[i * 4] << 16 | gPalette[i * 4 + 1] << 8 | gPalette[i * 4 + 2]; for (int y = 0; y < gH; y++) { const u8* s = gPixels + size_t(y) * gPitch; uint32_t* d = &gImage[size_t(y) * gW]; for (int x = 0; x < gW; x++) d[x] = pal[s[x]]; } } }
    if (gArrow) arrow();
    if (!gTex || gTexW != gW || gTexH != gH) { gTexW = gW; gTexH = gH; CD3D11_TEXTURE2D_DESC d(DXGI_FORMAT_B8G8R8A8_UNORM, gW, gH, 1, 1); gDev->CreateTexture2D(&d, nullptr, &gTex); gDev->CreateShaderResourceView(gTex.Get(), nullptr, &gView); }
    gCtx->UpdateSubresource(gTex.Get(), 0, nullptr, gImage.data(), gW * 4, 0); if (!gTarget) { ComPtr<ID3D11Texture2D> b; gSwap->GetBuffer(0, IID_PPV_ARGS(&b)); gDev->CreateRenderTargetView(b.Get(), nullptr, &gTarget); }
    const float black[4] = {0, 0, 0, 1}; gCtx->OMSetRenderTargets(1, gTarget.GetAddressOf(), nullptr); gCtx->ClearRenderTargetView(gTarget.Get(), black); float x, y, w, h; area(x, y, w, h); D3D11_VIEWPORT v{x, y, w, h, 0, 1}; gCtx->RSSetViewports(1, &v); gCtx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP); gCtx->VSSetShader(gVS.Get(), nullptr, 0); gCtx->PSSetShader(gPS.Get(), nullptr, 0); gCtx->PSSetShaderResources(0, 1, gView.GetAddressOf()); gCtx->PSSetSamplers(0, 1, gSampler.GetAddressOf()); gCtx->Draw(4, 0); gSwap->Present(1, 0);
}
static void resize(int w, int h) { if (!gSwap || (w == gOutW && h == gOutH) || w < 1 || h < 1) return; gOutW = w; gOutH = h; gCtx->OMSetRenderTargets(0, nullptr, nullptr); gTarget.Reset(); gSwap->ResizeBuffers(0, w, h, DXGI_FORMAT_UNKNOWN, 0); }

// ---- running the game
#ifndef UWP
#include <dbghelp.h>
#endif
extern "C" void aoe_trap(wasm_rt_trap_t code) {
    say("GAME STOPPED: %s", wasm_rt_strerror(code));
#ifndef UWP
    void* st[60]; const int n = CaptureStackBackTrace(0, 60, st, nullptr); HANDLE p = GetCurrentProcess(); SymSetOptions(SYMOPT_UNDNAME); SymInitialize(p, nullptr, TRUE); for (int i = 0; i < n; i++) { char b[sizeof(SYMBOL_INFO) + 400]; auto* s = (SYMBOL_INFO*)b; s->SizeOfStruct = sizeof(SYMBOL_INFO); s->MaxNameLen = 390; DWORD64 d; if (SymFromAddr(p, DWORD64(st[i]), &d, s)) say("  %s", s->Name); }
#endif
    fflush(stdout); gDone = true; ExitThread(1);
}
static DWORD WINAPI gameThread(void*) { static w2c_host h; static w2c_wasi__snapshot__preview1 w; CoInitializeEx(nullptr, COINIT_MULTITHREADED); wasm_rt_init(); wasm2c_aoe_instantiate(&gGame, &h, &w); w2c_aoe_0x5Finitialize(&gGame); push(WM_ACTIVATEAPP, 1, 0); const u32 r = w2c_aoe_game_main(&gGame); say("game ended, code %u", r); gDone = true; return 0; }
static void startGame() { now(); CloseHandle(CreateThread(nullptr, 256 << 20, gameThread, nullptr, STACK_SIZE_PARAM_IS_A_RESERVATION, nullptr)); }
#ifndef UWP
static void saveShot(const std::string& n) { const uint32_t z = uint32_t(gImage.size() * 4); BITMAPFILEHEADER f{0x4d42, 54 + z, 0, 0, 54}; BITMAPINFOHEADER i{40, gTexW, -gTexH, 1, 32, 0, z, 0, 0, 0, 0}; std::ofstream o(n, std::ios::binary); o.write((char*)&f, 14); o.write((char*)&i, 40); o.write((char*)gImage.data(), z); }
#endif
#ifdef UWP
#include "uwp.inl"
#else
#include "pc.inl"
#endif
