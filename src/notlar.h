#pragma once
#include <string>
#include <vector>

// Hizli notlar: calisirken akla takilan seyler. Her satir: tarih <TAB> saat <TAB> metin
struct Not {
    std::wstring tarih;   // yyyy-MM-dd
    std::wstring saat;    // HH:mm
    std::wstring metin;
};

class Notlar {
public:
    void DosyaAyarla(const std::wstring& yol) { yol_ = yol; }
    const std::wstring& Dosya() const { return yol_; }

    bool Ekle(const std::wstring& metin);
    std::vector<Not> Hepsi() const;   // eskiden yeniye
    bool Sil(const Not& silinecek);   // ayni tarih, saat ve metne sahip ilk kaydi siler

private:
    std::wstring yol_;
};
