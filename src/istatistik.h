#pragma once
#include <windows.h>

#include <functional>
#include <map>
#include <string>

#include "gunluk.h"

struct ImFont;
struct ImVec4;

// Acik oturumun anlik durumu (istatistik penceresinde bugune eklenir)
struct CanliDurum {
    bool aktif = false, molada = false, uzunMola = false;
    int calismaDk = 0, molaDk = 0, pomodoro = 0, kacma = 0, moladaGecenDk = 0;
    int kesintisizSn = 0, moladaGecenSn = 0;          // ilerleme cubuklari icin
    int pomodoroHedefDk = 0, molaHedefDk = 0, siradakiPomodoro = 1;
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

    // Ciz() yardimcilari
    bool KartBasla(const char* id, float genislik, float yukseklik = 0.0f);
    void KartBitir();
    void Etiket(const char* yazi);
    void Hap(const std::string& yazi, const ImVec4& renk);
    void IlerlemeCubugu(float oran, const ImVec4& renk);
    bool SadeDugme(const char* yazi);

    HINSTANCE inst_ = nullptr;
    HICON ikon_ = nullptr;
    HWND hwnd_ = nullptr;
    Baglanti b_;
    bool kapat_ = false;
    float olcek_ = 1.0f;
    ImFont* govde_ = nullptr;    // normal metin
    ImFont* baslik_ = nullptr;   // kart basliklari (semibold)
    ImFont* orta_ = nullptr;     // kart degerleri
    ImFont* buyuk_ = nullptr;    // "Bugun" suresi
    ImFont* etiket_ = nullptr;   // kucuk etiketler
    std::map<std::wstring, GunVerisi> veri_;
};
