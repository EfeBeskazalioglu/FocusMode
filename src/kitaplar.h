#pragma once
#include <map>
#include <string>
#include <vector>

// Okuma: hangi oturumun okuma sayildigi ve okunmakta olan kitaplarin listesi.
//
// Etiketler: "Okuma" (kitabi belli degil), "Okuma: <kitap>" (secim kutusundan) ve "Kuran" (elle eklenmis etiket).
// Gunlukte ders alanina yazilir; bunlarin disindaki her oturum calismadir.
//
// Kitaplar ayarlardaki klasorden okunur: her kitap bir Markdown notudur (Obsidian gibi) ve basindaki
// frontmatter'da "durum: okunuyor" yazanlar secim kutusunda cikar. Notlara hicbir sey yazilmaz.

bool OkumaMi(const std::wstring& ders);
std::wstring OkumaKitabi(const std::wstring& ders);   // "Okuma: X" -> "X"; degilse bos
std::wstring OkumaEtiketi(const std::wstring& kitap);
std::wstring KisaAd(const std::wstring& ders, size_t enFazla = 32);   // dar yerler icin: kitap adi ya da ders, kisaltilmis

// Listede/filtrede secilen ders, gunlukteki ders etiketini kapsiyor mu? "Okuma" butun kitaplari kapsar.
bool DersKapsar(const std::wstring& secilen, const std::wstring& ders);

// Notun frontmatter'inda "durum: okunuyor" yaziyor mu
bool OkunuyorMu(const std::wstring& notMetni);

// Secim kutusunun listesi: once ayarlardaki dersler (rakamlari kitap sayisina gore kaymasin), sonra kitaplar,
// en sonda notu henuz acilmamis kitap icin "Okuma" (ayarlarda varsa). Kitap yoksa liste oldugu gibi kalir.
std::vector<std::wstring> DersSecenekleri(const std::vector<std::wstring>& dersler,
                                          const std::vector<std::wstring>& kitaplar);

class Kitaplar {
public:
    void KlasorAyarla(const std::wstring& klasor);   // bossa ozellik kapali
    bool KlasorVar() const;
    // Okunmakta olan kitaplar (not adlari, alfabetik). Klasor okunamazsa bos.
    std::vector<std::wstring> Okunanlar();

private:
    struct Bilgi {
        unsigned long long zaman = 0, boy = 0;
        bool okunuyor = false;
    };
    std::wstring klasor_;                     // "\" ile biter
    std::map<std::wstring, Bilgi> onbellek_;   // degismeyen notlar yeniden okunmaz (senkronize klasor yavas olabilir)
};
