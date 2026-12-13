#pragma once
#include <map>
#include <string>
#include <vector>

// Calisma gunlugu: her oturum CSV'ye bir satir olarak yazilir.
// tarih;baslangic;bitis;dakika;kacma_denemesi;devam_edilen;detay;mola_dk;pomodoro;ders
// (Eski surumlerin dosyalari okunur; ilk yazista baslik guncellenir.)

struct GunVerisi {
    int dk = 0;
    int pomo = 0;
    int mola = 0;
    int kacma = 0;
};

struct OturumKaydi {
    std::wstring tarih, baslangic, bitis, detay, ders;
    int dk = 0, kacma = 0, devam = 0, molaDk = 0, pomodoro = 0;
};

// Gunlukteki bir satir, istatistikler icin
struct Kayit {
    std::wstring tarih, ders;   // ders bossa etiketsiz
    int dk = 0, pomo = 0, mola = 0, kacma = 0;
};

class Gunluk {
public:
    void DosyaAyarla(const std::wstring& yol) { yol_ = yol; }
    const std::wstring& Dosya() const { return yol_; }

    // Basarisiz olursa (dosya kilitliyse vb.) yedek dosyaya yazar ve false dondurur.
    bool Yaz(const OturumKaydi& kayit, std::wstring* yedekYolu = nullptr);

    std::vector<Kayit> Kayitlar() const;
    std::map<std::wstring, GunVerisi> GunlereGore() const { return GunlereTopla(Kayitlar()); }
    std::wstring SonDers() const;   // en son etiketlenen oturumun dersi

    // tarih (yyyy-MM-dd) -> toplam. ders verilirse sadece o dersin satirlari.
    static std::map<std::wstring, GunVerisi> GunlereTopla(const std::vector<Kayit>& kayitlar,
                                                         const std::wstring* ders = nullptr);

    struct Toplam {
        int bugun = 0, hafta = 0, pomodoro = 0;
    };
    Toplam Toplamlar() const;

private:
    std::wstring yol_;
};
