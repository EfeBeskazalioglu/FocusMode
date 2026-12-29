#pragma once
#include <map>
#include <string>
#include <vector>

// Calisma gunlugu: her oturum CSV'ye bir satir olarak yazilir.
// tarih;baslangic;bitis;dakika;kacma_denemesi;devam_edilen;detay;mola_dk;pomodoro;ders
// (Eski surumlerin dosyalari okunur; ilk yazista baslik guncellenir.)
// Her bilgisayar ayarlardaki dosyanin yanina kendi dosyasina yazar (calisma_gunlugu.<BILGISAYAR>.csv);
// okurken temel dosya ve butun bilgisayarlarin dosyalari birlikte okunur.

struct GunVerisi {
    int dk = 0;      // calisma
    int okuma = 0;   // okuma ayri sayilir (bkz. kitaplar.h); pomodoro, mola ve kacma ikisini de kapsar
    int pomo = 0;
    int mola = 0;
    int kacma = 0;
};

struct OturumKaydi {
    std::wstring tarih, baslangic, bitis, detay, ders;
    int dk = 0, kacma = 0, devam = 0, molaDk = 0, pomodoro = 0;
};

// Gunlukteki bir satir
struct Kayit {
    std::wstring tarih, ders;   // ders bossa etiketsiz
    int dk = 0, pomo = 0, mola = 0, kacma = 0;
    std::wstring baslangic, bitis, detay;
    int devam = 0;
    // Nereden okundu (duzenleme icin): dosya, satir sirasi ve satirin kendisi
    std::wstring dosya, ham;
    int satir = -1;
};

class Gunluk {
public:
    void DosyaAyarla(const std::wstring& temel);   // ayarlardaki dosya
    const std::wstring& Dosya() const { return yol_; }   // bu bilgisayarin yazdigi dosya

    // Basarisiz olursa (dosya kilitliyse vb.) yedek dosyaya yazar ve false dondurur.
    bool Yaz(const OturumKaydi& kayit, std::wstring* yedekYolu = nullptr);

    std::vector<Kayit> Kayitlar() const;   // tum dosyalardan, tarih ve saate gore sirali

    // Tek satirin CSV hali ve geri cozulmesi (baslik ve bozuk satirda false)
    static std::wstring SatirMetni(const OturumKaydi& k);
    static bool SatirCoz(const std::wstring& satir, Kayit& k);
    static OturumKaydi KayittanOturum(const Kayit& k);

    // Kayitlari duzeltir/siler (kendi dosyalarinda) ve yenilerini ekler (bu bilgisayarin dosyasina).
    // Okunduktan sonra dosya degismisse hicbir sey yazilmaz ve false doner.
    bool Duzenle(const std::vector<Kayit>& silinen, const std::vector<std::pair<Kayit, Kayit>>& degisen,
                 const std::vector<OturumKaydi>& eklenen, std::wstring& hata);
    std::map<std::wstring, GunVerisi> GunlereGore() const { return GunlereTopla(Kayitlar()); }
    std::wstring SonDers() const;   // en son etiketlenen oturumun dersi

    // tarih (yyyy-MM-dd) -> toplam. ders verilirse sadece o dersin satirlari; suresi okuma da olsa dk'ya yazilir.
    // "Okuma" verilirse butun kitaplar.
    static std::map<std::wstring, GunVerisi> GunlereTopla(const std::vector<Kayit>& kayitlar,
                                                         const std::wstring* ders = nullptr);

    struct Toplam {
        int bugun = 0, hafta = 0;             // calisma
        int bugunOkuma = 0, haftaOkuma = 0;   // okuma
        int pomodoro = 0;                     // bugun, ikisi birlikte
    };
    Toplam Toplamlar() const;

private:
    std::wstring temel_, yol_;
};
