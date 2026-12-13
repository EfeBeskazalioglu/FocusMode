#pragma once
#include <windows.h>

#include <functional>
#include <string>
#include <vector>

// Calismaya baslarken (Win+F9) acilan kucuk ders secim kutusu.
// Son ders secili gelir: Enter ile direkt baslar. 1-9 rakamlari ders secer, 0 etiketsiz,
// oklar gezinir, Esc ya da baska yere tiklamak vazgecer.
class DersSecici {
public:
    bool Olustur(HINSTANCE inst);
    // secildi(ders): etiketsiz secilirse bos metin
    void Goster(const std::vector<std::wstring>& dersler, const std::wstring& secili, const std::wstring& baslik,
                const std::wstring& ipucu, std::function<void(const std::wstring&)> secildi);
    bool Acik() const { return acik_; }

private:
    static LRESULT CALLBACK PencereIslevi(HWND h, UINT m, WPARAM w, LPARAM l);
    void TemaUygula();
    void Ciz(HDC dc);
    void Sec(int sira);   // -1: vazgec
    int SatirBul(int y) const;
    RECT SatirAlani(int sira) const;
    void Tus(WPARAM vk);

    HWND hwnd_ = nullptr;
    HWND onceki_ = nullptr;
    bool acik_ = false;
    UINT dpi_ = 96;
    HFONT font_ = nullptr, baslikFont_ = nullptr, ipucuFont_ = nullptr;
    COLORREF arka_ = 0, seciliArka_ = 0, uzerindeArka_ = 0, yazi_ = 0, soluk_ = 0, vurgu_ = 0;
    std::vector<std::wstring> secenekler_;   // dersler + en sonda "Etiketsiz"
    int secili_ = 0, uzerinde_ = -1;
    std::wstring baslik_, ipucu_;
    std::function<void(const std::wstring&)> secildi_;
};
