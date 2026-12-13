#pragma once
#include <windows.h>

#include <functional>
#include <string>

// Win+F8 ile acilan kucuk not kutusu. Enter: kaydet, Esc ya da baska yere tiklamak: vazgec.
// Kapaninca odak, kutu acilmadan onceki pencereye geri doner.
class HizliNotKutusu {
public:
    bool Olustur(HINSTANCE inst);
    void Goster(std::function<void(const std::wstring&)> kaydet);

private:
    static LRESULT CALLBACK PencereIslevi(HWND h, UINT m, WPARAM w, LPARAM l);
    static LRESULT CALLBACK YaziIslevi(HWND h, UINT m, WPARAM w, LPARAM l);
    void TemaUygula();
    void Ciz(HDC dc);
    void Kapat(bool kaydet);

    HWND hwnd_ = nullptr;
    HWND yazi_ = nullptr;        // EDIT kontrolu
    WNDPROC eskiYazi_ = nullptr;
    HWND onceki_ = nullptr;
    bool acik_ = false;
    UINT dpi_ = 96;
    HFONT font_ = nullptr, baslikFont_ = nullptr, ipucuFont_ = nullptr;
    HBRUSH arkaFirca_ = nullptr, kutuFirca_ = nullptr;
    COLORREF arka_ = 0, kutu_ = 0, yaziRengi_ = 0, soluk_ = 0, vurgu_ = 0;
    std::function<void(const std::wstring&)> kaydet_;
};
