#pragma once
#include <windows.h>

#include <functional>
#include <map>
#include <string>

#include "gunluk.h"

struct ImFont;

// Acik oturumun anlik durumu (istatistik penceresinde bugune eklenir)
struct CanliDurum {
    bool aktif = false, molada = false, uzunMola = false;
    int calismaDk = 0, molaDk = 0, pomodoro = 0, kacma = 0, moladaGecenDk = 0;
};

// Tray ikonuna tiklayinca acilan Dear ImGui (DirectX 11) penceresi.
// Kapaliyken hicbir kaynak tutmaz; acikken ana dongu her karede Kare()'yi cagirir.
class IstatistikPenceresi {
public:
    struct Baglanti {
        std::function<std::map<std::wstring, GunVerisi>()> veri;
        std::function<CanliDurum()> canli;
        std::function<void()> gunlukAc;
        std::function<void()> ayarlariAc;
    };

    void Ayarla(HINSTANCE inst, HICON ikon, Baglanti b);
    void Ac();
    bool Acik() const { return hwnd_ != nullptr; }
    HWND Pencere() const { return hwnd_; }
    void Kare();

private:
    static LRESULT CALLBACK PencereIslevi(HWND h, UINT m, WPARAM w, LPARAM l);
    void Kapat();
    void Ciz();
    void Stil();
    void Fontlar();

    HINSTANCE inst_ = nullptr;
    HICON ikon_ = nullptr;
    HWND hwnd_ = nullptr;
    Baglanti b_;
    bool kapat_ = false;
    float olcek_ = 1.0f;
    ImFont* kalin_ = nullptr;
    std::map<std::wstring, GunVerisi> veri_;
};
