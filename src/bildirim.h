#pragma once
#include <windows.h>

#include <string>

// Sag altta beliren, odak calmayan ve tiklamalari gecirten kucuk bildirim penceresi.
class Bildirim {
public:
    bool Olustur(HINSTANCE inst);
    void Goster(const std::wstring& metin, int ms = 4000);

private:
    static LRESULT CALLBACK PencereIslevi(HWND h, UINT m, WPARAM w, LPARAM l);
    void Ciz(HDC dc);

    HWND hwnd_ = nullptr;
    HFONT font_ = nullptr;
    UINT dpi_ = 96;
    bool koyu_ = false;
    COLORREF vurgu_ = RGB(0, 120, 212);
    std::wstring metin_;
};
