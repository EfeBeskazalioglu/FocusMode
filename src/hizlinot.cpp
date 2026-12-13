#include "hizlinot.h"

#include <commctrl.h>
#include <dwmapi.h>

#include "masaustu.h"
#include "util.h"

namespace {

const wchar_t* SINIF = L"CalismaModuHizliNot";
constexpr int GENISLIK = 460, YUKSEKLIK = 112;

int Olcekle(int deger, UINT dpi) { return MulDiv(deger, (int)dpi, 96); }

HFONT Font(int punto, int kalinlik, UINT dpi) {
    return CreateFontW(-MulDiv(punto, (int)dpi, 72), 0, 0, 0, kalinlik, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                       OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
}

// Yazi kutusunun cevresindeki yuvarlak alan (istemci koordinatlari)
RECT KutuAlani(UINT dpi) {
    return RECT{Olcekle(16, dpi), Olcekle(44, dpi), Olcekle(GENISLIK - 16, dpi), Olcekle(44 + 40, dpi)};
}

}  // namespace

bool HizliNotKutusu::Olustur(HINSTANCE inst) {
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = PencereIslevi;
    wc.hInstance = inst;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.lpszClassName = SINIF;
    RegisterClassExW(&wc);

    dpi_ = GetDpiForSystem();
    hwnd_ = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW, SINIF, L"Hızlı not", WS_POPUP, 0, 0,
                            Olcekle(GENISLIK, dpi_), Olcekle(YUKSEKLIK, dpi_), nullptr, nullptr, inst, this);
    if (!hwnd_) return false;
    DWM_WINDOW_CORNER_PREFERENCE kose = DWMWCP_ROUND;
    DwmSetWindowAttribute(hwnd_, DWMWA_WINDOW_CORNER_PREFERENCE, &kose, sizeof(kose));

    font_ = Font(11, FW_NORMAL, dpi_);
    baslikFont_ = Font(10, FW_SEMIBOLD, dpi_);
    ipucuFont_ = Font(9, FW_NORMAL, dpi_);

    RECT k = KutuAlani(dpi_);
    int icBosluk = Olcekle(12, dpi_);
    TEXTMETRICW tm{};
    HDC dc = GetDC(hwnd_);
    HGDIOBJ eski = SelectObject(dc, font_);
    GetTextMetricsW(dc, &tm);
    SelectObject(dc, eski);
    ReleaseDC(hwnd_, dc);
    int yaziYuk = tm.tmHeight;
    yazi_ = CreateWindowExW(0, L"EDIT", L"", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL, k.left + icBosluk,
                            k.top + ((k.bottom - k.top) - yaziYuk) / 2, (k.right - k.left) - 2 * icBosluk, yaziYuk,
                            hwnd_, nullptr, inst, nullptr);
    SendMessageW(yazi_, WM_SETFONT, (WPARAM)font_, TRUE);
    SendMessageW(yazi_, EM_SETCUEBANNER, TRUE, (LPARAM)L"Aklına takılanı yaz…");
    SendMessageW(yazi_, EM_SETLIMITTEXT, 500, 0);
    SetWindowLongPtrW(yazi_, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this));
    eskiYazi_ = reinterpret_cast<WNDPROC>(SetWindowLongPtrW(yazi_, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(YaziIslevi)));
    return true;
}

void HizliNotKutusu::TemaUygula() {
    bool koyu = util::KoyuTema();
    vurgu_ = util::VurguRengi();
    arka_ = koyu ? RGB(32, 34, 39) : RGB(255, 255, 255);
    kutu_ = koyu ? RGB(23, 24, 28) : RGB(243, 244, 246);
    yaziRengi_ = koyu ? RGB(232, 234, 237) : RGB(26, 28, 32);
    soluk_ = koyu ? RGB(154, 160, 170) : RGB(107, 114, 128);
    if (arkaFirca_) DeleteObject(arkaFirca_);
    if (kutuFirca_) DeleteObject(kutuFirca_);
    arkaFirca_ = CreateSolidBrush(arka_);
    kutuFirca_ = CreateSolidBrush(kutu_);
    BOOL dk = koyu ? TRUE : FALSE;
    DwmSetWindowAttribute(hwnd_, DWMWA_USE_IMMERSIVE_DARK_MODE, &dk, sizeof(dk));
    COLORREF kenar = koyu ? RGB(58, 61, 68) : RGB(222, 226, 232);
    DwmSetWindowAttribute(hwnd_, DWMWA_BORDER_COLOR, &kenar, sizeof(kenar));
}

void HizliNotKutusu::Goster(std::function<void(const std::wstring&)> kaydet) {
    if (!hwnd_) return;
    kaydet_ = std::move(kaydet);
    if (!acik_) onceki_ = GetForegroundWindow();
    TemaUygula();

    // Aktif pencerenin oldugu ekranin ortasina, biraz yukariya
    HMONITOR mon = MonitorFromWindow(onceki_ ? onceki_ : GetDesktopWindow(), MONITOR_DEFAULTTOPRIMARY);
    MONITORINFO mi{};
    mi.cbSize = sizeof(mi);
    GetMonitorInfoW(mon, &mi);
    int w = Olcekle(GENISLIK, dpi_), h = Olcekle(YUKSEKLIK, dpi_);
    int x = mi.rcWork.left + ((mi.rcWork.right - mi.rcWork.left) - w) / 2;
    int y = mi.rcWork.top + ((mi.rcWork.bottom - mi.rcWork.top) - h) * 3 / 10;
    SetWindowPos(hwnd_, HWND_TOPMOST, x, y, w, h, SWP_SHOWWINDOW);
    acik_ = true;
    InvalidateRect(hwnd_, nullptr, TRUE);
    masaustu::OneGetir(hwnd_);
    SetFocus(yazi_);
}

void HizliNotKutusu::Kapat(bool kaydet) {
    if (!acik_) return;
    acik_ = false;
    int n = GetWindowTextLengthW(yazi_);
    std::wstring metin(n, L'\0');
    if (n > 0) GetWindowTextW(yazi_, metin.data(), n + 1);
    SetWindowTextW(yazi_, L"");
    ShowWindow(hwnd_, SW_HIDE);
    if (onceki_ && IsWindow(onceki_)) masaustu::OneGetir(onceki_);
    if (kaydet && !util::Kirp(metin).empty() && kaydet_) kaydet_(metin);
}

void HizliNotKutusu::Ciz(HDC dc) {
    RECT r;
    GetClientRect(hwnd_, &r);
    FillRect(dc, &r, arkaFirca_);
    SetBkMode(dc, TRANSPARENT);

    // Baslik ve ipucu
    RECT baslik{Olcekle(18, dpi_), Olcekle(14, dpi_), r.right - Olcekle(18, dpi_), Olcekle(38, dpi_)};
    HGDIOBJ eski = SelectObject(dc, baslikFont_);
    SetTextColor(dc, yaziRengi_);
    DrawTextW(dc, L"Hızlı not", -1, &baslik, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    SelectObject(dc, ipucuFont_);
    SetTextColor(dc, soluk_);
    DrawTextW(dc, L"Enter: kaydet   ·   Esc: vazgeç", -1, &baslik, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);

    // Yazi kutusu: yuvarlak, vurgu renginde ince kenar
    RECT k = KutuAlani(dpi_);
    HPEN kalem = CreatePen(PS_SOLID, Olcekle(1, dpi_), vurgu_);
    HGDIOBJ eskiKalem = SelectObject(dc, kalem);
    HGDIOBJ eskiFirca = SelectObject(dc, kutuFirca_);
    int yuvarlak = Olcekle(10, dpi_);
    RoundRect(dc, k.left, k.top, k.right, k.bottom, yuvarlak, yuvarlak);
    SelectObject(dc, eskiFirca);
    SelectObject(dc, eskiKalem);
    DeleteObject(kalem);
    SelectObject(dc, eski);
}

LRESULT CALLBACK HizliNotKutusu::YaziIslevi(HWND h, UINT m, WPARAM w, LPARAM l) {
    auto* self = reinterpret_cast<HizliNotKutusu*>(GetWindowLongPtrW(h, GWLP_USERDATA));
    if (m == WM_KEYDOWN && (w == VK_RETURN || w == VK_ESCAPE)) {
        self->Kapat(w == VK_RETURN);
        return 0;
    }
    if (m == WM_CHAR && (w == L'\r' || w == 27)) return 0;   // uyari sesini engelle
    return CallWindowProcW(self->eskiYazi_, h, m, w, l);
}

LRESULT CALLBACK HizliNotKutusu::PencereIslevi(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(l);
        SetWindowLongPtrW(h, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(cs->lpCreateParams));
    }
    auto* self = reinterpret_cast<HizliNotKutusu*>(GetWindowLongPtrW(h, GWLP_USERDATA));
    switch (m) {
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC dc = BeginPaint(h, &ps);
            if (self) self->Ciz(dc);
            EndPaint(h, &ps);
            return 0;
        }
        case WM_ERASEBKGND:
            return 1;
        case WM_CTLCOLOREDIT:
            if (self) {
                HDC dc = reinterpret_cast<HDC>(w);
                SetTextColor(dc, self->yaziRengi_);
                SetBkColor(dc, self->kutu_);
                return reinterpret_cast<LRESULT>(self->kutuFirca_);
            }
            break;
        case WM_ACTIVATE:
            // Baska bir yere tiklaninca kutu kapanir (not kaydedilmez)
            if (LOWORD(w) == WA_INACTIVE && self && self->acik_) {
                self->acik_ = false;
                SetWindowTextW(self->yazi_, L"");
                ShowWindow(h, SW_HIDE);
            }
            return 0;
        case WM_SETFOCUS:
            if (self) SetFocus(self->yazi_);
            return 0;
    }
    return DefWindowProcW(h, m, w, l);
}
