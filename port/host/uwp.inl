// Xbox (Dev Mode) app. The game files are not part of it: tools/deploy.py uploads them as aoe.pak, which is unpacked here on the first start.
#include <unknwn.h>
#include <winrt/Windows.ApplicationModel.Activation.h>
#include <winrt/Windows.ApplicationModel.Core.h>
#include <winrt/Windows.ApplicationModel.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Gaming.Input.h>
#include <winrt/Windows.Graphics.Display.h>
#include <winrt/Windows.Storage.h>
#include <winrt/Windows.System.h>
#include <winrt/Windows.UI.Core.h>
#include <winrt/Windows.UI.Input.h>
#include <winrt/Windows.UI.Text.Core.h>
#include <winrt/Windows.UI.ViewManagement.h>
using namespace winrt::Windows::ApplicationModel::Core; using namespace winrt::Windows::Gaming::Input; using namespace winrt::Windows::UI::Core; using namespace winrt::Windows::UI::ViewManagement; namespace txt = winrt::Windows::UI::Text::Core;
static winrt::agile_ref<CoreWindow> gWindow; static bool gVisible = true;
IDXGISwapChain1* hostSwap(IDXGIFactory2* f, ID3D11Device* d, const DXGI_SWAP_CHAIN_DESC1& c) { IDXGISwapChain1* s = nullptr; auto w = gWindow.get(); f->CreateSwapChainForCoreWindow(d, static_cast<::IUnknown*>(winrt::get_abi(w)), &c, nullptr, &s); return s; }
static float scale() { return winrt::Windows::Graphics::Display::DisplayInformation::GetForCurrentView().LogicalDpi() / 96; }

// the on-screen keyboard edits a text here; every change is passed on as backspaces and letters
static std::mutex gKbLock; static int gKbWant = -1; static std::wstring gKbStart, gKbText; static txt::CoreTextEditContext gEdit{nullptr}; static bool gKbOpen;
static void keyboard(bool s, const std::string& t) { std::lock_guard<std::mutex> g(gKbLock); gKbWant = s; gKbStart.assign(t.begin(), t.end()); }
static void letters(const std::wstring& to) { size_t same = 0; while (same < to.size() && same < gKbText.size() && to[same] == gKbText[same]) same++; for (size_t i = same; i < gKbText.size(); i++) push(WM_CHAR, 8, 1); for (size_t i = same; i < to.size(); i++) if (to[i] >= 32 && to[i] < 256) push(WM_CHAR, to[i], 1); gKbText = to; }
static void keyboardUpdate() {
    int want; { std::lock_guard<std::mutex> g(gKbLock); want = gKbWant; gKbWant = -1; if (want == 1) gKbText = gKbStart; } if (want < 0) return;
    try {
        if (!gEdit) {
            gEdit = txt::CoreTextServicesManager::GetForCurrentView().CreateEditContext(); gEdit.InputPaneDisplayPolicy(txt::CoreTextInputPaneDisplayPolicy::Manual); gEdit.InputScope(txt::CoreTextInputScope::Text);
            gEdit.TextRequested([](auto&&, txt::CoreTextTextRequestedEventArgs const& a) { auto r = a.Request(); const int s = std::clamp(r.Range().StartCaretPosition, 0, int(gKbText.size())), e = std::clamp(r.Range().EndCaretPosition, s, int(gKbText.size())); r.Text(gKbText.substr(s, e - s)); });
            gEdit.SelectionRequested([](auto&&, txt::CoreTextSelectionRequestedEventArgs const& a) { const int n = int(gKbText.size()); a.Request().Selection({n, n}); });
            gEdit.LayoutRequested([](auto&&, txt::CoreTextLayoutRequestedEventArgs const& a) { const winrt::Windows::Foundation::Rect r{100, 100, 400, 40}; a.Request().LayoutBounds().TextBounds(r); a.Request().LayoutBounds().ControlBounds(r); });
            gEdit.TextUpdating([](auto&&, txt::CoreTextTextUpdatingEventArgs const& a) { const int n = int(gKbText.size()), s = std::clamp(a.Range().StartCaretPosition, 0, n), e = std::clamp(a.Range().EndCaretPosition, s, n); std::wstring t = gKbText; t.replace(s, e - s, std::wstring(a.Text())); letters(t); a.Result(txt::CoreTextTextUpdatingResult::Succeeded); });
            gEdit.SelectionUpdating([](auto&&, auto&&) {}); gEdit.FocusRemoved([](auto&&, auto&&) {}); }
        if (want) { const int n = int(gKbText.size()); gEdit.NotifyFocusEnter(); gEdit.NotifyTextChanged({0, 0}, n, {n, n}); gKbOpen = InputPane::GetForCurrentView().TryShow(); say("keyboard shown: %d", int(gKbOpen)); } else { InputPane::GetForCurrentView().TryHide(); gEdit.NotifyFocusLeave(); gKbOpen = false; }
    } catch (winrt::hresult_error const& e) { say("keyboard failed %08x", unsigned(e.code())); }
}
static Pad readPad() {
    Pad p; for (auto const& g : Gamepad::Gamepads()) { const auto r = g.GetCurrentReading(); auto on = [&](GamepadButtons b) { return (r.Buttons & b) != GamepadButtons::None; }; auto big = [](float& to, double v) { if (std::abs(v) > std::abs(to)) to = float(v); };
        big(p.lx, r.LeftThumbstickX); big(p.ly, r.LeftThumbstickY); big(p.rx, r.RightThumbstickX); big(p.ry, r.RightThumbstickY); big(p.lt, r.LeftTrigger); big(p.rt, r.RightTrigger); p.a |= on(GamepadButtons::A); p.b |= on(GamepadButtons::B); p.x |= on(GamepadButtons::X); p.y |= on(GamepadButtons::Y); p.lb |= on(GamepadButtons::LeftShoulder); p.rb |= on(GamepadButtons::RightShoulder); p.view |= on(GamepadButtons::View); p.menu |= on(GamepadButtons::Menu);
        p.up |= on(GamepadButtons::DPadUp); p.down |= on(GamepadButtons::DPadDown); p.left |= on(GamepadButtons::DPadLeft); p.right |= on(GamepadButtons::DPadRight); p.ls |= on(GamepadButtons::LeftThumbstick); p.rs |= on(GamepadButtons::RightThumbstick); } return p; }

// aoe.pak: "APAK", then for each file: name length (4 bytes), size (8 bytes), name, contents. A zero name length ends it.
static bool unpack(const fs::path& pak, const fs::path& to) {
    std::ifstream in(pak, std::ios::binary); char magic[4]; if (!in.read(magic, 4) || memcmp(magic, "APAK", 4)) return false; std::vector<char> buf(1 << 20); int files = 0; std::error_code e;
    for (;;) { uint32_t n = 0; uint64_t size = 0; if (!in.read((char*)&n, 4)) return false; if (!n) break; if (n > 400 || !in.read((char*)&size, 8)) return false; std::string name(n, 0); if (!in.read(name.data(), n) || name != clean(name)) return false; const auto path = to / name; fs::create_directories(path.parent_path(), e); std::ofstream out(path, std::ios::binary); while (size) { const auto k = std::min<uint64_t>(size, buf.size()); if (!in.read(buf.data(), k) || !out.write(buf.data(), k)) return false; size -= k; } files++; }
    say("unpacked %d files", files); return true; }
// test.txt (uploaded by deploy.py --script) replays the same script lines as the PC version, once
struct Step { double at; std::string line; }; static std::vector<Step> gScript; static size_t gNext;

struct App : winrt::implements<App, IFrameworkViewSource, IFrameworkView> {
    IFrameworkView CreateView() { return *this; } void Load(winrt::hstring const&) {} void Uninitialize() {}
    void Initialize(CoreApplicationView const& v) { v.Activated([](auto&&, auto&&) { CoreWindow::GetForCurrentThread().Activate(); }); }
    void SetWindow(CoreWindow const& w) {
        gWindow = w; ApplicationView::GetForCurrentView().SetDesiredBoundsMode(ApplicationViewBoundsMode::UseCoreWindow); w.VisibilityChanged([](auto&&, VisibilityChangedEventArgs const& a) { gVisible = a.Visible(); }); w.Closed([](auto&&, auto&&) { gStop = true; });
        w.SizeChanged([](auto&&, WindowSizeChangedEventArgs const& a) { const float s = scale(); resize(int(std::lround(a.Size().Width * s)), int(std::lround(a.Size().Height * s))); });
        SystemNavigationManager::GetForCurrentView().BackRequested([](auto&&, BackRequestedEventArgs const& a) { a.Handled(true); });   // B is right click
        auto pad = [](winrt::Windows::System::VirtualKey k) { return int(k) >= 195 && int(k) <= 218; };   // a USB keyboard and mouse work too
        w.KeyDown([pad](auto&&, KeyEventArgs const& a) { if (!pad(a.VirtualKey())) push(int(a.VirtualKey()) == VK_F10 ? WM_SYSKEYDOWN : WM_KEYDOWN, uint32_t(a.VirtualKey()), 1); a.Handled(true); }); w.KeyUp([pad](auto&&, KeyEventArgs const& a) { if (!pad(a.VirtualKey())) push(int(a.VirtualKey()) == VK_F10 ? WM_SYSKEYUP : WM_KEYUP, uint32_t(a.VirtualKey()), 1); a.Handled(true); });
        w.CharacterReceived([](auto&&, CharacterReceivedEventArgs const& a) { if (a.KeyCode() < 256) push(WM_CHAR, a.KeyCode(), 1); });
        auto mouse = [](PointerEventArgs const& a) { static bool l, r; const auto p = a.CurrentPoint(); const float s = scale(); float x, y, W, H; area(x, y, W, H); moveTo((p.Position().X * s - x) * gW / W, (p.Position().Y * s - y) * gH / H); if (l != p.Properties().IsLeftButtonPressed()) button(false, l = !l); if (r != p.Properties().IsRightButtonPressed()) button(true, r = !r); };
        w.PointerMoved([mouse](auto&&, PointerEventArgs const& a) { mouse(a); }); w.PointerPressed([mouse](auto&&, PointerEventArgs const& a) { mouse(a); }); w.PointerReleased([mouse](auto&&, PointerEventArgs const& a) { mouse(a); }); w.PointerCursor(nullptr); }
    void Run() {
        auto w = gWindow.get(); w.Activate(); InputPane::GetForCurrentView().Showing([](auto&&, auto&&) { gKbOpen = true; }); InputPane::GetForCurrentView().Hiding([](auto&&, auto&&) { gKbOpen = false; }); auto q = w.Dispatcher(); q.ProcessEvents(CoreProcessEventsOption::ProcessAllIfPresent); const fs::path local = std::wstring_view(winrt::Windows::Storage::ApplicationData::Current().LocalFolder().Path()); (void)_wfreopen((local / "startup.log").c_str(), L"w", stdout); setvbuf(stdout, nullptr, _IONBF, 0); std::error_code e; now();
        if (fs::exists(local / "aoe.pak", e)) { if (unpack(local / "aoe.pak", local / "aoe")) fs::remove(local / "aoe.pak", e); else say("aoe.pak is damaged or the disk is full"); }
        gRoot = local / "aoe"; gSave = local / "save"; gBank = fs::path(std::wstring_view(winrt::Windows::ApplicationModel::Package::Current().InstalledLocation().Path())) / "music.sf2"; fs::create_directories(gSave, e); { std::ifstream f(local / "test.txt"); std::string l; while (std::getline(f, l)) { std::istringstream s(l); Step t; if (s >> t.at) { std::getline(s >> std::ws, t.line); gScript.push_back(t); } } } fs::remove(local / "test.txt", e);
        const float s = scale(); const auto b = w.Bounds(); if (!gfxOpen(int(std::lround(b.Width * s)), int(std::lround(b.Height * s)))) { say("no graphics"); return; } say("output %dx%d", gOutW, gOutH); const bool ok = isFile(gRoot / "data2/empires.dat"); if (!ok) say("Age of Empires files are missing. Run tools/deploy.py with the game folder."); else startGame();
        int frames = 0, lines = 0; uint32_t since = now(), t0 = now(), up = 0; int upWhat = 0; Pad sp;
        while (!gDone) {
            q.ProcessEvents(gVisible ? CoreProcessEventsOption::ProcessAllIfPresent : CoreProcessEventsOption::ProcessOneAndAllPending); show(); frames++; if (now() - since > 5000) { if (lines++ < 200) say("fps %d", int(frames * 1000. / (now() - since) + .5)); frames = 0; since = now(); }
            if (upWhat && int(now() - up) >= 0) { if (upWhat < 3) button(upWhat == 2, false); else key(upWhat - 1000, false); upWhat = 0; }
            for (; !upWhat && gNext < gScript.size() && now() - t0 >= gScript[gNext].at * 1000; gNext++) { std::istringstream in(gScript[gNext].line); std::string c; float x = 0, y = 0; int k = 0; in >> c; if (c == "move") { in >> x >> y; moveTo(x, y); } else if (c == "click" || c == "rclick") { in >> x >> y; moveTo(x, y); button(c[0] == 'r', true); upWhat = c[0] == 'r' ? 2 : 1; up = now() + 120; } else if (c == "key") { in >> k; key(k, true); upWhat = 1000 + k; up = now() + 80; } else if (c == "text") { std::getline(in >> std::ws, c); for (char ch : c) push(WM_CHAR, u8(ch), 1); } else if (c == "quit") gStop = true; }
            keyboardUpdate(); { static bool wait; Pad p = readPad(); const Pad none; if (gKbOpen) wait = true; else if (wait && !p.a && !p.b && !p.x && !p.y && !p.menu && !p.view && !p.lb && !p.rb) wait = false; pad(wait ? none : p); } /* the controller types while the keyboard is open */ if (gStop) { static uint32_t at = now(); if (now() - at > 3000) break; } }
        say("closed"); CoreApplication::Exit(); }
};
int __stdcall wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) { winrt::init_apartment(); try { CoreApplication::Run(winrt::make<App>()); } catch (winrt::hresult_error const& e) { say("error %08x %s", unsigned(e.code()), winrt::to_string(e.message()).c_str()); throw; } return 0; }
