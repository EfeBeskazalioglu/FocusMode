#include "istatistik.h"

#include "kitaplar.h"

#include <d3d11.h>
#include <dwmapi.h>
#include <shlobj.h>

#include <algorithm>
#include <cmath>
#include <format>
#include <vector>

#define IMGUI_DEFINE_MATH_OPERATORS
#include "imgui.h"
#include "imgui_internal.h"   // TableGetHoveredRow
#include "imgui_impl_dx11.h"
#include "imgui_impl_win32.h"
#include "arayuz.h"
#include "liste.h"
#include "masaustu.h"
#include "util.h"

#ifndef CALISMA_MODU_SURUM
#define CALISMA_MODU_SURUM "dev"
#endif

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

Tema gTema;

namespace {

const wchar_t* SINIF = L"CalismaModuIstatistik";

// ------------------------------------------------------------------ DirectX 11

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

// ------------------------------------------------------------------ Tema

ImVec4 Hex(uint32_t rgb, float a = 1.0f) {
    return ImVec4(((rgb >> 16) & 0xFF) / 255.0f, ((rgb >> 8) & 0xFF) / 255.0f, (rgb & 0xFF) / 255.0f, a);
}

COLORREF RefRenk(const ImVec4& v) {
    return RGB((int)(v.x * 255.0f + 0.5f), (int)(v.y * 255.0f + 0.5f), (int)(v.z * 255.0f + 0.5f));
}

// Windows'un acik/koyu temasina ve vurgu rengine uyar
Tema TemaOlustur() {
    Tema t;
    t.koyu = util::KoyuTema();
    COLORREF v = util::VurguRengi();
    ImVec4 vurgu = Hex(((uint32_t)GetRValue(v) << 16) | ((uint32_t)GetGValue(v) << 8) | GetBValue(v));
    if (t.koyu) {
        t.arka = Hex(0x17181C);
        t.kart = Hex(0x202227);
        t.kenar = Hex(0x2E3138);
        t.yazi = Hex(0xE8EAED);
        t.soluk = Hex(0x9AA0AA);
        t.silik = Hex(0x6B717C);
        t.vurgu = Karistir(vurgu, ImVec4(1, 1, 1, 1), 0.25f);
        t.yesil = Hex(0x3CC47A);
        t.turuncu = Hex(0xF2A03D);
        t.domates = Hex(0xF06A52);
        t.cubukArka = Hex(0x2A2D34);
    } else {
        t.arka = Hex(0xF4F5F7);
        t.kart = Hex(0xFFFFFF);
        t.kenar = Hex(0xE3E6EB);
        t.yazi = Hex(0x1A1C20);
        t.soluk = Hex(0x646B76);
        t.silik = Hex(0x9AA1AC);
        t.vurgu = vurgu;
        t.yesil = Hex(0x1F9D55);
        t.turuncu = Hex(0xE07B0A);
        t.domates = Hex(0xE5533D);
        t.cubukArka = Hex(0xEEF1F5);
    }
    return t;
}

// ------------------------------------------------------------------ Metin yardimcilari

// Tablo hucresinde saga yasli metin
void SagaYasli(const std::string& s, const ImVec4& renk) {
    float w = ImGui::CalcTextSize(s.c_str()).x;
    float bosluk = ImGui::GetContentRegionAvail().x - w;
    if (bosluk > 0) ImGui::SetCursorPosX(ImGui::GetCursorPosX() + bosluk);
    RenkliYazi(renk, s);
}

std::string SaatDk(int dk) { return std::format("{}:{:02}", dk / 60, dk % 60); }

const char* AY_ADLARI[] = {"Oca", "Şub", "Mar", "Nis", "May", "Haz", "Tem", "Ağu", "Eyl", "Eki", "Kas", "Ara"};

}  // namespace

// ============================================================== Pencere yasam dongusu

void IstatistikPenceresi::Ayarla(HINSTANCE inst, HICON ikon, Baglanti b) {
    inst_ = inst;
    ikon_ = ikon;
    b_ = std::move(b);
}

void IstatistikPenceresi::Ac() {
    if (hwnd_) {
        VeriYenile();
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

    gTema = TemaOlustur();
    olcek_ = GetDpiForSystem() / 96.0f;
    int gen = (int)(600 * olcek_), yuk = (int)(866 * olcek_);  // +46: sekme cubugu
    RECT is{};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &is, 0);
    yuk = std::min(yuk, (int)(is.bottom - is.top) - (int)(20 * olcek_));
    hwnd_ = CreateWindowExW(0, SINIF, L"Çalışma İstatistikleri", WS_OVERLAPPEDWINDOW,
                            is.left + (is.right - is.left - gen) / 2, is.top + (is.bottom - is.top - yuk) / 2, gen,
                            yuk, nullptr, nullptr, inst_, this);
    if (!hwnd_) return;

    // Baslik cubugu pencereyle ayni renkte olsun (Windows 11)
    BOOL koyu = gTema.koyu ? TRUE : FALSE;
    DwmSetWindowAttribute(hwnd_, DWMWA_USE_IMMERSIVE_DARK_MODE, &koyu, sizeof(koyu));
    COLORREF baslikRengi = RefRenk(gTema.arka), yaziRengi = RefRenk(gTema.yazi), kenarRengi = RefRenk(gTema.kenar);
    DwmSetWindowAttribute(hwnd_, DWMWA_CAPTION_COLOR, &baslikRengi, sizeof(baslikRengi));
    DwmSetWindowAttribute(hwnd_, DWMWA_TEXT_COLOR, &yaziRengi, sizeof(yaziRengi));
    DwmSetWindowAttribute(hwnd_, DWMWA_BORDER_COLOR, &kenarRengi, sizeof(kenarRengi));

    if (!CihazOlustur(hwnd_)) {
        CihazBirak();
        DestroyWindow(hwnd_);
        hwnd_ = nullptr;
        MessageBoxW(nullptr, L"DirectX 11 başlatılamadı.", L"FocusMode", MB_ICONERROR);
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

    VeriYenile();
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
    govde_ = baslik_ = orta_ = buyuk_ = etiket_ = nullptr;
    ayarSayfasi_ = false;
    taslak_.reset();
    gun_.reset();
    gunAcilacak_ = false;
    DestroyWindow(h);
    SetProcessWorkingSetSize(GetCurrentProcess(), (SIZE_T)-1, (SIZE_T)-1);   // pencere icin kullanilan bellegi birak
}

void IstatistikPenceresi::Kare() {
    if (!hwnd_) return;
    if (kapat_) {
        Kapat();
        return;
    }
    if (IsIconic(hwnd_)) return;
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

    const float temizle[4] = {gTema.arka.x, gTema.arka.y, gTema.arka.z, 1.0f};
    gBaglam->OMSetRenderTargets(1, &gHedef, nullptr);
    gBaglam->ClearRenderTargetView(gHedef, temizle);
    ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
    gZincir->Present(1, 0);
}

// Ana dongu bir sonraki kareden once en fazla bu kadar mesaj bekler.
// Ondeyken her kare cizilir (vsync); arkadayken sadece bir sey olunca, oturum aciksa saniyede bir de
// (suresi ilerlesin), degilse yarim dakikada bir (gun degisirse); simge durumundayken hic.
DWORD IstatistikPenceresi::Bekleme() const {
    if (!hwnd_ || kapat_) return 0;
    if (IsIconic(hwnd_)) return INFINITE;
    if (GetForegroundWindow() == hwnd_) return 0;
    return (b_.canli && b_.canli().aktif) ? 1000 : 30000;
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
            mm->ptMinTrackSize.x = (LONG)(520 * o);
            mm->ptMinTrackSize.y = (LONG)(600 * o);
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

// ============================================================== Stil ve fontlar

void IstatistikPenceresi::Stil() {
    const Tema& T = gTema;
    if (T.koyu)
        ImGui::StyleColorsDark();
    else
        ImGui::StyleColorsLight();
    ImGuiStyle& s = ImGui::GetStyle();
    s.WindowPadding = ImVec2(22, 20);
    s.FramePadding = ImVec2(12, 6);
    s.ItemSpacing = ImVec2(10, 10);
    s.ItemInnerSpacing = ImVec2(6, 6);
    s.CellPadding = ImVec2(6, 7);
    s.WindowRounding = 0;
    s.ChildRounding = 10;
    s.FrameRounding = 7;
    s.PopupRounding = 8;
    s.GrabRounding = 6;
    s.ScrollbarRounding = 6;
    s.ScrollbarSize = 10;
    s.WindowBorderSize = 0;
    s.ChildBorderSize = 1;
    s.PopupBorderSize = 1;
    s.FrameBorderSize = 0;

    ImVec4* c = s.Colors;
    c[ImGuiCol_WindowBg] = T.arka;
    c[ImGuiCol_ChildBg] = T.kart;
    c[ImGuiCol_PopupBg] = T.kart;
    c[ImGuiCol_Border] = T.kenar;
    c[ImGuiCol_Text] = T.yazi;
    c[ImGuiCol_TextDisabled] = T.silik;
    c[ImGuiCol_Button] = T.kart;
    c[ImGuiCol_ButtonHovered] = Karistir(T.kart, T.vurgu, 0.10f);
    c[ImGuiCol_ButtonActive] = Karistir(T.kart, T.vurgu, 0.20f);
    c[ImGuiCol_TableHeaderBg] = T.kart;
    c[ImGuiCol_TableBorderLight] = T.kenar;
    c[ImGuiCol_TableBorderStrong] = T.kenar;
    c[ImGuiCol_TableRowBg] = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_TableRowBgAlt] = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_ScrollbarBg] = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_ScrollbarGrab] = T.kenar;
    c[ImGuiCol_ScrollbarGrabHovered] = Karistir(T.kenar, T.soluk, 0.3f);
    c[ImGuiCol_ScrollbarGrabActive] = Karistir(T.kenar, T.soluk, 0.5f);
    c[ImGuiCol_NavHighlight] = T.vurgu;
    // Girdi alanlari, onay kutulari, acilir listeler (ayarlar sayfasi)
    c[ImGuiCol_FrameBg] = Karistir(T.kart, T.kenar, T.koyu ? 0.7f : 0.5f);
    c[ImGuiCol_FrameBgHovered] = Karistir(T.kart, T.kenar, 1.0f);
    c[ImGuiCol_FrameBgActive] = Karistir(T.kenar, T.vurgu, 0.15f);
    c[ImGuiCol_CheckMark] = T.vurgu;
    c[ImGuiCol_Header] = Karistir(T.kart, T.vurgu, 0.22f);
    c[ImGuiCol_HeaderHovered] = Karistir(T.kart, T.vurgu, 0.12f);
    c[ImGuiCol_HeaderActive] = Karistir(T.kart, T.vurgu, 0.28f);
    c[ImGuiCol_TextSelectedBg] = Karistir(T.kart, T.vurgu, 0.40f);
    // Sekmeler: secili sekme kart renginde, ustunde vurgu renginde ince cizgi
    s.TabRounding = 6;
    c[ImGuiCol_Tab] = T.arka;
    c[ImGuiCol_TabHovered] = Karistir(T.arka, T.vurgu, 0.12f);
    c[ImGuiCol_TabSelected] = T.kart;
    c[ImGuiCol_TabSelectedOverline] = T.vurgu;
    c[ImGuiCol_TabDimmed] = T.arka;
    c[ImGuiCol_TabDimmedSelected] = T.kart;
    s.ScaleAllSizes(olcek_);
}

void IstatistikPenceresi::Fontlar() {
    ImGuiIO& io = ImGui::GetIO();
    // Latin-1 + Latin Extended-A (ğ, ş, ı, İ...) + noktalama + yuvarlak isaret
    static const ImWchar araliklar[] = {0x0020, 0x00FF, 0x0100, 0x017F, 0x2010, 0x2027, 0x2190, 0x2193, 0x25CF, 0x25CF, 0};
    std::string klasor;
    PWSTR yol = nullptr;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Fonts, 0, nullptr, &yol))) {
        klasor = util::Daralt(yol);
        CoTaskMemFree(yol);
    }
    auto yukle = [&](const char* dosya, float boy) -> ImFont* {
        std::string tam = klasor + "\\" + dosya;
        if (klasor.empty() || !util::DosyaVar(util::Genislet(tam))) return nullptr;
        ImFontConfig cfg;
        cfg.OversampleH = 2;
        return io.Fonts->AddFontFromFileTTF(tam.c_str(), std::round(boy * olcek_), &cfg, araliklar);
    };
    govde_ = yukle("segoeui.ttf", 15.5f);   // ilk eklenen font varsayilan olur
    if (!govde_) {
        ImFontConfig cfg;
        cfg.SizePixels = std::round(13.0f * olcek_);
        govde_ = io.Fonts->AddFontDefault(&cfg);
    }
    baslik_ = yukle("seguisb.ttf", 15.5f);
    orta_ = yukle("seguisb.ttf", 24.0f);
    buyuk_ = yukle("seguisb.ttf", 40.0f);
    etiket_ = yukle("segoeui.ttf", 12.5f);
    if (!baslik_) baslik_ = govde_;
    if (!orta_) orta_ = govde_;
    if (!buyuk_) buyuk_ = govde_;
    if (!etiket_) etiket_ = govde_;
}

// ============================================================== Ciz() yardimcilari

bool IstatistikPenceresi::KartBasla(const char* id, float genislik, float yukseklik) {
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(18 * olcek_, 16 * olcek_));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(8 * olcek_, 6 * olcek_));
    ImGuiChildFlags f = ImGuiChildFlags_Borders | ImGuiChildFlags_AlwaysUseWindowPadding;
    if (yukseklik <= 0.0f) f |= ImGuiChildFlags_AutoResizeY;
    return ImGui::BeginChild(id, ImVec2(genislik, yukseklik), f, ImGuiWindowFlags_NoScrollbar);
}

void IstatistikPenceresi::KartBitir() {
    ImGui::EndChild();
    ImGui::PopStyleVar(2);
}

void IstatistikPenceresi::Etiket(const char* yazi) {
    ImGui::PushFont(etiket_);
    RenkliYazi(gTema.soluk, yazi);
    ImGui::PopFont();
}

// Renkli, yuvarlak kenarli durum etiketi:  ● Calisiyorsun
void IstatistikPenceresi::Hap(const std::string& yazi, const ImVec4& renk) {
    float o = olcek_;
    ImGui::PushFont(baslik_);
    ImVec2 ts = ImGui::CalcTextSize(yazi.c_str());
    ImVec2 p = ImGui::GetCursorScreenPos();
    float padX = 10 * o, padY = 4 * o, nokta = 3.5f * o, ara = 7 * o;
    ImVec2 boyut(padX * 2 + nokta * 2 + ara + ts.x, padY * 2 + ts.y);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(p, p + boyut, Renk(renk, gTema.koyu ? 0.18f : 0.12f), boyut.y / 2);
    dl->AddCircleFilled(ImVec2(p.x + padX + nokta, p.y + boyut.y / 2), nokta, Renk(renk));
    dl->AddText(ImVec2(p.x + padX + nokta * 2 + ara, p.y + padY), Renk(renk), yazi.c_str());
    ImGui::Dummy(boyut);
    ImGui::PopFont();
}

void IstatistikPenceresi::IlerlemeCubugu(float oran, const ImVec4& renk) {
    float h = 8 * olcek_;
    ImVec2 p = ImGui::GetCursorScreenPos();
    float w = ImGui::GetContentRegionAvail().x;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(p, ImVec2(p.x + w, p.y + h), Renk(gTema.cubukArka), h / 2);
    oran = std::clamp(oran, 0.0f, 1.0f);
    if (oran > 0.0f) dl->AddRectFilled(p, ImVec2(p.x + std::max(h, w * oran), p.y + h), Renk(renk), h / 2);
    ImGui::Dummy(ImVec2(w, h));
}

bool IstatistikPenceresi::SadeDugme(const char* yazi) {
    ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 1.0f);
    ImGui::PushStyleColor(ImGuiCol_Border, gTema.kenar);
    bool basildi = ImGui::Button(yazi);
    ImGui::PopStyleColor();
    ImGui::PopStyleVar();
    return basildi;
}

bool IstatistikPenceresi::DoluDugme(const char* yazi, const ImVec4& renk) {
    ImGui::PushStyleColor(ImGuiCol_Button, renk);
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, Karistir(renk, ImVec4(1, 1, 1, 1), 0.12f));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, Karistir(renk, ImVec4(0, 0, 0, 1), 0.12f));
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1, 1, 1, 1));
    bool basildi = ImGui::Button(yazi);
    ImGui::PopStyleColor(4);
    return basildi;
}

void IstatistikPenceresi::KisayolIpucu(const std::wstring& tus) {
    if (!tus.empty() && ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort))
        ImGui::SetTooltip("%s", ("Kısayol: " + U8(tus)).c_str());
}

// Oturum kartinin alt satiri: Mola / Dersi degistir ... Bitir.
// Komutlar mesaj olarak gonderilir; bildirim, ozet kutusu ve masaustu gecisi kare bittikten sonra islenir.
void IstatistikPenceresi::OturumDugmeleri(const CanliDurum& c) {
    const Tema& T = gTema;
    Ayarlar a = b_.ayarlar ? b_.ayarlar() : Ayarlar{};
    auto gonder = [&](OturumKomutu k) {
        if (b_.komut) b_.komut(k);
    };
    ImGui::Dummy(ImVec2(0, 4 * olcek_));
    if (c.molada) {
        if (DoluDugme("Çalışmaya dön", T.yesil)) gonder(OturumKomutu::Mola);
    } else {
        if (DoluDugme("Mola ver", T.turuncu)) gonder(OturumKomutu::Mola);
    }
    KisayolIpucu(a.molaTusu);
    if (!c.molada && !dersler_.empty()) {
        ImGui::SameLine();
        if (SadeDugme("Dersi değiştir")) gonder(OturumKomutu::Ders);
    }
    const char* bitir = "Bitir";
    float w = ImGui::CalcTextSize(bitir).x + ImGui::GetStyle().FramePadding.x * 2;
    ImGui::SameLine();
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + std::max(0.0f, ImGui::GetContentRegionAvail().x - w));
    if (SadeDugme(bitir)) gonder(OturumKomutu::Bitir);
    KisayolIpucu(a.bitirTusu);
}

// ============================================================== Ana cizim

void IstatistikPenceresi::OzetSekmesi() {
    const Tema& T = gTema;
    const float o = olcek_;
    ImGuiIO& io = ImGui::GetIO();
    ImDrawList* dl = ImGui::GetWindowDrawList();

    // ---------------- Veriler: gunluk + acik oturum
    SYSTEMTIME simdi = util::YerelSimdi();
    std::wstring bugun = util::TarihMetni(simdi);
    std::wstring dun = util::TarihMetni(util::GunEkle(simdi, -1));
    std::map<std::wstring, GunVerisi> veri = veri_;
    CanliDurum c = b_.canli();
    if (c.aktif) {
        GunVerisi& g = veri[bugun];
        (OkumaMi(c.ders) ? g.okuma : g.dk) += c.calismaDk;
        g.mola += c.molaDk;
        g.pomo += c.pomodoro;
        g.kacma += c.kacma;
    }
    GunVerisi bg;
    if (auto it = veri.find(bugun); it != veri.end()) bg = it->second;

    std::wstring pazartesi = util::BuHaftaninPazartesisi();
    int hafta = 0, haftaGun = 0, haftaPomo = 0, haftaOkuma = 0, haftaOkumaGun = 0;
    bool okumaVar = false;   // hic okuma kaydi yoksa okuma karti ve sutunu cikmaz
    for (auto& [tarih, g] : veri) {
        if (tarih >= pazartesi && tarih <= bugun) {
            hafta += g.dk;
            haftaPomo += g.pomo;
            if (g.dk > 0) haftaGun++;
            haftaOkuma += g.okuma;
            if (g.okuma > 0) haftaOkumaGun++;
        }
        if (g.okuma > 0) okumaVar = true;
    }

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
    int ortalama = calisilan ? (int)std::lround((double)top14 / calisilan) : 0;

    const float genislik = ImGui::GetContentRegionAvail().x;
    const float sutunAra = ImGui::GetStyle().ItemSpacing.x;

    // ---------------- Bugun
    Etiket("BUGÜN");
    ImVec2 heroP = ImGui::GetCursorScreenPos();
    ImGui::PushFont(buyuk_);
    Yazi(U8(util::SureMetni(bg.dk)));
    ImGui::PopFont();
    float heroH = ImGui::GetItemRectSize().y;
    if (bg.okuma > 0) {   // okuma, buyuk sayinin yaninda ve ayni taban cizgisinde
        std::string yazi = "+ " + U8(util::SureMetni(bg.okuma)) + " okuma";
        dl->AddText(govde_, govde_->FontSize,
                    ImVec2(ImGui::GetItemRectMax().x + 12 * o,
                           heroP.y + (buyuk_->Ascent - govde_->Ascent)),
                    Renk(T.soluk), yazi.c_str());
    }
    {
        // Sag tarafta tamamlanan pomodorolar: ● ● ● ...
        float sag = heroP.x + genislik;
        float r = 5.5f * o, ara = 15.0f * o;
        float y = heroP.y + heroH * 0.42f;
        int gosterilen = std::min(bg.pomo, 12);
        for (int i = 0; i < gosterilen; i++)
            dl->AddCircleFilled(ImVec2(sag - r - i * ara, y), r, Renk(T.domates));
        if (bg.pomo > 12) {
            std::string fazla = std::format("+{}", bg.pomo - 12);
            ImVec2 ts = etiket_->CalcTextSizeA(etiket_->FontSize, FLT_MAX, 0.0f, fazla.c_str());
            dl->AddText(etiket_, etiket_->FontSize, ImVec2(sag - gosterilen * ara - ts.x - 4 * o, y - ts.y / 2),
                        Renk(T.soluk), fazla.c_str());
        }
        std::string alt = bg.pomo > 0 ? std::format("{} pomodoro", bg.pomo) : "henüz pomodoro yok";
        ImVec2 ts = etiket_->CalcTextSizeA(etiket_->FontSize, FLT_MAX, 0.0f, alt.c_str());
        float altY = bg.pomo > 0 ? y + r + 6 * o : y - ts.y / 2;
        dl->AddText(etiket_, etiket_->FontSize, ImVec2(sag - ts.x, altY), Renk(T.soluk), alt.c_str());
    }
    ImGui::Dummy(ImVec2(0, 2 * o));

    // ---------------- Acik oturum
    if (c.aktif) {
        KartBasla("##oturum", genislik);
        float sagKenar = ImGui::GetCursorScreenPos().x + ImGui::GetContentRegionAvail().x;
        ImVec4 renk = c.molada ? T.turuncu : T.yesil;
        std::string durum = c.molada ? (c.uzunMola ? "Uzun molada" : "Molada")
                            : OkumaMi(c.ders) ? "Okuyorsun" : "Çalışıyorsun";
        if (!c.ders.empty()) durum += " · " + U8(KisaAd(c.ders));
        Hap(durum, renk);
        {
            std::string s = "bu oturum " + U8(util::SureMetni(c.calismaDk));
            ImVec2 ts = ImGui::CalcTextSize(s.c_str());
            ImVec2 hp = ImGui::GetItemRectMin(), hs = ImGui::GetItemRectSize();
            dl = ImGui::GetWindowDrawList();
            dl->AddText(ImVec2(sagKenar - ts.x, hp.y + (hs.y - ts.y) / 2), Renk(T.soluk), s.c_str());
        }
        int hedefDk = c.molada ? c.molaHedefDk : c.pomodoroHedefDk;
        if (hedefDk > 0) {
            int gecenSn = c.molada ? c.moladaGecenSn : c.kesintisizSn;
            int gecenDk = gecenSn / 60;
            bool doldu = gecenDk >= hedefDk;
            std::string sol = c.molada ? (c.uzunMola ? "Uzun mola" : "Mola")
                                       : std::format("{}. pomodoro", c.siradakiPomodoro);
            if (doldu) sol += c.molada ? " · dönmeye hazırsın" : " · mola zamanı";
            std::string sagYazi = std::format("{} / {} dk", gecenDk, hedefDk);
            ImGui::Dummy(ImVec2(0, 2 * o));
            ImVec2 p = ImGui::GetCursorScreenPos();
            RenkliYazi(T.yazi, sol);
            ImVec2 ts = ImGui::CalcTextSize(sagYazi.c_str());
            dl->AddText(ImVec2(sagKenar - ts.x, p.y), Renk(T.soluk), sagYazi.c_str());
            IlerlemeCubugu(hedefDk > 0 ? gecenSn / (hedefDk * 60.0f) : 0.0f,
                           (!c.molada && doldu) ? T.turuncu : renk);
        }
        OturumDugmeleri(c);
        KartBitir();
    } else {
        KartBasla("##oturum", genislik);
        ImGui::PushFont(etiket_);
        float satirH = ImGui::GetFrameHeight();
        float y = ImGui::GetCursorPosY();
        ImGui::SetCursorPosY(y + (satirH - ImGui::GetTextLineHeight()) / 2);
        RenkliYazi(T.soluk, "Şu an oturum açık değil.");
        ImGui::PopFont();
        const char* yazi = "Çalışmaya başla";
        float w = ImGui::CalcTextSize(yazi).x + ImGui::GetStyle().FramePadding.x * 2;
        ImGui::SameLine();
        ImGui::SetCursorPosY(y);
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + std::max(0.0f, ImGui::GetContentRegionAvail().x - w));
        if (DoluDugme(yazi, T.vurgu) && b_.komut) b_.komut(OturumKomutu::Baslat);
        KisayolIpucu(b_.ayarlar ? b_.ayarlar().baslatTusu : L"");
        KartBitir();
    }

    // ---------------- Bu hafta / okuma / gunluk ortalama
    {
        float kartW = okumaVar ? (genislik - sutunAra * 2) / 3 : (genislik - sutunAra) / 2;
        KartBasla("##hafta", kartW);
        Etiket("BU HAFTA");
        ImGui::PushFont(orta_);
        Yazi(U8(util::SureMetni(hafta)));
        ImGui::PopFont();
        ImGui::PushFont(etiket_);
        RenkliYazi(T.soluk, haftaGun ? std::format("{} gün · {} pomodoro", haftaGun, haftaPomo) : "bu hafta henüz yok");
        ImGui::PopFont();
        KartBitir();

        if (okumaVar) {
            ImGui::SameLine();
            KartBasla("##okuma", kartW);
            Etiket("OKUMA");
            ImGui::PushFont(orta_);
            Yazi(U8(util::SureMetni(haftaOkuma)));
            ImGui::PopFont();
            ImGui::PushFont(etiket_);
            RenkliYazi(T.soluk, haftaOkumaGun ? std::format("bu hafta {} gün", haftaOkumaGun) : "bu hafta henüz yok");
            ImGui::PopFont();
            KartBitir();
        }

        ImGui::SameLine();
        KartBasla("##ortalama", kartW);
        Etiket("GÜNLÜK ORTALAMA");
        ImGui::PushFont(orta_);
        Yazi(calisilan ? U8(util::SureMetni(ortalama)) : "—");
        ImGui::PopFont();
        ImGui::PushFont(etiket_);
        RenkliYazi(T.soluk, okumaVar ? "çalışma · son 14 gün" : "son 14 günde çalıştığın günler");
        ImGui::PopFont();
        KartBitir();
    }

    // ---------------- Son 14 gun grafigi
    KartBasla("##grafik", genislik);
    {
        dl = ImGui::GetWindowDrawList();
        float icGen = ImGui::GetContentRegionAvail().x;
        ImVec2 bp = ImGui::GetCursorScreenPos();
        ImGui::PushFont(baslik_);
        Yazi("Son 14 gün");
        ImGui::PopFont();
        if (calisilan) {
            std::string s = "ort. " + SaatDk(ortalama);
            ImGui::PushFont(etiket_);
            ImVec2 ts = ImGui::CalcTextSize(s.c_str());
            ImGui::PopFont();
            float baslikH = ImGui::GetItemRectSize().y;
            dl->AddText(etiket_, etiket_->FontSize, ImVec2(bp.x + icGen - ts.x, bp.y + (baslikH - ts.y) / 2),
                        Renk(T.soluk), s.c_str());
        }
        ImGui::Dummy(ImVec2(0, 4 * o));

        ImVec2 p0 = ImGui::GetCursorScreenPos();
        float ara = 7 * o;
        float barW = (icGen - ara * (N - 1)) / N;
        float barH = 120 * o;
        float etiketH = etiket_->FontSize;
        float ustY = p0.y + etiketH + 6 * o;
        float yuvarlak = std::min(6 * o, barW / 2);
        ImVec2 fare = io.MousePos;
        int uzerinde = -1;

        for (int i = 0; i < N; i++) {
            const Gun& gn = gunler[i];
            float x = p0.x + i * (barW + ara);
            bool bugunMu = (i == N - 1);
            bool hover = fare.x >= x && fare.x < x + barW && fare.y >= p0.y && fare.y < ustY + barH + 2 * etiketH;
            if (hover) uzerinde = i;
            dl->AddRectFilled(ImVec2(x, ustY), ImVec2(x + barW, ustY + barH), Renk(T.cubukArka), yuvarlak);
            if (gn.g.dk > 0) {
                float h = std::max(yuvarlak * 2, barH * std::min(1.0f, (float)gn.g.dk / enCok));
                ImVec4 r = bugunMu ? T.yesil : T.vurgu;
                if (hover) r = Karistir(r, T.koyu ? ImVec4(1, 1, 1, 1) : ImVec4(0, 0, 0, 1), 0.15f);
                dl->AddRectFilled(ImVec2(x, ustY + barH - h), ImVec2(x + barW, ustY + barH), Renk(r), yuvarlak);
                std::string deger = SaatDk(gn.g.dk);
                ImVec2 ts = etiket_->CalcTextSizeA(etiket_->FontSize, FLT_MAX, 0.0f, deger.c_str());
                dl->AddText(etiket_, etiket_->FontSize, ImVec2(x + (barW - ts.x) / 2, ustY + barH - h - ts.y - 3 * o),
                            Renk(bugunMu ? T.yesil : T.soluk), deger.c_str());
            }
            std::string ad = U8(util::GunKisaAdi(gn.st.wDayOfWeek));
            std::string no = std::to_string(gn.st.wDay);
            ImU32 yr = Renk(bugunMu ? T.yesil : (hover ? T.yazi : T.silik));
            ImVec2 ta = etiket_->CalcTextSizeA(etiket_->FontSize, FLT_MAX, 0.0f, ad.c_str());
            ImVec2 tn = etiket_->CalcTextSizeA(etiket_->FontSize, FLT_MAX, 0.0f, no.c_str());
            dl->AddText(etiket_, etiket_->FontSize, ImVec2(x + (barW - ta.x) / 2, ustY + barH + 6 * o), yr, ad.c_str());
            dl->AddText(etiket_, etiket_->FontSize, ImVec2(x + (barW - tn.x) / 2, ustY + barH + 6 * o + etiketH), yr,
                        no.c_str());
        }

        // Ortalama cizgisi (kesik)
        if (calisilan) {
            float y = std::round(ustY + barH - barH * std::min(1.0f, (float)ortalama / enCok)) + 0.5f;
            float x0 = p0.x, x1 = p0.x + icGen, parca = 5 * o, bosluk = 4 * o;
            for (float x = x0; x < x1; x += parca + bosluk)
                dl->AddLine(ImVec2(x, y), ImVec2(std::min(x + parca, x1), y), Renk(T.soluk, 0.55f), 1.0f * o);
        }
        ImGui::Dummy(ImVec2(icGen, (ustY - p0.y) + barH + 6 * o + 2 * etiketH));

        if (uzerinde >= 0) {
            const Gun& gn = gunler[uzerinde];
            ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(12 * o, 10 * o));
            ImGui::BeginTooltip();
            ImGui::PushFont(baslik_);
            Yazi(std::format("{} {} · {}", gn.st.wDay, AY_ADLARI[(gn.st.wMonth + 11) % 12],
                             U8(util::GunKisaAdi(gn.st.wDayOfWeek))));
            ImGui::PopFont();
            Yazi(U8(util::SureMetni(gn.g.dk)) + " çalışma");
            if (gn.g.okuma > 0) Yazi(U8(util::SureMetni(gn.g.okuma)) + " okuma");
            RenkliYazi(T.soluk, std::format("{} pomodoro · {} mola", gn.g.pomo, U8(util::SureMetni(gn.g.mola))));
            ImGui::EndTooltip();
            ImGui::PopStyleVar();
        }
    }
    KartBitir();

    // ---------------- Gun gun liste
    float altH = ImGui::GetFrameHeight() + ImGui::GetStyle().ItemSpacing.y;
    float tabloKartH = std::max(150 * o, ImGui::GetContentRegionAvail().y - altH);
    KartBasla("##tablo", genislik, tabloKartH);
    {
        ImGui::PushFont(baslik_);
        Yazi("Günler");
        ImGui::PopFont();
        {
            // Sagda: gecmise oturum ekleme (bilgisayarsiz calisilan sure vb.)
            const char* ekle = "+ Oturum ekle";
            ImGui::PushFont(etiket_);
            float w = ImGui::CalcTextSize(ekle).x;
            ImVec2 bmin = ImGui::GetItemRectMin(), bsize = ImGui::GetItemRectSize();
            ImVec2 geri = ImGui::GetCursorScreenPos();
            ImGui::SetCursorScreenPos(ImVec2(bmin.x + ImGui::GetContentRegionAvail().x - w,
                                             bmin.y + (bsize.y - ImGui::GetTextLineHeight()) / 2));
            ImGui::PushStyleColor(ImGuiCol_TextLink, T.vurgu);
            if (ImGui::TextLink(ekle)) GunDuzenleAc(bugun);
            ImGui::PopStyleColor();
            ImGui::PopFont();
            ImGui::SetCursorScreenPos(geri);
        }
        ImGuiTableFlags tf = ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_ScrollY | ImGuiTableFlags_SizingStretchProp;
        if (ImGui::BeginTable("gunler", okumaVar ? 6 : 5, tf, ImVec2(0, ImGui::GetContentRegionAvail().y))) {
            ImGui::TableSetupScrollFreeze(0, 1);
            ImGui::TableSetupColumn("Tarih", 0, 1.6f);
            ImGui::TableSetupColumn("Çalışma", 0, 1.2f);
            if (okumaVar) ImGui::TableSetupColumn("Okuma", 0, 1.1f);
            ImGui::TableSetupColumn("Pomodoro", 0, 0.9f);
            ImGui::TableSetupColumn("Mola", 0, 0.9f);
            ImGui::TableSetupColumn("Kaçma", 0, 0.7f);

            // Baslik satiri (sayilar saga yasli)
            ImGui::PushFont(etiket_);
            ImGui::TableNextRow(ImGuiTableRowFlags_Headers);
            std::vector<const char*> basliklar = {"TARİH", "ÇALIŞMA", "POMODORO", "MOLA", "KAÇMA"};
            if (okumaVar) basliklar.insert(basliklar.begin() + 2, "OKUMA");
            for (int i = 0; i < (int)basliklar.size(); i++) {
                ImGui::TableSetColumnIndex(i);
                if (i == 0)
                    RenkliYazi(T.silik, basliklar[i]);
                else
                    SagaYasli(basliklar[i], T.silik);
            }
            ImGui::PopFont();

            bool tabloUzerinde = ImGui::IsWindowHovered() && !ImGui::IsAnyItemHovered();
            std::wstring tiklanan;
            for (auto it = veri.rbegin(); it != veri.rend(); ++it) {
                const GunVerisi& g = it->second;
                if (g.dk == 0 && g.okuma == 0 && g.pomo == 0) continue;
                SYSTEMTIME st{};
                bool gecerli = util::TarihCoz(it->first, st);
                bool bugunMu = it->first == bugun;
                std::string tarih;
                if (bugunMu)
                    tarih = "Bugün";
                else if (it->first == dun)
                    tarih = "Dün";
                else if (gecerli)
                    tarih = std::format("{} {} · {}", st.wDay, AY_ADLARI[(st.wMonth + 11) % 12],
                                        U8(util::GunKisaAdi(st.wDayOfWeek)));
                else
                    tarih = U8(it->first);

                ImGui::TableNextRow();
                ImGui::TableSetColumnIndex(0);
                // Satirin tamami tiklanabilir: o gunun oturumlarini duzenle
                if (tabloUzerinde && ImGui::TableGetRowIndex() == ImGui::TableGetHoveredRow()) {
                    ImGui::TableSetBgColor(ImGuiTableBgTarget_RowBg0, Renk(Karistir(T.kart, T.vurgu, 0.10f)));
                    ImGui::SetTooltip("Bu günün oturumlarını düzenle");
                    if (ImGui::IsMouseClicked(ImGuiMouseButton_Left)) tiklanan = it->first;
                }
                if (bugunMu) ImGui::PushFont(baslik_);
                RenkliYazi(bugunMu ? T.yesil : T.yazi, tarih);
                if (bugunMu) ImGui::PopFont();
                int s = 1;
                ImGui::TableSetColumnIndex(s++);
                SagaYasli(g.dk || !g.okuma ? U8(util::SureMetni(g.dk)) : "—", g.dk || !g.okuma ? T.yazi : T.silik);
                if (okumaVar) {
                    ImGui::TableSetColumnIndex(s++);
                    SagaYasli(g.okuma ? U8(util::SureMetni(g.okuma)) : "—", g.okuma ? T.yazi : T.silik);
                }
                ImGui::TableSetColumnIndex(s++);
                SagaYasli(g.pomo ? std::to_string(g.pomo) : "—", g.pomo ? T.yazi : T.silik);
                ImGui::TableSetColumnIndex(s++);
                SagaYasli(g.mola ? U8(util::SureMetni(g.mola)) : "—", g.mola ? T.soluk : T.silik);
                ImGui::TableSetColumnIndex(s);
                SagaYasli(g.kacma ? std::to_string(g.kacma) : "—", g.kacma ? T.soluk : T.silik);
            }
            ImGui::EndTable();
            if (!tiklanan.empty()) GunDuzenleAc(tiklanan);
        }
    }
    KartBitir();

}

// ============================================================== Dersler sekmesi

namespace {

// iki tarih (yyyy-MM-dd) arasindaki gun sayisi; tarih bozuksa -1
int GunFarki(const std::wstring& once, const std::wstring& sonra) {
    SYSTEMTIME a{}, b{};
    FILETIME fa{}, fb{};
    if (!util::TarihCoz(once, a) || !util::TarihCoz(sonra, b)) return -1;
    if (!SystemTimeToFileTime(&a, &fa) || !SystemTimeToFileTime(&b, &fb)) return -1;
    ULARGE_INTEGER ua, ub;
    ua.LowPart = fa.dwLowDateTime;
    ua.HighPart = fa.dwHighDateTime;
    ub.LowPart = fb.dwLowDateTime;
    ub.HighPart = fb.dwHighDateTime;
    long long fark = (long long)ub.QuadPart - (long long)ua.QuadPart;
    return (int)(fark / 864000000000LL);
}

std::string SonCalismaMetni(int gun) {
    if (gun < 0) return {};
    if (gun == 0) return "bugün";
    if (gun == 1) return "dün";
    if (gun < 14) return std::format("{} gün önce", gun);
    if (gun < 60) return std::format("{} hafta önce", gun / 7);
    return std::format("{} ay önce", gun / 30);
}

}  // namespace

void IstatistikPenceresi::DerslerSekmesi() {
    const Tema& T = gTema;
    const float o = olcek_;
    float genislik = ImGui::GetContentRegionAvail().x;
    float altH = ImGui::GetFrameHeight() + ImGui::GetStyle().ItemSpacing.y;
    float kartH = std::max(200 * o, ImGui::GetContentRegionAvail().y - altH);

    SYSTEMTIME simdi = util::YerelSimdi();
    std::wstring bugun = util::TarihMetni(simdi);
    std::wstring baslangic = dersDonemi_ == 0   ? util::BuHaftaninPazartesisi()
                             : dersDonemi_ == 1 ? util::TarihMetni(util::GunEkle(simdi, -29))
                                                : std::wstring();

    // Her ders icin: secili donemdeki sure/pomodoro/gun ve en son calisildigi tarih
    struct Satir {
        std::wstring ad, son;
        int dk = 0, pomo = 0;
        std::vector<std::wstring> gunler;
        bool ayarda = false, simdi = false;   // simdi: acik oturumun dersi
    };
    std::vector<Satir> satirlar;
    auto bul = [&](const std::wstring& ad) -> Satir& {
        for (auto& s : satirlar)
            if (s.ad == ad) return s;
        satirlar.push_back(Satir{ad});
        return satirlar.back();
    };
    for (auto& d : dersler_) bul(d).ayarda = true;
    auto ekle = [&](const std::wstring& ders, const std::wstring& tarih, int dk, int pomo) {
        if (dk <= 0 && pomo <= 0) return;
        Satir& s = bul(ders);
        if (tarih > s.son) s.son = tarih;
        if (tarih < baslangic || tarih > bugun) return;
        s.dk += dk;
        s.pomo += pomo;
        if (std::find(s.gunler.begin(), s.gunler.end(), tarih) == s.gunler.end()) s.gunler.push_back(tarih);
    };
    for (const Kayit& k : kayitlar_) ekle(k.ders, k.tarih, k.dk, k.pomo);
    CanliDurum c = b_.canli();
    if (c.aktif) {
        bul(c.ders).simdi = true;
        ekle(c.ders, bugun, c.calismaDk, c.pomodoro);
    }

    // Ayardaki dersler her zaman gorunur (hic calisilmayan da); digerleri sadece bu donemde sure varsa.
    // Siralama: sureye gore azalan, esitse ayardaki sira; etiketsiz en sonda.
    std::vector<Satir> gorunen;
    for (auto& s : satirlar)
        if ((s.ayarda && !s.ad.empty()) || s.dk > 0 || s.simdi) gorunen.push_back(s);
    std::stable_sort(gorunen.begin(), gorunen.end(), [](const Satir& a, const Satir& b) {
        if (a.ad.empty() != b.ad.empty()) return b.ad.empty();
        return a.dk > b.dk;
    });
    int toplam = 0, okuma = 0, toplamPomo = 0, enCok = 1;   // toplam: okuma dahil
    for (auto& s : gorunen) {
        toplam += s.dk;
        if (OkumaMi(s.ad)) okuma += s.dk;
        toplamPomo += s.pomo;
        enCok = std::max(enCok, s.dk);
    }

    KartBasla("##dersler", genislik, kartH);
    {
        // Baslik ve donem secici
        ImGui::PushFont(baslik_);
        Yazi("Derslere göre");
        ImGui::PopFont();
        const char* donemler[] = {"Bu hafta", "Son 30 gün", "Tümü"};
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(9 * o, 3 * o));
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(4 * o, 0));
        float dugmeW = 0;
        for (const char* d : donemler) dugmeW += ImGui::CalcTextSize(d).x + 18 * o;
        dugmeW += 4 * o * 2;
        float sag = ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x;
        ImGui::SameLine(sag - dugmeW);
        for (int i = 0; i < 3; i++) {
            if (i) ImGui::SameLine();
            bool secili = dersDonemi_ == i;
            ImGui::PushStyleColor(ImGuiCol_Button, secili ? Karistir(T.kart, T.vurgu, 0.22f) : T.kart);
            ImGui::PushStyleColor(ImGuiCol_Text, secili ? T.yazi : T.soluk);
            if (ImGui::Button(donemler[i])) dersDonemi_ = i;
            ImGui::PopStyleColor(2);
        }
        ImGui::PopStyleVar(2);
    }
    ImGui::PushFont(etiket_);
    RenkliYazi(T.soluk, toplam > 0 ? std::format("Toplam {} · {} pomodoro", U8(util::SureMetni(toplam - okuma, okuma)), toplamPomo)
                                   : std::string("Bu dönemde kayıt yok"));
    ImGui::PopFont();
    ImGui::Dummy(ImVec2(0, 4 * o));

    if (gorunen.empty()) {
        ImGui::PushTextWrapPos(0.0f);
        RenkliYazi(T.soluk, "Henüz ders yok. Ayarlarda ders listesi oluşturunca çalışmaya başlarken "
                            "ne çalıştığını seçersin; süreler burada derse göre ayrılır.");
        ImGui::PopTextWrapPos();
    } else {
        ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0, 0, 0, 0));
        ImGui::BeginChild("##dersListe", ImVec2(0, 0), ImGuiChildFlags_None);
        ImDrawList* dl = ImGui::GetWindowDrawList();
        float satirH = ImGui::GetTextLineHeight();
        float cubukH = 8 * o;
        for (size_t i = 0; i < gorunen.size(); i++) {
            const Satir& s = gorunen[i];
            ImGui::PushID((int)i);
            ImVec2 p0 = ImGui::GetCursorScreenPos();
            float w = ImGui::GetContentRegionAvail().x;

            // 1. satir: ders adi, son calisma, sure
            std::string ad = s.ad.empty() ? "Etiketsiz" : U8(s.ad);
            dl->AddText(p0, Renk(s.ad.empty() ? T.soluk : T.yazi), ad.c_str());
            std::string son = s.simdi           ? "şu an"
                              : s.son.empty() ? (s.ayarda ? "henüz çalışılmadı" : "")
                                              : "son: " + SonCalismaMetni(GunFarki(s.son, bugun));
            if (!son.empty()) {
                float adW = ImGui::CalcTextSize(ad.c_str()).x;
                ImVec2 ts = etiket_->CalcTextSizeA(etiket_->FontSize, FLT_MAX, 0.0f, son.c_str());
                dl->AddText(etiket_, etiket_->FontSize, ImVec2(p0.x + adW + 10 * o, p0.y + (satirH - ts.y) * 0.7f),
                            Renk(s.simdi ? T.yesil : T.silik), son.c_str());
            }
            std::string deger = s.dk > 0 ? U8(util::SureMetni(s.dk)) : "—";
            float dw = ImGui::CalcTextSize(deger.c_str()).x;
            dl->AddText(ImVec2(p0.x + w - dw, p0.y), Renk(s.dk > 0 ? T.yazi : T.silik), deger.c_str());
            ImGui::Dummy(ImVec2(w, satirH));

            // 2. satir: en cok calisilan derse gore oranli cubuk
            ImVec2 b0 = ImGui::GetCursorScreenPos();
            dl->AddRectFilled(b0, ImVec2(b0.x + w, b0.y + cubukH), Renk(T.cubukArka), cubukH / 2);
            if (s.dk > 0) {
                float bw = std::max(cubukH, w * (float)s.dk / (float)enCok);
                dl->AddRectFilled(b0, ImVec2(b0.x + bw, b0.y + cubukH), Renk(s.ad.empty() ? T.silik : T.vurgu),
                                  cubukH / 2);
            }
            ImGui::Dummy(ImVec2(w, cubukH));

            if (ImGui::IsMouseHoveringRect(p0, ImVec2(p0.x + w, b0.y + cubukH + 2 * o)) && s.dk > 0) {
                ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(10 * o, 8 * o));
                ImGui::BeginTooltip();
                ImGui::PushFont(baslik_);
                Yazi(ad);
                ImGui::PopFont();
                Yazi(U8(util::SureMetni(s.dk)) + std::format(" · {} pomodoro", s.pomo));
                RenkliYazi(T.soluk, std::format("{} günde · toplamın %{}", s.gunler.size(),
                                                toplam > 0 ? (int)std::lround(100.0 * s.dk / toplam) : 0));
                ImGui::EndTooltip();
                ImGui::PopStyleVar();
            }
            ImGui::Dummy(ImVec2(0, 8 * o));
            ImGui::PopID();
        }
        ImGui::EndChild();
        ImGui::PopStyleColor();
    }
    KartBitir();
}


// ============================================================== Takvim sekmesi

// Son 53 haftanin GitHub tarzi isi haritasi. Sutunlar haftalar (Pazartesi ustte), tek renk tonu.
void IstatistikPenceresi::TakvimSekmesi() {
    const Tema& T = gTema;
    const float o = olcek_;
    ImGuiIO& io = ImGui::GetIO();
    float genislik = ImGui::GetContentRegionAvail().x;

    // Filtre secenekleri: Tumu + ayardaki dersler + gunlukte gecen diger dersler (+ etiketsiz).
    // "Tum dersler" yalniz calismadir; "Okuma" secenegi butun kitaplari toplar.
    std::vector<std::wstring> secenekler = dersler_;
    bool etiketsizVar = false;
    if (std::any_of(kayitlar_.begin(), kayitlar_.end(), [](const Kayit& k) { return OkumaMi(k.ders); }) &&
        std::find(secenekler.begin(), secenekler.end(), L"Okuma") == secenekler.end())
        secenekler.push_back(L"Okuma");
    auto secenekAdi = [](const std::wstring& d) { return d == L"Okuma" ? std::string("Okuma (tümü)") : U8(d); };
    for (const Kayit& k : kayitlar_) {
        if (k.ders.empty()) {
            etiketsizVar = true;
            continue;
        }
        if (std::find(secenekler.begin(), secenekler.end(), k.ders) == secenekler.end()) secenekler.push_back(k.ders);
    }
    // Secili filtre artik yoksa (ayardan silindi) Tumu'ne don
    if (takvimFiltre_ && !(takvimEtiketsiz_ && etiketsizVar) &&
        std::find(secenekler.begin(), secenekler.end(), takvimDers_) == secenekler.end()) {
        takvimFiltre_ = false;
        takvimEtiketsiz_ = false;
    }

    SYSTEMTIME simdi = util::YerelSimdi();
    std::wstring bugun = util::TarihMetni(simdi);
    std::wstring dersFiltre = takvimEtiketsiz_ ? std::wstring() : takvimDers_;
    std::map<std::wstring, GunVerisi> veri =
        takvimFiltre_ ? Gunluk::GunlereTopla(kayitlar_, &dersFiltre) : veri_;
    CanliDurum c = b_.canli();
    if (c.aktif && (!takvimFiltre_ || (dersFiltre.empty() ? c.ders.empty() : DersKapsar(dersFiltre, c.ders)))) {
        GunVerisi& g = veri[bugun];
        (!takvimFiltre_ && OkumaMi(c.ders) ? g.okuma : g.dk) += c.calismaDk;
        g.pomo += c.pomodoro;
    }

    // 53 hafta: bu haftanin Pazartesi'sinden 52 hafta geriye
    constexpr int HAFTA = 53;
    int bugunSira = (simdi.wDayOfWeek + 6) % 7;   // Pazartesi = 0
    SYSTEMTIME ilk = util::GunEkle(simdi, -(52 * 7 + bugunSira));
    struct Hucre {
        SYSTEMTIME st;
        std::wstring tarih;
        GunVerisi g;
        bool gelecek = false;
    };
    std::vector<Hucre> hucreler(HAFTA * 7);
    int toplam = 0, toplamPomo = 0, calisilan = 0, enCok = 0;
    const Hucre* enYogun = nullptr;
    for (int i = 0; i < HAFTA * 7; i++) {
        Hucre& h = hucreler[i];
        h.st = util::GunEkle(ilk, i);
        h.tarih = util::TarihMetni(h.st);
        h.gelecek = h.tarih > bugun;
        if (auto it = veri.find(h.tarih); it != veri.end() && !h.gelecek) h.g = it->second;
        toplam += h.g.dk;
        toplamPomo += h.g.pomo;
        if (h.g.dk > 0) calisilan++;
        if (h.g.dk > enCok) {
            enCok = h.g.dk;
            enYogun = &h;
        }
    }
    // 4 kademe: en yogun gune gore ceyrekler (en az 1 saate gore olceklenir)
    int olcek = std::max(enCok, 60);
    auto kademe = [&](int dk) {
        if (dk <= 0) return 0;
        return std::clamp((int)std::ceil(4.0 * dk / olcek), 1, 4);
    };
    ImVec4 tonlar[5];
    tonlar[0] = T.cubukArka;
    for (int k = 1; k <= 4; k++) tonlar[k] = Karistir(T.cubukArka, T.yesil, 0.30f + 0.70f * (k - 1) / 3.0f);

    KartBasla("##takvim", genislik);
    {
        ImGui::PushFont(baslik_);
        Yazi("Son 12 ay");
        ImGui::PopFont();

        // Ders filtresi (sagda)
        std::string onizleme = !takvimFiltre_     ? std::string("Tüm dersler")
                               : takvimEtiketsiz_ ? std::string("Etiketsiz")
                                                  : secenekAdi(takvimDers_);
        float comboW = std::min(200 * o, genislik * 0.45f);
        ImGui::SameLine(ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x - comboW);
        ImGui::SetNextItemWidth(comboW);
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(9 * o, 3 * o));
        ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 1.0f);
        ImGui::PushStyleColor(ImGuiCol_FrameBg, T.kart);
        ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, Karistir(T.kart, T.vurgu, 0.10f));
        ImGui::PushStyleColor(ImGuiCol_Border, T.kenar);
        ImGui::PushStyleColor(ImGuiCol_Header, Karistir(T.kart, T.vurgu, 0.22f));
        ImGui::PushStyleColor(ImGuiCol_HeaderHovered, Karistir(T.kart, T.vurgu, 0.12f));
        if (ImGui::BeginCombo("##takvimDers", onizleme.c_str())) {
            if (ImGui::Selectable("Tüm dersler", !takvimFiltre_)) takvimFiltre_ = false;
            for (size_t i = 0; i < secenekler.size(); i++) {
                ImGui::PushID((int)i);
                bool secili = takvimFiltre_ && !takvimEtiketsiz_ && takvimDers_ == secenekler[i];
                if (ImGui::Selectable(secenekAdi(secenekler[i]).c_str(), secili)) {
                    takvimFiltre_ = true;
                    takvimEtiketsiz_ = false;
                    takvimDers_ = secenekler[i];
                }
                ImGui::PopID();
            }
            if (etiketsizVar && ImGui::Selectable("Etiketsiz", takvimFiltre_ && takvimEtiketsiz_)) {
                takvimFiltre_ = true;
                takvimEtiketsiz_ = true;
            }
            ImGui::EndCombo();
        }
        ImGui::PopStyleColor(5);
        ImGui::PopStyleVar(2);
        ImGui::Dummy(ImVec2(0, 2 * o));

        // Izgara olculeri
        ImDrawList* dl = ImGui::GetWindowDrawList();
        float icGen = ImGui::GetContentRegionAvail().x;
        float etiketH = etiket_->FontSize;
        float solW = etiket_->CalcTextSizeA(etiket_->FontSize, FLT_MAX, 0.0f, "Pzt").x + 6 * o;
        float adim = std::floor((icGen - solW) / HAFTA);   // hucre + bosluk
        float bosluk = std::max(1.0f, std::round(adim * 0.18f));
        float hucre = adim - bosluk;
        float yuvarlak = std::min(2.0f * o, hucre / 3);
        ImVec2 p0 = ImGui::GetCursorScreenPos();
        float izgaraX = p0.x + solW;
        float izgaraY = p0.y + etiketH + 4 * o;

        // Ay etiketleri: ayin ilk gununu iceren haftanin ustune
        float sonEtiketSag = -1e9f;
        for (int w = 0; w < HAFTA; w++) {
            for (int d = 0; d < 7; d++) {
                const Hucre& h = hucreler[w * 7 + d];
                if (h.st.wDay != 1 || h.gelecek) continue;
                const char* ad = AY_ADLARI[(h.st.wMonth + 11) % 12];
                float x = izgaraX + w * adim;
                float tw = etiket_->CalcTextSizeA(etiket_->FontSize, FLT_MAX, 0.0f, ad).x;
                if (x > sonEtiketSag + 4 * o && x + tw <= izgaraX + HAFTA * adim) {
                    dl->AddText(etiket_, etiket_->FontSize, ImVec2(x, p0.y), Renk(T.soluk), ad);
                    sonEtiketSag = x + tw;
                }
            }
        }
        // Gun etiketleri: Pzt, Car, Cum
        const char* gunAdlari[] = {"Pzt", nullptr, "Çar", nullptr, "Cum", nullptr, nullptr};
        for (int d = 0; d < 7; d++) {
            if (!gunAdlari[d]) continue;
            float y = izgaraY + d * adim + (hucre - etiketH) / 2;
            dl->AddText(etiket_, etiket_->FontSize, ImVec2(p0.x, y), Renk(T.silik), gunAdlari[d]);
        }

        // Hucreler
        ImVec2 fare = io.MousePos;
        const Hucre* uzerinde = nullptr;
        bool pencereUzerinde = ImGui::IsWindowHovered(ImGuiHoveredFlags_ChildWindows);
        for (int w = 0; w < HAFTA; w++) {
            for (int d = 0; d < 7; d++) {
                const Hucre& h = hucreler[w * 7 + d];
                if (h.gelecek) continue;
                ImVec2 a(izgaraX + w * adim, izgaraY + d * adim);
                ImVec2 b(a.x + hucre, a.y + hucre);
                bool hover = pencereUzerinde && fare.x >= a.x && fare.x < a.x + adim && fare.y >= a.y &&
                             fare.y < a.y + adim;
                if (hover) uzerinde = &h;
                dl->AddRectFilled(a, b, Renk(tonlar[kademe(h.g.dk)]), yuvarlak);
                if (h.tarih == bugun)
                    dl->AddRect(ImVec2(a.x - 1, a.y - 1), ImVec2(b.x + 1, b.y + 1), Renk(T.soluk), yuvarlak + 1, 0,
                                1.0f);
                if (hover)
                    dl->AddRect(ImVec2(a.x - 1, a.y - 1), ImVec2(b.x + 1, b.y + 1), Renk(T.yazi), yuvarlak + 1, 0,
                                1.0f);
            }
        }
        float izgaraAlt = izgaraY + 7 * adim;

        // Renk aciklamasi: Az [] [] [] [] [] Cok
        {
            float y = izgaraAlt + 6 * o;
            const char* cok = "Çok";
            float cokW = etiket_->CalcTextSizeA(etiket_->FontSize, FLT_MAX, 0.0f, cok).x;
            float x = izgaraX + HAFTA * adim - bosluk - cokW;
            dl->AddText(etiket_, etiket_->FontSize, ImVec2(x, y), Renk(T.silik), cok);
            x -= 6 * o;
            float hy = y + (etiketH - hucre) / 2;
            for (int k = 4; k >= 0; k--) {
                x -= hucre;
                dl->AddRectFilled(ImVec2(x, hy), ImVec2(x + hucre, hy + hucre), Renk(tonlar[k]), yuvarlak);
                x -= bosluk + 1;
            }
            const char* az = "Az";
            float azW = etiket_->CalcTextSizeA(etiket_->FontSize, FLT_MAX, 0.0f, az).x;
            dl->AddText(etiket_, etiket_->FontSize, ImVec2(x - 5 * o - azW, y), Renk(T.silik), az);
        }
        ImGui::Dummy(ImVec2(icGen, izgaraAlt + 6 * o + etiketH - p0.y));

        if (uzerinde) {
            const Hucre& h = *uzerinde;
            ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(12 * o, 10 * o));
            ImGui::BeginTooltip();
            ImGui::PushFont(baslik_);
            Yazi(std::format("{} {} {} · {}", h.st.wDay, AY_ADLARI[(h.st.wMonth + 11) % 12], h.st.wYear,
                             U8(util::GunKisaAdi(h.st.wDayOfWeek))));
            ImGui::PopFont();
            if (h.g.dk > 0 || h.g.okuma > 0) {
                bool okumaFiltresi = takvimFiltre_ && OkumaMi(dersFiltre);
                if (h.g.dk > 0) Yazi(U8(util::SureMetni(h.g.dk)) + (okumaFiltresi ? " okuma" : " çalışma"));
                if (h.g.okuma > 0) Yazi(U8(util::SureMetni(h.g.okuma)) + " okuma");
                RenkliYazi(T.soluk, std::format("{} pomodoro", h.g.pomo));
                // Tumu secikken: o gun hangi derse ne kadar
                if (!takvimFiltre_) {
                    std::map<std::wstring, int> dersDk;
                    for (const Kayit& k : kayitlar_)
                        if (k.tarih == h.tarih) dersDk[k.ders] += k.dk;
                    if (c.aktif && h.tarih == bugun) dersDk[c.ders] += c.calismaDk;
                    std::vector<std::pair<std::wstring, int>> sira;
                    for (auto& [d, dk] : dersDk)
                        if (dk > 0) sira.push_back({d, dk});
                    // Tek ve etiketsizse liste bir sey anlatmaz
                    if (!sira.empty() && !(sira.size() == 1 && sira[0].first.empty())) {
                        std::stable_sort(sira.begin(), sira.end(), [](auto& a, auto& b) { return a.second > b.second; });
                        const size_t EN_COK = 6;
                        if (sira.size() > EN_COK) {   // fazlasi "diger" olarak toplanir
                            int diger = 0;
                            for (size_t i = EN_COK - 1; i < sira.size(); i++) diger += sira[i].second;
                            sira.resize(EN_COK - 1);
                            sira.push_back({L"\x1F", diger});
                        }
                        ImGui::Dummy(ImVec2(0, 2 * o));
                        ImGui::Separator();
                        ImGui::Dummy(ImVec2(0, 1 * o));
                        float adW = 0, sureW = 0;
                        std::vector<std::pair<std::string, std::string>> satir;
                        for (auto& [d, dk] : sira) {
                            std::string ad = d == L"\x1F" ? "Diğer" : d.empty() ? "Etiketsiz" : U8(d);
                            std::string sure = U8(util::SureMetni(dk));
                            adW = std::max(adW, ImGui::CalcTextSize(ad.c_str()).x);
                            sureW = std::max(sureW, ImGui::CalcTextSize(sure.c_str()).x);
                            satir.push_back({ad, sure});
                        }
                        for (size_t i = 0; i < satir.size(); i++) {
                            bool soluk = sira[i].first.empty() || sira[i].first == L"\x1F";
                            RenkliYazi(soluk ? T.soluk : T.yazi, satir[i].first);
                            ImGui::SameLine(adW + 18 * o + ImGui::GetStyle().WindowPadding.x);
                            float x = ImGui::GetCursorPosX();
                            ImGui::SetCursorPosX(x + sureW - ImGui::CalcTextSize(satir[i].second.c_str()).x);
                            RenkliYazi(T.soluk, satir[i].second);
                        }
                    }
                }
            } else {
                RenkliYazi(T.soluk, "çalışma yok");
            }
            ImGui::EndTooltip();
            ImGui::PopStyleVar();
        }
    }
    KartBitir();

    // ---------------- Yil ozeti
    {
        float sutunAra = ImGui::GetStyle().ItemSpacing.x;
        float kartW = (genislik - sutunAra * 2) / 3;
        auto ozetKarti = [&](const char* id, const char* etiket, const std::string& deger, const std::string& alt) {
            KartBasla(id, kartW);
            Etiket(etiket);
            ImGui::PushFont(orta_);
            Yazi(deger);
            ImGui::PopFont();
            ImGui::PushFont(etiket_);
            RenkliYazi(T.soluk, alt);
            ImGui::PopFont();
            KartBitir();
        };
        ozetKarti("##yilToplam", "TOPLAM", toplam > 0 ? U8(util::SureMetni(toplam)) : "—",
                  std::format("{} pomodoro", toplamPomo));
        ImGui::SameLine();
        ozetKarti("##yilGun", "ÇALIŞILAN GÜN", std::to_string(calisilan),
                  calisilan ? std::format("günde ort. {}", U8(util::SureMetni((int)std::lround((double)toplam / calisilan))))
                            : std::string("son 12 ayda"));
        ImGui::SameLine();
        std::string enYogunAlt = enYogun ? std::format("{} {} {}", enYogun->st.wDay,
                                                       AY_ADLARI[(enYogun->st.wMonth + 11) % 12], enYogun->st.wYear)
                                         : std::string("henüz yok");
        ozetKarti("##yilEnYogun", "EN YOĞUN GÜN", enYogun ? U8(util::SureMetni(enYogun->g.dk)) : "—", enYogunAlt);
    }
    // Alt satir diger sekmelerdeki gibi pencerenin altinda kalsin
    float altH = ImGui::GetFrameHeight() + ImGui::GetStyle().ItemSpacing.y;
    float bos = ImGui::GetContentRegionAvail().y - altH;
    if (bos > 0) ImGui::Dummy(ImVec2(0, bos - ImGui::GetStyle().ItemSpacing.y));
}

// ============================================================== Notlar sekmesi

void IstatistikPenceresi::NotlarSekmesi() {
    const Tema& T = gTema;
    const float o = olcek_;
    float genislik = ImGui::GetContentRegionAvail().x;
    float altH = ImGui::GetFrameHeight() + ImGui::GetStyle().ItemSpacing.y;
    float kartH = std::max(150 * o, ImGui::GetContentRegionAvail().y - altH);
    std::string tus = b_.notTusu ? U8(b_.notTusu()) : "Win+F8";

    KartBasla("##notlar", genislik, kartH);
    if (notlar_.empty()) {
        ImGui::Dummy(ImVec2(0, 6 * o));
        ImGui::PushFont(baslik_);
        Yazi("Henüz not yok");
        ImGui::PopFont();
        ImGui::PushTextWrapPos(0.0f);
        RenkliYazi(T.soluk, "Çalışırken aklına bir şey takılınca " + tus +
                                " ile kısaca yaz ve işine dön. Notlar molada önüne gelir, hepsi burada durur.");
        ImGui::PopTextWrapPos();
    } else {
        SYSTEMTIME simdi = util::YerelSimdi();
        std::wstring bugun = util::TarihMetni(simdi), dun = util::TarihMetni(util::GunEkle(simdi, -1));
        int silinecek = -1;

        ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0, 0, 0, 0));
        ImGui::BeginChild("##notListe", ImVec2(0, 0), ImGuiChildFlags_None);
        std::wstring sonTarih;
        for (int i = (int)notlar_.size() - 1; i >= 0; i--) {
            const Not& n = notlar_[i];
            if (n.tarih != sonTarih) {
                if (!sonTarih.empty()) ImGui::Dummy(ImVec2(0, 6 * o));
                std::string etiket;
                SYSTEMTIME st{};
                if (n.tarih == bugun)
                    etiket = "Bugün";
                else if (n.tarih == dun)
                    etiket = "Dün";
                else if (util::TarihCoz(n.tarih, st))
                    etiket = std::format("{} {} · {}", st.wDay, AY_ADLARI[(st.wMonth + 11) % 12],
                                         U8(util::GunKisaAdi(st.wDayOfWeek)));
                else
                    etiket = U8(n.tarih);
                ImGui::PushFont(baslik_);
                RenkliYazi(n.tarih == bugun ? T.yesil : T.yazi, etiket);
                ImGui::PopFont();
                sonTarih = n.tarih;
            }

            ImGui::PushID(i);
            float x0 = ImGui::GetCursorPosX();
            float w = ImGui::GetContentRegionAvail().x;
            float silW = ImGui::GetFrameHeight();
            RenkliYazi(T.silik, U8(n.saat));
            ImGui::SameLine(x0 + w - silW);
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0, 0, 0, 0));
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, Karistir(T.kart, T.domates, 0.18f));
            ImGui::PushStyleColor(ImGuiCol_ButtonActive, Karistir(T.kart, T.domates, 0.30f));
            ImGui::PushStyleColor(ImGuiCol_Text, T.silik);
            ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(0, 0));
            if (ImGui::Button("×", ImVec2(silW, ImGui::GetTextLineHeight()))) silinecek = i;
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("Notu sil");
            ImGui::PopStyleVar();
            ImGui::PopStyleColor(4);
            ImGui::SameLine(x0 + 52 * o);
            ImGui::PushTextWrapPos(x0 + w - silW - 8 * o);
            Yazi(U8(n.metin));
            ImGui::PopTextWrapPos();
            ImGui::PopID();
        }
        ImGui::EndChild();
        ImGui::PopStyleColor();

        if (silinecek >= 0 && b_.notSil) {
            b_.notSil(notlar_[silinecek]);
            notlar_ = b_.notlar();
        }
    }
    KartBitir();
}

// ============================================================== Pencere

void IstatistikPenceresi::VeriYenile() {
    if (!hwnd_) return;
    kayitlar_ = b_.kayitlar();
    veri_ = Gunluk::GunlereTopla(kayitlar_);
    if (b_.dersler) dersler_ = b_.dersler();
    if (b_.notlar) notlar_ = b_.notlar();
    if (b_.liste) b_.liste().Yukle();
}

void IstatistikPenceresi::Ciz() {
    const Tema& T = gTema;
    const float o = olcek_;
    ImGuiIO& io = ImGui::GetIO();
    // Esc pencereyi kapatir; ayarlar sayfasinda kaydedilmemis degisiklik kaybolmasin diye kapatmaz
    // (Gunu duzenle penceresi aciksa Esc onu kapatir)
    if (!ayarSayfasi_ && !gun_ && !listeTaslak_ && ImGui::IsKeyPressed(ImGuiKey_Escape) && !ImGui::IsAnyItemActive()) kapat_ = true;

    ImGui::SetNextWindowPos(ImVec2(0, 0));
    ImGui::SetNextWindowSize(io.DisplaySize);
    ImGui::Begin("##ana", nullptr,
                 ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove |
                     ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings |
                     ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoScrollbar);

    if (ayarSayfasi_) {
        AyarSayfasi();
        AyarAltSatir();
        ImGui::End();
        return;
    }

    if (ImGui::BeginTabBar("##sekmeler")) {
        if (ImGui::BeginTabItem("Özet")) {
            ImGui::Dummy(ImVec2(0, 4 * o));
            OzetSekmesi();
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Liste")) {
            ImGui::Dummy(ImVec2(0, 4 * o));
            ListeSekmesi();
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Dersler")) {
            ImGui::Dummy(ImVec2(0, 4 * o));
            DerslerSekmesi();
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Takvim")) {
            ImGui::Dummy(ImVec2(0, 4 * o));
            TakvimSekmesi();
            ImGui::EndTabItem();
        }
        std::string notEtiket = notlar_.empty() ? std::string("Notlar") : std::format("Notlar ({})", notlar_.size());
        notEtiket += "###notlar";
        if (ImGui::BeginTabItem(notEtiket.c_str())) {
            ImGui::Dummy(ImVec2(0, 4 * o));
            NotlarSekmesi();
            ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
    }

    // ---------------- Alt satir
    if (SadeDugme("Yenile")) VeriYenile();
    ImGui::SameLine();
    if (SadeDugme("Günlük klasörü")) b_.gunlukAc();
    ImGui::SameLine();
    if (SadeDugme("Ayarlar")) {
        TaslakYukle();
        ayarSayfasi_ = true;
    }
    {
        GunDuzenle();   // acik degilse bir sey cizmez
        std::string surum = std::string("v") + CALISMA_MODU_SURUM;
        ImVec2 ts = etiket_->CalcTextSizeA(etiket_->FontSize, FLT_MAX, 0.0f, surum.c_str());
        ImVec2 bmin = ImGui::GetItemRectMin(), bsize = ImGui::GetItemRectSize();
        float sag = ImGui::GetWindowPos().x + ImGui::GetWindowSize().x - ImGui::GetStyle().WindowPadding.x;
        ImGui::GetWindowDrawList()->AddText(etiket_, etiket_->FontSize,
                                            ImVec2(sag - ts.x, bmin.y + (bsize.y - ts.y) / 2), Renk(T.silik),
                                            surum.c_str());
    }

    ImGui::End();
}
