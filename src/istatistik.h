#pragma once
#include <windows.h>

#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "ayarlar.h"
#include "gunluk.h"
#include "notlar.h"

struct ImFont;
struct ImVec4;
struct AyarTaslagi;   // ayarsayfasi.cpp
struct GunTaslagi;    // gunduzenle.cpp
struct ListeTaslagi;  // listesekmesi.cpp
class Liste;

// Acik oturumun anlik durumu (istatistik penceresinde bugune eklenir)
struct CanliDurum {
    bool aktif = false, molada = false, uzunMola = false;
    int calismaDk = 0, molaDk = 0, pomodoro = 0, kacma = 0, moladaGecenDk = 0;
    int kesintisizSn = 0, moladaGecenSn = 0;          // ilerleme cubuklari icin
    int pomodoroHedefDk = 0, molaHedefDk = 0, siradakiPomodoro = 1;
    std::wstring ders;
};

// Pencereden verilen oturum komutlari (kisayollarla ayni isi yapar)
enum class OturumKomutu { Baslat, Mola, Bitir, Ders };

// Tray ikonuna tiklayinca acilan Dear ImGui (DirectX 11) penceresi.
// Kapaliyken hicbir kaynak tutmaz; acikken ana dongu her karede Kare()'yi cagirir.
class IstatistikPenceresi {
public:
    struct Baglanti {
        std::function<std::vector<Kayit>()> kayitlar;
        std::function<std::vector<std::wstring>()> dersler;   // ayarlardaki sira
        std::function<CanliDurum()> canli;
        std::function<void(OturumKomutu)> komut;   // islenmesi kare disinda olur
        std::function<void()> gunlukAc;
        // Ayarlar sayfasi
        std::function<Ayarlar()> ayarlar;
        std::function<std::vector<std::wstring>(const Ayarlar&)> ayarlariKaydet;   // uyarilari dondurur
        std::function<bool()> otomatikAcik;
        std::function<void(bool)> otomatikAyarla;
        std::function<void()> iniAc;
        // Gunu duzenle: kayitlari sil/degistir, yenilerini ekle. Basarisizsa hata doldurulur.
        std::function<bool(const std::vector<Kayit>&, const std::vector<std::pair<Kayit, Kayit>>&,
                           const std::vector<OturumKaydi>&, std::wstring&)>
            kayitDuzenle;
        std::function<std::vector<Not>()> notlar;
        std::function<void(const Not&)> notSil;
        std::function<std::wstring()> notTusu;
        std::function<Liste&()> liste;
    };

    void Ayarla(HINSTANCE inst, HICON ikon, Baglanti b);
    void Ac();
    void AyarlariAc();   // pencereyi acip Ayarlar sayfasina gecer
    bool Acik() const { return hwnd_ != nullptr; }
    HWND Pencere() const { return hwnd_; }
    void Kare();
    DWORD Bekleme() const;   // ms; ana dongu kareden once bu kadar mesaj bekler
    void VeriYenile();   // acik pencerenin verisini dosyalardan tazele

private:
    static LRESULT CALLBACK PencereIslevi(HWND h, UINT m, WPARAM w, LPARAM l);
    void Kapat();
    void Ciz();
    void OzetSekmesi();
    void NotlarSekmesi();
    void DerslerSekmesi();
    void TakvimSekmesi();
    void ListeSekmesi();    // listesekmesi.cpp
    void ListeDuzenle();
    void ListeDuzenleAc();
    void AyarSayfasi();   // ayarsayfasi.cpp
    void AyarAltSatir();
    void TaslakYukle();
    void AyarlariKaydet();
    void GunDuzenleAc(const std::wstring& tarih, bool ac = true);   // gunduzenle.cpp
    void GunDuzenle();
    void Stil();
    void Fontlar();

    // Ciz() yardimcilari
    bool KartBasla(const char* id, float genislik, float yukseklik = 0.0f);
    void KartBitir();
    void Etiket(const char* yazi);
    void Hap(const std::string& yazi, const ImVec4& renk);
    void IlerlemeCubugu(float oran, const ImVec4& renk);
    bool SadeDugme(const char* yazi);
    bool DoluDugme(const char* yazi, const ImVec4& renk);
    void KisayolIpucu(const std::wstring& tus);
    void OturumDugmeleri(const CanliDurum& c);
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
    std::vector<Kayit> kayitlar_;
    std::map<std::wstring, GunVerisi> veri_;   // kayitlar_'in gunlere gore toplami
    std::vector<std::wstring> dersler_;
    int dersDonemi_ = 0;                        // 0: bu hafta, 1: son 30 gun, 2: tumu
    bool takvimFiltre_ = false;                 // false: tum dersler
    bool takvimEtiketsiz_ = false;              // filtre: etiketsiz oturumlar
    std::wstring takvimDers_;
    std::vector<Not> notlar_;
    bool ayarSayfasi_ = false;
    std::shared_ptr<AyarTaslagi> taslak_;
    std::shared_ptr<GunTaslagi> gun_;
    bool gunAcilacak_ = false, yeniEklendi_ = false;
    std::shared_ptr<ListeTaslagi> listeTaslak_;
    std::string yeniYapilacak_, listeHata_;
};
