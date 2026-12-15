#pragma once
#include <windows.h>

#include <map>
#include <set>
#include <string>
#include <vector>

// Liste: her gun / belli gunlerde / haftada bir yapilan seyler ve tek seferlik yapilacaklar.
//
// Maddeler gunlugun yanindaki calisma_listesi.txt'de durur (seyrek degisir, tek dosya):
//   id;tur;gunler;ders;madde
// Isaretlemeler her bilgisayarin kendi dosyasina eklenir (calisma_listesi.<BILGISAYAR>.csv):
//   tarih;saat;id;durum      (durum 1: yapildi, 0: geri alindi)
// Okurken butun bilgisayarlarin isaretleri tarih ve saate gore birlestirilir; sonuncusu gecerlidir.
// Gecmis gunlerin yapilmayanlari hicbir yerde gosterilmez: her gun liste temiz baslar.

enum class MaddeTuru { HerGun, Gunler, Haftalik, Tek };

struct Madde {
    std::wstring id, metin;
    MaddeTuru tur = MaddeTuru::HerGun;
    int gunler = 0;       // Gunler icin: bit (1 << wDayOfWeek), 0 = Pazar
    std::wstring ders;    // bossa derse bagli degil (Tek'te kullanilmaz)
};

struct MaddeDurumu {
    bool yapildi = false;    // elle isaretlendi
    bool otomatik = false;   // bagli derste calisildigi icin yapildi sayiliyor
    std::wstring saat;       // elle isaretlendiyse HH:mm
    std::wstring tarih;      // son isaretin tarihi (Tek icin)
    bool Tamam() const { return yapildi || otomatik; }
};

class Liste {
public:
    // klasor: gunlugun bulundugu klasor ("\" ile biter)
    void DosyaAyarla(const std::wstring& klasor);
    const std::wstring& TanimDosyasi() const { return tanimYolu_; }

    void Yukle();   // iki dosyayi da yeniden oku
    const std::vector<Madde>& Maddeler() const { return maddeler_; }

    // Butun listeyi yazar. Okunduktan sonra dosya baska yerde degismisse yazmaz, yeniden yukler ve false doner.
    bool Kaydet(const std::vector<Madde>& yeni, std::wstring& hata);
    // Tek bir madde ekler (dosyanin o anki haline); id bossa uretilir.
    bool Ekle(Madde m, std::wstring& hata);
    bool Isaretle(const std::wstring& id, bool yapildi);

    // bugun: tarih metni (yyyy-MM-dd); haftaBasi: bu haftanin Pazartesi'si
    static bool BugunGorunur(const Madde& m, const SYSTEMTIME& bugun);
    MaddeDurumu Durum(const Madde& m, const std::wstring& bugun, const std::wstring& haftaBasi,
                      const std::set<std::wstring>& bugunDersler, const std::set<std::wstring>& haftaDersler) const;

    // Bildirim icin: bugun gorunen ve henuz yapilmamis maddeler (calisilan dersler verilir)
    std::vector<Madde> Bekleyenler(const std::set<std::wstring>& bugunDersler,
                                   const std::set<std::wstring>& haftaDersler) const;

    static std::wstring YeniId(const std::vector<Madde>& mevcut);

private:
    struct Isaret {
        std::wstring tarih, saat;   // saat HH:mm:ss
        bool yapildi = false;
    };
    std::wstring tanimYolu_, isaretTemel_, isaretYolu_;
    std::vector<Madde> maddeler_;
    std::wstring ham_;   // okunan tanim dosyasi (degisiklik kontrolu icin)
    std::map<std::wstring, std::vector<Isaret>> isaretler_;   // id -> zamana gore sirali
};
