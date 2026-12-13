#include "bildirim.h"

#include <dwmapi.h>

#include "util.h"

namespace {
const wchar_t* SINIF = L"CalismaModuBildirim";
const UINT_PTR ZAMANLAYICI = 1;

int Olcekle(int deger, UINT dpi) { return MulDiv(deger, (int)dpi, 96); }
}  // namespace

bool Bildirim::Olustur(HINSTANCE inst) {
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = PencereIslevi;
    wc.hInstance = inst;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.lpszClassName = SINIF;
    RegisterClassExW(&wc);

    hwnd_ = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_LAYERED | WS_EX_TRANSPARENT,
                            SINIF, L"", WS_POPUP, 0, 0, 10, 10, nullptr, nullptr, inst, this);
    if (!hwnd_) return false;
    SetLayeredWindowAttributes(hwnd_, 0, 250, LWA_ALPHA);
    DWM_WINDOW_CORNER_PREFERENCE kose = DWMWCP_ROUND;
    DwmSetWindowAttribute(hwnd_, DWMWA_WINDOW_CORNER_PREFERENCE, &kose, sizeof(kose));
    dpi_ = GetDpiForSystem();
    font_ = CreateFontW(-MulDiv(10, (int)dpi_, 72), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                        OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    return true;
}

void Bildirim::Goster(const std::wstring& metin, int ms) {
    if (!hwnd_) return;
    metin_ = metin;
    koyu_ = util::KoyuTema();
    vurgu_ = util::VurguRengi();
    COLORREF kenar = koyu_ ? RGB(58, 61, 68) : RGB(222, 226, 232);
    DwmSetWindowAttribute(hwnd_, DWMWA_BORDER_COLOR, &kenar, sizeof(kenar));

    HMONITOR mon = MonitorFromPoint(POINT{0, 0}, MONITOR_DEFAULTTOPRIMARY);
    MONITORINFO mi{};
    mi.cbSize = sizeof(mi);
    GetMonitorInfoW(mon, &mi);

    int solBos = Olcekle(20, dpi_), sagBos = Olcekle(18, dpi_), bosY = Olcekle(13, dpi_);
    int genislik = Olcekle(340, dpi_);
    HDC dc = GetDC(hwnd_);
    HGDIOBJ eski = SelectObject(dc, font_);
    RECT r{0, 0, genislik, 0};
    DrawTextW(dc, metin_.c_str(), -1, &r, DT_CALCRECT | DT_WORDBREAK | DT_NOPREFIX);
    SelectObject(dc, eski);
    ReleaseDC(hwnd_, dc);

    int w = (r.right - r.left) + solBos + sagBos;
    int h = (r.bottom - r.top) + 2 * bosY;
    int kenarBos = Olcekle(20, dpi_);
    SetWindowPos(hwnd_, HWND_TOPMOST, mi.rcWork.right - w - kenarBos, mi.rcWork.bottom - h - kenarBos, w, h,
                 SWP_NOACTIVATE | SWP_SHOWWINDOW);
    InvalidateRect(hwnd_, nullptr, TRUE);
    UpdateWindow(hwnd_);
    SetTimer(hwnd_, ZAMANLAYICI, (UINT)ms, nullptr);
}

void Bildirim::Ciz(HDC dc) {
    RECT r;
    GetClientRect(hwnd_, &r);
    HBRUSH arka = CreateSolidBrush(koyu_ ? RGB(40, 42, 47) : RGB(255, 255, 255));
    FillRect(dc, &r, arka);
    DeleteObject(arka);

    // Solda vurgu renginde ince serit
    RECT serit{0, 0, Olcekle(4, dpi_), r.bottom};
    HBRUSH vurgu = CreateSolidBrush(vurgu_);
    FillRect(dc, &serit, vurgu);
    DeleteObject(vurgu);

    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, koyu_ ? RGB(236, 238, 241) : RGB(26, 28, 32));
    HGDIOBJ eski = SelectObject(dc, font_);
    RECT yazi{r.left + Olcekle(20, dpi_), r.top + Olcekle(13, dpi_), r.right - Olcekle(18, dpi_),
              r.bottom - Olcekle(13, dpi_)};
    DrawTextW(dc, metin_.c_str(), -1, &yazi, DT_WORDBREAK | DT_NOPREFIX);
    SelectObject(dc, eski);
}

LRESULT CALLBACK Bildirim::PencereIslevi(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(l);
        SetWindowLongPtrW(h, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(cs->lpCreateParams));
    }
    auto* self = reinterpret_cast<Bildirim*>(GetWindowLongPtrW(h, GWLP_USERDATA));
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
        case WM_TIMER:
            KillTimer(h, ZAMANLAYICI);
            ShowWindow(h, SW_HIDE);
            return 0;
        case WM_NCHITTEST:
            return HTTRANSPARENT;
        case WM_MOUSEACTIVATE:
            return MA_NOACTIVATE;
    }
    return DefWindowProcW(h, m, w, l);
}
