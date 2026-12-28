#include "derssecici.h"

#include <dwmapi.h>
#include <windowsx.h>

#include <algorithm>
#include <format>

#include "masaustu.h"
#include "util.h"

namespace {

const wchar_t* SINIF = L"CalismaModuDersSecici";
constexpr int GENISLIK = 380, UST = 50, SATIR = 36, ALT = 10, KENAR = 8;

int Olcekle(int deger, UINT dpi) { return MulDiv(deger, (int)dpi, 96); }

HFONT Font(int punto, int kalinlik, UINT dpi) {
    return CreateFontW(-MulDiv(punto, (int)dpi, 72), 0, 0, 0, kalinlik, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                       OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
}

COLORREF Karistir(COLORREF a, COLORREF b, float t) {
    auto k = [t](int x, int y) { return (int)(x + (y - x) * t + 0.5f); };
    return RGB(k(GetRValue(a), GetRValue(b)), k(GetGValue(a), GetGValue(b)), k(GetBValue(a), GetBValue(b)));
}

void Doldur(HDC dc, const RECT& r, COLORREF renk, int yuvarlak) {
    HBRUSH f = CreateSolidBrush(renk);
    HGDIOBJ eskiF = SelectObject(dc, f);
    HGDIOBJ eskiK = SelectObject(dc, GetStockObject(NULL_PEN));
    RoundRect(dc, r.left, r.top, r.right + 1, r.bottom + 1, yuvarlak, yuvarlak);
    SelectObject(dc, eskiK);
    SelectObject(dc, eskiF);
    DeleteObject(f);
}

}  // namespace

bool DersSecici::Olustur(HINSTANCE inst) {
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = PencereIslevi;
    wc.hInstance = inst;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.lpszClassName = SINIF;
    RegisterClassExW(&wc);

    dpi_ = GetDpiForSystem();
    hwnd_ = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW, SINIF, L"Ders seç", WS_POPUP, 0, 0,
                            Olcekle(GENISLIK, dpi_), Olcekle(200, dpi_), nullptr, nullptr, inst, this);
    if (!hwnd_) return false;
    DWM_WINDOW_CORNER_PREFERENCE kose = DWMWCP_ROUND;
    DwmSetWindowAttribute(hwnd_, DWMWA_WINDOW_CORNER_PREFERENCE, &kose, sizeof(kose));
    font_ = Font(11, FW_NORMAL, dpi_);
    baslikFont_ = Font(10, FW_SEMIBOLD, dpi_);
    ipucuFont_ = Font(9, FW_NORMAL, dpi_);
    return true;
}

void DersSecici::TemaUygula() {
    bool koyu = util::KoyuTema();
    vurgu_ = util::VurguRengi();
    arka_ = koyu ? RGB(32, 34, 39) : RGB(255, 255, 255);
    yazi_ = koyu ? RGB(232, 234, 237) : RGB(26, 28, 32);
    soluk_ = koyu ? RGB(154, 160, 170) : RGB(107, 114, 128);
    seciliArka_ = Karistir(arka_, vurgu_, koyu ? 0.28f : 0.16f);
    uzerindeArka_ = koyu ? RGB(42, 45, 51) : RGB(243, 244, 246);
    BOOL dk = koyu ? TRUE : FALSE;
    DwmSetWindowAttribute(hwnd_, DWMWA_USE_IMMERSIVE_DARK_MODE, &dk, sizeof(dk));
    COLORREF kenar = koyu ? RGB(58, 61, 68) : RGB(222, 226, 232);
    DwmSetWindowAttribute(hwnd_, DWMWA_BORDER_COLOR, &kenar, sizeof(kenar));
}

void DersSecici::Goster(const std::vector<std::wstring>& dersler, const std::wstring& secili,
                        const std::wstring& baslik, const std::wstring& ipucu,
                        std::function<void(const std::wstring&)> secildi) {
    if (!hwnd_) return;
    secenekler_ = dersler;
    secenekler_.push_back(L"Etiketsiz");
    secili_ = 0;   // son ders listede yoksa ilk ders secili gelir
    for (size_t i = 0; i < dersler.size(); i++)
        if (util::Esit(dersler[i], secili)) secili_ = (int)i;
    uzerinde_ = -1;
    baslik_ = baslik;
    ipucu_ = ipucu;
    secildi_ = std::move(secildi);
    if (!acik_) onceki_ = GetForegroundWindow();
    TemaUygula();

    HMONITOR mon = MonitorFromWindow(onceki_ ? onceki_ : GetDesktopWindow(), MONITOR_DEFAULTTOPRIMARY);
    MONITORINFO mi{};
    mi.cbSize = sizeof(mi);
    GetMonitorInfoW(mon, &mi);
    int w = Olcekle(GENISLIK, dpi_);
    int h = Olcekle(UST + SATIR * (int)secenekler_.size() + ALT, dpi_);
    int x = mi.rcWork.left + ((mi.rcWork.right - mi.rcWork.left) - w) / 2;
    int y = mi.rcWork.top + ((mi.rcWork.bottom - mi.rcWork.top) - h) * 3 / 10;
    SetWindowPos(hwnd_, HWND_TOPMOST, x, y, w, h, SWP_SHOWWINDOW);
    acik_ = true;
    InvalidateRect(hwnd_, nullptr, FALSE);
    masaustu::OneGetir(hwnd_);
    SetFocus(hwnd_);
}

void DersSecici::Sec(int sira) {
    if (!acik_) return;
    acik_ = false;
    ShowWindow(hwnd_, SW_HIDE);
    if (onceki_ && IsWindow(onceki_)) masaustu::OneGetir(onceki_);
    if (sira < 0 || sira >= (int)secenekler_.size() || !secildi_) return;
    std::wstring ders = (sira == (int)secenekler_.size() - 1) ? std::wstring() : secenekler_[sira];
    auto geri = std::move(secildi_);
    secildi_ = nullptr;
    geri(ders);
}

RECT DersSecici::SatirAlani(int sira) const {
    RECT r;
    GetClientRect(hwnd_, &r);
    int ust = Olcekle(UST + SATIR * sira, dpi_);
    return RECT{Olcekle(KENAR, dpi_), ust, r.right - Olcekle(KENAR, dpi_), ust + Olcekle(SATIR - 2, dpi_)};
}

int DersSecici::SatirBul(int y) const {
    for (int i = 0; i < (int)secenekler_.size(); i++) {
        RECT r = SatirAlani(i);
        if (y >= r.top && y < r.bottom + Olcekle(2, dpi_)) return i;
    }
    return -1;
}

void DersSecici::Tus(WPARAM vk) {
    int n = (int)secenekler_.size();
    int sayi = -1;
    if (vk >= '0' && vk <= '9') sayi = (int)(vk - '0');
    if (vk >= VK_NUMPAD0 && vk <= VK_NUMPAD9) sayi = (int)(vk - VK_NUMPAD0);
    if (sayi == 0) {
        Sec(n - 1);   // etiketsiz
    } else if (sayi > 0) {
        if (sayi <= n - 1) Sec(sayi - 1);
    } else if (vk == VK_RETURN || vk == VK_SPACE) {
        Sec(secili_);
    } else if (vk == VK_ESCAPE) {
        Sec(-1);
    } else if (vk == VK_UP || vk == VK_LEFT) {
        secili_ = (secili_ + n - 1) % n;
        InvalidateRect(hwnd_, nullptr, FALSE);
    } else if (vk == VK_DOWN || vk == VK_RIGHT || vk == VK_TAB) {
        secili_ = (secili_ + 1) % n;
        InvalidateRect(hwnd_, nullptr, FALSE);
    }
}

void DersSecici::Ciz(HDC hedef) {
    RECT r;
    GetClientRect(hwnd_, &r);
    // Titrememesi icin once bellege ciz
    HDC dc = CreateCompatibleDC(hedef);
    HBITMAP bmp = CreateCompatibleBitmap(hedef, r.right, r.bottom);
    HGDIOBJ eskiBmp = SelectObject(dc, bmp);

    HBRUSH arka = CreateSolidBrush(arka_);
    FillRect(dc, &r, arka);
    DeleteObject(arka);
    SetBkMode(dc, TRANSPARENT);

    RECT bas{Olcekle(18, dpi_), Olcekle(14, dpi_), r.right - Olcekle(18, dpi_), Olcekle(40, dpi_)};
    HGDIOBJ eskiFont = SelectObject(dc, baslikFont_);
    SetTextColor(dc, yazi_);
    DrawTextW(dc, baslik_.c_str(), -1, &bas, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    SelectObject(dc, ipucuFont_);
    SetTextColor(dc, soluk_);
    DrawTextW(dc, ipucu_.c_str(), -1, &bas, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);

    int n = (int)secenekler_.size();
    int yuvarlak = Olcekle(8, dpi_);
    for (int i = 0; i < n; i++) {
        RECT s = SatirAlani(i);
        bool secili = i == secili_;
        if (secili)
            Doldur(dc, s, seciliArka_, yuvarlak);
        else if (i == uzerinde_)
            Doldur(dc, s, uzerindeArka_, yuvarlak);
        if (secili) {
            RECT cizgi{s.left + Olcekle(4, dpi_), s.top + Olcekle(9, dpi_), s.left + Olcekle(7, dpi_),
                       s.bottom - Olcekle(9, dpi_)};
            Doldur(dc, cizgi, vurgu_, Olcekle(3, dpi_));
        }
        // Kisayol rakami: dersler 1-9, etiketsiz 0
        bool etiketsiz = i == n - 1;
        std::wstring rakam = etiketsiz ? L"0" : (i < 9 ? std::to_wstring(i + 1) : L"");
        RECT rr{s.left + Olcekle(14, dpi_), s.top, s.left + Olcekle(34, dpi_), s.bottom};
        SelectObject(dc, ipucuFont_);
        SetTextColor(dc, soluk_);
        DrawTextW(dc, rakam.c_str(), -1, &rr, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        RECT ad{s.left + Olcekle(42, dpi_), s.top, s.right - Olcekle(12, dpi_), s.bottom};
        SelectObject(dc, font_);
        SetTextColor(dc, etiketsiz ? soluk_ : yazi_);
        RECT adYeri = ad;
        if (secili) adYeri.right -= Olcekle(44, dpi_);   // sagdaki "Enter" icin
        DrawTextW(dc, secenekler_[i].c_str(), -1, &adYeri, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        if (secili) {
            SelectObject(dc, ipucuFont_);
            SetTextColor(dc, soluk_);
            DrawTextW(dc, L"Enter", -1, &ad, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
        }
    }
    SelectObject(dc, eskiFont);

    BitBlt(hedef, 0, 0, r.right, r.bottom, dc, 0, 0, SRCCOPY);
    SelectObject(dc, eskiBmp);
    DeleteObject(bmp);
    DeleteDC(dc);
}

LRESULT CALLBACK DersSecici::PencereIslevi(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(l);
        SetWindowLongPtrW(h, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(cs->lpCreateParams));
    }
    auto* self = reinterpret_cast<DersSecici*>(GetWindowLongPtrW(h, GWLP_USERDATA));
    if (!self) return DefWindowProcW(h, m, w, l);
    switch (m) {
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC dc = BeginPaint(h, &ps);
            self->Ciz(dc);
            EndPaint(h, &ps);
            return 0;
        }
        case WM_ERASEBKGND:
            return 1;
        case WM_KEYDOWN:
            self->Tus(w);
            return 0;
        case WM_GETDLGCODE:
            return DLGC_WANTALLKEYS;
        case WM_MOUSEMOVE: {
            int i = self->SatirBul(GET_Y_LPARAM(l));
            if (i != self->uzerinde_) {
                self->uzerinde_ = i;
                InvalidateRect(h, nullptr, FALSE);
                TRACKMOUSEEVENT tme{sizeof(tme), TME_LEAVE, h, 0};
                TrackMouseEvent(&tme);
            }
            return 0;
        }
        case WM_MOUSELEAVE:
            self->uzerinde_ = -1;
            InvalidateRect(h, nullptr, FALSE);
            return 0;
        case WM_LBUTTONUP: {
            int i = self->SatirBul(GET_Y_LPARAM(l));
            if (i >= 0) self->Sec(i);
            return 0;
        }
        case WM_ACTIVATE:
            // Baska bir yere tiklaninca vazgecilmis sayilir
            if (LOWORD(w) == WA_INACTIVE && self->acik_) {
                self->acik_ = false;
                self->secildi_ = nullptr;
                ShowWindow(h, SW_HIDE);
            }
            return 0;
    }
    return DefWindowProcW(h, m, w, l);
}
