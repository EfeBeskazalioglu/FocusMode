#pragma once
#include <regex>
#include <string>
#include <vector>

// Engellenecek bir uygulama: exe adlarindan biri, exe yolunda gecen bir parca ve/veya pencere basligi
struct UygulamaKurali {
    std::wstring ad;
    std::vector<std::wstring> exeler;
    std::wstring yol;
    bool baslikVar = false;
    std::wstring baslikDesen;   // INI'deki ham regex metni
    std::wregex baslik;
};

// Engellenecek bir site: tarayici sekme basligi icin regex
struct SiteKurali {
    std::wstring ad;
    std::wstring baslikDesen;   // INI'deki ham regex metni
    std::wregex baslik;
};

struct Ayarlar {
    // [Kisayollar]
    std::wstring baslatTusu = L"Win+F9";
    std::wstring bitirTusu = L"Win+F10";
    std::wstring molaTusu = L"Win+F12";
    std::wstring notTusu = L"Win+F8";

    // [Masaustu]  mod: claude | mevcut | sabit
    std::wstring masaustuModu = L"claude";
    int calismaMasaustu = 2;
    int evMasaustu = 1;

    // [Uygulamalar]
    bool claudeAc = true;
    std::wstring claudeAppId = L"Claude_pzs8sxrjxfjjc!Claude";
    bool tarayiciAc = true;
    std::wstring tarayiciExe = L"C:\\Program Files\\BraveSoftware\\Brave-Browser\\Application\\brave.exe";
    std::wstring tarayiciUrl;
    bool ikonlariGizle = true;
    bool steamKapat = true;
    std::wstring steamExe = L"C:\\Program Files (x86)\\Steam\\steam.exe";

    // [Pomodoro]
    int molaOneriDk = 25;
    int molaOneriTekrarDk = 5;
    int molaDk = 5;
    int molaHatirlatmaDk = 5;
    int uzunMolaHer = 4;
    int uzunMolaDk = 20;
    int pomodoroMinDk = 20;
    int hareketsizSoruDk = 30;

    // [Dersler]  Win+F9'da secilen ders/konu listesi (bossa secim kutusu acilmaz)
    std::vector<std::wstring> dersler;
    std::wstring kitapKlasoru;   // kitap notlarinin klasoru (bossa kitaplar listelenmez)

    // [Gunluk]
    std::wstring gunlukDosyasi;   // bossa exe'nin yaninda

    // [Genel]
    bool guncellemeKontrol = true;   // GitHub'da yeni surum var mi diye bak

    // [Engelleme]
    int tekrarSuresiSn = 60;
    int izinDk = 10;
    std::vector<std::wstring> tarayicilar;
    std::vector<std::wstring> haricYollar;
    std::vector<UygulamaKurali> uygulamalar;
    std::vector<SiteKurali> siteler;
};

std::wstring VarsayilanAyarYolu();   // exe'nin yanindaki calisma_modu.ini

// Dosya yoksa varsayilan ayarlarla olusturur. Sorunlu satirlar 'uyarilar'a eklenir.
bool AyarDosyasiniOku(const std::wstring& yol, Ayarlar& ayar, std::vector<std::wstring>& uyarilar);

// INI metnini cozer (dosyaya dokunmaz)
Ayarlar AyarMetniniCoz(const std::wstring& icerik, std::vector<std::wstring>& uyarilar);

// Ayarlari aciklamalariyla birlikte INI metnine cevirir (varsayilan dosyayla ayni bicim)
std::wstring AyarMetni(const Ayarlar& ayar);

// INI'yi yeniden yazar; eski dosya yol + ".bak" olarak saklanir
bool AyarDosyasiniYaz(const std::wstring& yol, const Ayarlar& ayar);

// Kisayol metni ("Ctrl+Win+F9") -> RegisterHotKey degerleri. Gecersizse false.
bool KisayolCoz(const std::wstring& metin, unsigned& mod, unsigned& vk);
