#pragma once
#include <map>
#include <string>

// Calisma gunlugu: her oturum CSV'ye bir satir olarak yazilir.
// Bicim AHK surumuyle ayni:
// tarih;baslangic;bitis;dakika;kacma_denemesi;devam_edilen;detay;mola_dk;pomodoro

struct GunVerisi {
    int dk = 0;
    int pomo = 0;
    int mola = 0;
    int kacma = 0;
};

struct OturumKaydi {
    std::wstring tarih, baslangic, bitis, detay;
    int dk = 0, kacma = 0, devam = 0, molaDk = 0, pomodoro = 0;
};

class Gunluk {
public:
    void DosyaAyarla(const std::wstring& yol) { yol_ = yol; }
    const std::wstring& Dosya() const { return yol_; }

    // Basarisiz olursa (dosya kilitliyse vb.) yedek dosyaya yazar ve false dondurur.
    bool Yaz(const OturumKaydi& kayit, std::wstring* yedekYolu = nullptr);

    std::map<std::wstring, GunVerisi> GunlereGore() const;   // tarih (yyyy-MM-dd) -> toplam

    struct Toplam {
        int bugun = 0, hafta = 0, pomodoro = 0;
    };
    Toplam Toplamlar() const;

private:
    std::wstring yol_;
};
