#include "istatistik.h"

#include <d3d11.h>
#include <shlobj.h>

#include <algorithm>
#include <cmath>
#include <format>
#include <vector>

#include "imgui.h"
#include "imgui_impl_dx11.h"
#include "imgui_impl_win32.h"
#include "masaustu.h"
#include "util.h"

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

namespace {

const wchar_t* SINIF = L"CalismaModuIstatistik";

ID3D11Device* gCihaz = nullptr;
ID3D11DeviceContext* gBaglam = nullptr;
IDXGISwapChain* gZincir = nullptr;
ID3D11RenderTargetView* gHedef = nullptr;
UINT gYeniGen = 0, gYeniYuk = 0;

void HedefOlustur() {
    ID3D11Texture2D* arka = nullptr;
    gZincir->GetBuffer(0, IID_PPV_ARGS(&arka));
    if (arka) {
        gCihaz->CreateRenderTargetView(arka, nullptr, &gHedef);
        arka->Release();
    }
}

void HedefBirak() {
    if (gHedef) {
        gHedef->Release();
        gHedef = nullptr;
    }
}

bool CihazOlustur(HWND h) {
    DXGI_SWAP_CHAIN_DESC sd{};
    sd.BufferCount = 2;
    sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    sd.BufferDesc.RefreshRate.Numerator = 60;
    sd.BufferDesc.RefreshRate.Denominator = 1;
    sd.Flags = DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.OutputWindow = h;
    sd.SampleDesc.Count = 1;
    sd.Windowed = TRUE;
    sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;
    const D3D_FEATURE_LEVEL seviyeler[] = {D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_0};
    D3D_FEATURE_LEVEL seviye;
    HRESULT hr = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, seviyeler, 2,
                                               D3D11_SDK_VERSION, &sd, &gZincir, &gCihaz, &seviye, &gBaglam);
    if (hr == DXGI_ERROR_UNSUPPORTED)
        hr = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, 0, seviyeler, 2,
                                           D3D11_SDK_VERSION, &sd, &gZincir, &gCihaz, &seviye, &gBaglam);
    if (FAILED(hr)) return false;
    HedefOlustur();
    return true;
}

void CihazBirak() {
    HedefBirak();
    if (gZincir) {
        gZincir->Release();
        gZincir = nullptr;
    }
    if (gBaglam) {
        gBaglam->Release();
        gBaglam = nullptr;
    }
    if (gCihaz) {
        gCihaz->Release();
        gCihaz = nullptr;
    }
}

void Yazi(const std::wstring& w) {
    std::string s = util::Daralt(w);
    ImGui::TextUnformatted(s.c_str());
}

ImU32 Renk(int r, int g, int b, int a = 255) { return IM_COL32(r, g, b, a); }

}  // namespace

void IstatistikPenceresi::Ayarla(HINSTANCE inst, HICON ikon, Baglanti b) {
    inst_ = inst;
    ikon_ = ikon;
    b_ = std::move(b);
}

void IstatistikPenceresi::Ac() {
    if (hwnd_) {
        veri_ = b_.veri();
        ShowWindow(hwnd_, IsIconic(hwnd_) ? SW_RESTORE : SW_SHOW);
        masaustu::OneGetir(hwnd_);
        return;
    }
    static bool kayitli = false;
    if (!kayitli) {
        WNDCLASSEXW wc{};
        wc.cbSize = sizeof(wc);
        wc.style = CS_CLASSDC;
        wc.lpfnWndProc = PencereIslevi;
        wc.hInstance = inst_;
        wc.hIcon = ikon_;
        wc.hIconSm = ikon_;
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        wc.lpszClassName = SINIF;
        RegisterClassExW(&wc);
        kayitli = true;
    }

    olcek_ = GetDpiForSystem() / 96.0f;
    int gen = (int)(580 * olcek_), yuk = (int)(660 * olcek_);
    RECT is{};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &is, 0);
    hwnd_ = CreateWindowExW(0, SINIF, L"Çalışma İstatistikleri", WS_OVERLAPPEDWINDOW,
                            is.left + (is.right - is.left - gen) / 2, is.top + (is.bottom - is.top - yuk) / 2, gen,
                            yuk, nullptr, nullptr, inst_, this);
    if (!hwnd_) return;
    if (!CihazOlustur(hwnd_)) {
        CihazBirak();
        DestroyWindow(hwnd_);
        hwnd_ = nullptr;
        MessageBoxW(nullptr, L"DirectX 11 başlatılamadı.", L"Çalışma Modu", MB_ICONERROR);
        return;
    }

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    Stil();
    Fontlar();
    ImGui_ImplWin32_Init(hwnd_);
    ImGui_ImplDX11_Init(gCihaz, gBaglam);

    veri_ = b_.veri();
    kapat_ = false;
    ShowWindow(hwnd_, SW_SHOWNORMAL);
    UpdateWindow(hwnd_);
    masaustu::OneGetir(hwnd_);
}

void IstatistikPenceresi::Kapat() {
    if (!hwnd_) return;
    ImGui_ImplDX11_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();
    CihazBirak();
    HWND h = hwnd_;
    hwnd_ = nullptr;
    kalin_ = nullptr;
    DestroyWindow(h);
    SetProcessWorkingSetSize(GetCurrentProcess(), (SIZE_T)-1, (SIZE_T)-1);   // pencere icin kullanilan bellegi birak
}

void IstatistikPenceresi::Kare() {
    if (!hwnd_) return;
    if (kapat_) {
        Kapat();
        return;
    }
    if (IsIconic(hwnd_)) {
        Sleep(60);
        return;
    }
    if (gYeniGen != 0 && gYeniYuk != 0) {
        HedefBirak();
        gZincir->ResizeBuffers(0, gYeniGen, gYeniYuk, DXGI_FORMAT_UNKNOWN, 0);
        gYeniGen = gYeniYuk = 0;
        HedefOlustur();
    }

    ImGui_ImplDX11_NewFrame();
    ImGui_ImplWin32_NewFrame();
    ImGui::NewFrame();
    Ciz();
    ImGui::Render();

    const float temizle[4] = {1.0f, 1.0f, 1.0f, 1.0f};
    gBaglam->OMSetRenderTargets(1, &gHedef, nullptr);
    gBaglam->ClearRenderTargetView(gHedef, temizle);
    ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
    gZincir->Present(1, 0);
    if (GetForegroundWindow() != hwnd_) Sleep(40);   // arka plandayken daha az ciz
}

LRESULT CALLBACK IstatistikPenceresi::PencereIslevi(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(l);
        SetWindowLongPtrW(h, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(cs->lpCreateParams));
    }
    if (ImGui::GetCurrentContext() && ImGui_ImplWin32_WndProcHandler(h, m, w, l)) return 1;
    auto* self = reinterpret_cast<IstatistikPenceresi*>(GetWindowLongPtrW(h, GWLP_USERDATA));
    switch (m) {
        case WM_SIZE:
            if (w != SIZE_MINIMIZED) {
                gYeniGen = LOWORD(l);
                gYeniYuk = HIWORD(l);
            }
            return 0;
        case WM_GETMINMAXINFO: {
            auto* mm = reinterpret_cast<MINMAXINFO*>(l);
            float o = self ? self->olcek_ : 1.0f;
            mm->ptMinTrackSize.x = (LONG)(470 * o);
            mm->ptMinTrackSize.y = (LONG)(500 * o);
            return 0;
        }
        case WM_SYSCOMMAND:
            if ((w & 0xfff0) == SC_KEYMENU) return 0;
            break;
        case WM_CLOSE:
            if (self) self->kapat_ = true;
            return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

void IstatistikPenceresi::Stil() {
    ImGui::StyleColorsLight();
    ImGuiStyle& s = ImGui::GetStyle();
    s.WindowPadding = ImVec2(20, 18);
    s.FramePadding = ImVec2(12, 6);
    s.ItemSpacing = ImVec2(8, 7);
    s.CellPadding = ImVec2(8, 5);
    s.FrameRounding = 6;
    s.GrabRounding = 6;
    s.ScrollbarRounding = 6;
    s.ScrollbarSize = 12;
    s.WindowBorderSize = 0;
    s.FrameBorderSize = 0;
    ImVec4* c = s.Colors;
    c[ImGuiCol_WindowBg] = ImVec4(1.00f, 1.00f, 1.00f, 1.00f);
    c[ImGuiCol_Text] = ImVec4(0.10f, 0.10f, 0.12f, 1.00f);
    c[ImGuiCol_Button] = ImVec4(0.93f, 0.94f, 0.96f, 1.00f);
    c[ImGuiCol_ButtonHovered] = ImVec4(0.86f, 0.89f, 0.94f, 1.00f);
    c[ImGuiCol_ButtonActive] = ImVec4(0.78f, 0.83f, 0.91f, 1.00f);
    c[ImGuiCol_TableHeaderBg] = ImVec4(0.95f, 0.96f, 0.97f, 1.00f);
    c[ImGuiCol_TableRowBgAlt] = ImVec4(0.975f, 0.98f, 0.985f, 1.00f);
    c[ImGuiCol_TableBorderLight] = ImVec4(0.90f, 0.91f, 0.93f, 1.00f);
    c[ImGuiCol_TableBorderStrong] = ImVec4(0.88f, 0.89f, 0.91f, 1.00f);
    c[ImGuiCol_PopupBg] = ImVec4(1.00f, 1.00f, 1.00f, 0.98f);
    s.ScaleAllSizes(olcek_);
}

void IstatistikPenceresi::Fontlar() {
    ImGuiIO& io = ImGui::GetIO();
    // Latin-1 + Latin Extended-A (ğ, ş, ı, İ...) + noktalama + yuvarlak isaret
    static const ImWchar araliklar[] = {0x0020, 0x00FF, 0x0100, 0x017F, 0x2010, 0x2027, 0x25CF, 0x25CF, 0};
    std::string klasor;
    PWSTR yol = nullptr;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Fonts, 0, nullptr, &yol))) {
        klasor = util::Daralt(yol);
        CoTaskMemFree(yol);
    }
    float boy = std::round(16.0f * olcek_);
    std::string normalYol = klasor + "\\segoeui.ttf";
    std::string kalinYol = klasor + "\\segoeuib.ttf";
    ImFont* normal = nullptr;
    if (!klasor.empty() && util::DosyaVar(util::Genislet(normalYol)))
        normal = io.Fonts->AddFontFromFileTTF(normalYol.c_str(), boy, nullptr, araliklar);
    if (!normal) {
        ImFontConfig cfg;
        cfg.SizePixels = std::round(13.0f * olcek_);
        io.Fonts->AddFontDefault(&cfg);
    }
    kalin_ = nullptr;
    if (!klasor.empty() && util::DosyaVar(util::Genislet(kalinYol)))
        kalin_ = io.Fonts->AddFontFromFileTTF(kalinYol.c_str(), std::round(boy * 1.3f), nullptr, araliklar);
    if (!kalin_) kalin_ = io.Fonts->Fonts[0];
}

void IstatistikPenceresi::Ciz() {
    ImGuiIO& io = ImGui::GetIO();
    if (ImGui::IsKeyPressed(ImGuiKey_Escape)) kapat_ = true;

    ImGui::SetNextWindowPos(ImVec2(0, 0));
    ImGui::SetNextWindowSize(io.DisplaySize);
    ImGui::Begin("##ana", nullptr,
                 ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                     ImGuiWindowFlags_NoBringToFrontOnFocus);

    // Veriler: gunluk + acik oturum
    SYSTEMTIME simdi = util::YerelSimdi();
    std::wstring bugun = util::TarihMetni(simdi);
    std::map<std::wstring, GunVerisi> veri = veri_;
    CanliDurum c = b_.canli();
    if (c.aktif) {
        GunVerisi& g = veri[bugun];
        g.dk += c.calismaDk;
        g.mola += c.molaDk;
        g.pomo += c.pomodoro;
        g.kacma += c.kacma;
    }
    GunVerisi bg;
    if (auto it = veri.find(bugun); it != veri.end()) bg = it->second;

    // Ozet
    ImGui::PushFont(kalin_);
    Yazi(std::format(L"Bugün: {}  ·  {} pomodoro", util::SureMetni(bg.dk), bg.pomo));
    ImGui::PopFont();
    if (c.aktif) {
        ImVec4 renk = c.molada ? ImVec4(0.85f, 0.50f, 0.10f, 1.0f) : ImVec4(0.18f, 0.62f, 0.31f, 1.0f);
        std::wstring d = c.molada ? std::format(L"● {} · {} dk", c.uzunMola ? L"Uzun molada" : L"Molada", c.moladaGecenDk)
                                  : std::format(L"● Çalışıyorsun · bu oturum {}", util::SureMetni(c.calismaDk));
        std::string s = util::Daralt(d);
        ImGui::TextColored(renk, "%s", s.c_str());
    }

    std::wstring pazartesi = util::BuHaftaninPazartesisi();
    int hafta = 0;
    for (auto& [tarih, g] : veri)
        if (tarih >= pazartesi && tarih <= bugun) hafta += g.dk;

    const int N = 14;
    struct Gun {
        SYSTEMTIME st;
        GunVerisi g;
    };
    std::vector<Gun> gunler;
    int top14 = 0, calisilan = 0, enCok = 240;   // grafik en az 4 saate gore olceklenir
    for (int i = N - 1; i >= 0; i--) {
        Gun gn{};
        gn.st = util::GunEkle(simdi, -i);
        if (auto it = veri.find(util::TarihMetni(gn.st)); it != veri.end()) gn.g = it->second;
        top14 += gn.g.dk;
        if (gn.g.dk > 0) calisilan++;
        enCok = std::max(enCok, gn.g.dk);
        gunler.push_back(gn);
    }

    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.38f, 0.40f, 0.44f, 1.0f));
    Yazi(L"Bu hafta: " + util::SureMetni(hafta));
    std::wstring s14 = L"Son 14 gün: " + util::SureMetni(top14);
    if (calisilan)
        s14 += L"  ·  çalıştığın günlerde ortalama " + util::SureMetni((int)std::lround((double)top14 / calisilan));
    Yazi(s14);
    ImGui::PopStyleColor();
    ImGui::Dummy(ImVec2(0, 6 * olcek_));

    // Son 14 gunun cubuk grafigi
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 p0 = ImGui::GetCursorScreenPos();
    float genislik = ImGui::GetContentRegionAvail().x;
    float ara = 6 * olcek_;
    float barW = (genislik - ara * (N - 1)) / N;
    float barH = 130 * olcek_;
    float satirY = ImGui::GetTextLineHeight();
    float ustY = p0.y + satirY + 4 * olcek_;
    float yuvarlak = 4 * olcek_;
    int uzerinde = -1;
    for (int i = 0; i < N; i++) {
        const Gun& gn = gunler[i];
        float x = p0.x + i * (barW + ara);
        bool bugunMu = (i == N - 1);
        dl->AddRectFilled(ImVec2(x, ustY), ImVec2(x + barW, ustY + barH), Renk(238, 241, 245), yuvarlak);
        if (gn.g.dk > 0) {
            float h = std::max(2.0f, barH * std::min(1.0f, (float)gn.g.dk / enCok));
            dl->AddRectFilled(ImVec2(x, ustY + barH - h), ImVec2(x + barW, ustY + barH),
                              bugunMu ? Renk(46, 158, 79) : Renk(74, 134, 197), yuvarlak);
            std::string deger = std::format("{}:{:02}", gn.g.dk / 60, gn.g.dk % 60);
            ImVec2 ts = ImGui::CalcTextSize(deger.c_str());
            dl->AddText(ImVec2(x + (barW - ts.x) / 2, ustY + barH - h - ts.y - 2 * olcek_),
                        bugunMu ? Renk(30, 123, 52) : Renk(70, 70, 70), deger.c_str());
        }
        std::string ad = util::Daralt(util::GunKisaAdi(gn.st.wDayOfWeek));
        std::string no = std::to_string(gn.st.wDay);
        ImVec2 ta = ImGui::CalcTextSize(ad.c_str());
        ImVec2 tn = ImGui::CalcTextSize(no.c_str());
        ImU32 yr = bugunMu ? Renk(30, 123, 52) : Renk(95, 95, 95);
        dl->AddText(ImVec2(x + (barW - ta.x) / 2, ustY + barH + 4 * olcek_), yr, ad.c_str());
        dl->AddText(ImVec2(x + (barW - tn.x) / 2, ustY + barH + 4 * olcek_ + satirY), yr, no.c_str());
        ImVec2 fare = io.MousePos;
        if (fare.x >= x && fare.x < x + barW && fare.y >= ustY && fare.y < ustY + barH) uzerinde = i;
    }
    ImGui::Dummy(ImVec2(genislik, (ustY - p0.y) + barH + 4 * olcek_ + 2 * satirY + 6 * olcek_));
    if (uzerinde >= 0) {
        const Gun& gn = gunler[uzerinde];
        ImGui::BeginTooltip();
        Yazi(std::format(L"{:02}.{:02}.{} {}", gn.st.wDay, gn.st.wMonth, gn.st.wYear, util::GunKisaAdi(gn.st.wDayOfWeek)));
        Yazi(L"Çalışma: " + util::SureMetni(gn.g.dk));
        Yazi(std::format(L"Pomodoro: {}   Mola: {}", gn.g.pomo, util::SureMetni(gn.g.mola)));
        ImGui::EndTooltip();
    }

    // Gun gun tablo (yeniden eskiye)
    float altYuk = ImGui::GetFrameHeightWithSpacing() + ImGui::GetStyle().ItemSpacing.y;
    float tabloYuk = std::max(120 * olcek_, ImGui::GetContentRegionAvail().y - altYuk);
    ImGuiTableFlags tf = ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersOuter | ImGuiTableFlags_BordersInnerH |
                         ImGuiTableFlags_ScrollY | ImGuiTableFlags_SizingStretchProp;
    if (ImGui::BeginTable("gunler", 6, tf, ImVec2(0, tabloYuk))) {
        ImGui::TableSetupScrollFreeze(0, 1);
        ImGui::TableSetupColumn("Tarih", 0, 1.25f);
        ImGui::TableSetupColumn("Gün", 0, 0.6f);
        ImGui::TableSetupColumn("Çalışma", 0, 1.2f);
        ImGui::TableSetupColumn("Pomodoro", 0, 0.9f);
        ImGui::TableSetupColumn("Mola", 0, 0.9f);
        ImGui::TableSetupColumn("Kaçma", 0, 0.7f);
        ImGui::TableHeadersRow();
        for (auto it = veri.rbegin(); it != veri.rend(); ++it) {
            const GunVerisi& g = it->second;
            if (g.dk == 0 && g.pomo == 0) continue;
            SYSTEMTIME st{};
            bool gecerli = util::TarihCoz(it->first, st);
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            Yazi(gecerli ? std::format(L"{:02}.{:02}.{}", st.wDay, st.wMonth, st.wYear) : it->first);
            ImGui::TableNextColumn();
            Yazi(gecerli ? std::wstring(util::GunKisaAdi(st.wDayOfWeek)) : std::wstring());
            ImGui::TableNextColumn();
            Yazi(util::SureMetni(g.dk));
            ImGui::TableNextColumn();
            Yazi(std::to_wstring(g.pomo));
            ImGui::TableNextColumn();
            Yazi(util::SureMetni(g.mola));
            ImGui::TableNextColumn();
            Yazi(std::to_wstring(g.kacma));
        }
        ImGui::EndTable();
    }

    if (ImGui::Button("Yenile")) veri_ = b_.veri();
    ImGui::SameLine();
    if (ImGui::Button("Günlük dosyasını aç")) b_.gunlukAc();
    ImGui::SameLine();
    if (ImGui::Button("Ayarları aç")) b_.ayarlariAc();

    ImGui::End();
}
