#pragma once
#include <string>
#include <vector>

// Hizli notlar: calisirken akla takilan seyler. Her satir: tarih <TAB> saat <TAB> metin
// Gunluk gibi her bilgisayar kendi dosyasina yazar (calisma_notlari.<BILGISAYAR>.txt), hepsi birlikte okunur.
struct Not {
    std::wstring tarih;   // yyyy-MM-dd
    std::wstring saat;    // HH:mm
    std::wstring metin;
    std::wstring dosya;   // okundugu dosya
};

class Notlar {
public:
    void DosyaAyarla(const std::wstring& temel);
    const std::wstring& Dosya() const { return yol_; }   // bu bilgisayarin dosyasi

    bool Ekle(const std::wstring& metin);
    std::vector<Not> Hepsi() const;   // tum dosyalardan, eskiden yeniye
    bool Sil(const Not& silinecek);   // ayni tarih, saat ve metne sahip ilk kaydi siler

private:
    std::wstring temel_, yol_;
};
