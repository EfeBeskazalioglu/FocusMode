#pragma once
#include <windows.h>

#include <atomic>
#include <mutex>
#include <string>

// GitHub'daki son surumu arka planda denetler ve istenince yeni exe'yi indirir.
// Sonuclar hedef pencereye 'mesaj' ile bildirilir:
//   wParam = GUNCELLEME_VAR       : yeni surum bulundu (Bulunan() ile alinir)
//   wParam = GUNCELLEME_INDIRILDI : Indir() bitti, dosya hazir
//   wParam = GUNCELLEME_HATA      : Indir() basarisiz
constexpr WPARAM GUNCELLEME_VAR = 0, GUNCELLEME_INDIRILDI = 1, GUNCELLEME_HATA = 2;

class Guncelleme {
public:
    struct Surum {
        std::wstring etiket;   // "v0.4.0"
        std::wstring adres;    // CalismaModu.exe indirme adresi
    };

    ~Guncelleme() { Durdur(); }

    // Acilistan 1 dk sonra ve her 24 saatte bir denetler (etkin degilse bekler)
    void Baslat(HWND hedef, UINT mesaj, bool etkin);
    void Etkin(bool etkin) { etkin_ = etkin; }
    void Durdur();

    bool Bulunan(Surum& s) const;
    // Bulunan surumun exe'sini 'hedefYol'a indirir (arka planda)
    void Indir(const std::wstring& hedefYol);

    // "v0.4.0" > "0.3.0" mi
    static bool DahaYeni(const std::wstring& etiket, const std::wstring& mevcut);

private:
    static DWORD WINAPI KontrolIsi(LPVOID p);
    static DWORD WINAPI IndirmeIsi(LPVOID p);
    void Kontrol();

    HWND hedef_ = nullptr;
    UINT mesaj_ = 0;
    std::atomic<bool> etkin_{true};
    HANDLE dur_ = nullptr, is_ = nullptr, indirmeIsi_ = nullptr;
    mutable std::mutex kilit_;
    Surum bulunan_;
    std::wstring indirmeYolu_;
};
