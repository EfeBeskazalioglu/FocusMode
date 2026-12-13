#include "ayarlar.h"

#include <map>

#include "util.h"

namespace {

const char* VARSAYILAN_INI = R"INI(; Çalışma Modu ayarları
; Değiştirdikten sonra tray menüsünden "Ayarları yeniden yükle" de.
; ; veya # ile başlayan satırlar açıklamadır.

[Kisayollar]
; Örnekler: Win+F9, Ctrl+Win+F9, Ctrl+Alt+K
; Win+F11 kullanma: Windows'ta Xbox modunu açıyor.
baslat = Win+F9
bitir = Win+F10
mola = Win+F12
; Hızlı not kutusu: aklına takılanı yaz, molada önüne gelsin
not = Win+F8

[Masaustu]
; claude : Claude hangi masaüstünde açıksa oraya geç (Claude kapalıysa bulunduğun yerde kal)
; mevcut : bulunduğun masaüstünde kal
; sabit  : her zaman calisma_masaustu'ne geç, bitince ev_masaustu'ne dön
mod = claude
calisma_masaustu = 2
ev_masaustu = 1

[Uygulamalar]
claude_ac = evet
claude_appid = Claude_pzs8sxrjxfjjc!Claude
tarayici_ac = evet
tarayici_exe = C:\Program Files\BraveSoftware\Brave-Browser\Application\brave.exe
; Boş bırakırsan yeni sekme açılır
tarayici_url =
ikonlari_gizle = evet
steam_kapat = evet
steam_exe = C:\Program Files (x86)\Steam\steam.exe

[Pomodoro]
; 0 yazarsan o özellik kapanır
mola_oneri_dk = 25
mola_oneri_tekrar_dk = 5
mola_dk = 5
mola_hatirlatma_dk = 5
uzun_mola_her = 4
uzun_mola_dk = 20
pomodoro_min_dk = 20
hareketsiz_soru_dk = 30

[Dersler]
; Win+F9'a basınca ne çalıştığını seçersin; istatistikler derse göre ayrılır.
; Her ders için bir "ders =" satırı yaz (en fazla 9 tanesi rakamla seçilir).
; Hiç ders yoksa seçim kutusu açılmaz, oturum etiketsiz başlar.
; ders = Matematik
; ders = Fizik

[Gunluk]
; Çalışma günlüğü (CSV). Boş bırakırsan exe'nin yanındaki calisma_gunlugu.csv kullanılır.
; Birden fazla bilgisayarda aynı günlüğü kullanmak için senkronize bir klasör ver.
; %USERPROFILE% gibi değişkenler kullanılabilir.
dosya =

[Engelleme]
; Uyarıdan sonra bu kadar saniye içinde tekrar açarsan izin verilir
tekrar_suresi_sn = 60
; İzin verilince kaç dakika rahat bırakılsın
izin_dk = 10
tarayicilar = brave.exe, msedge.exe, chrome.exe, firefox.exe, opera.exe

; Oyun sayılmayacak programlar (exe yolunda geçen parça). Birden fazla "yol =" satırı yazılabilir.
[Haric]
yol = \wallpaper_engine\

; Uygulama kuralları
;   exe    = exe adları (virgülle)
;   yol    = exe yolunda geçen parça
;   baslik = pencere başlığı için regex (büyük/küçük harf duyarsız)
; Verilen koşulların hepsi tutarsa pencere engellenir.
[Uygulama: Steam]
exe = steam.exe, steamwebhelper.exe

[Uygulama: Steam oyunu]
yol = \steamapps\common\

[Uygulama: Epic]
yol = \Epic Games\

[Uygulama: Riot]
yol = \Riot Games\

[Uygulama: Battle.net]
yol = \Battle.net\

[Uygulama: BlueStacks]
exe = HD-Player.exe, BlueStacks X.exe

[Uygulama: Minecraft]
exe = Minecraft.exe, MinecraftLauncher.exe, CurseForge.exe

[Uygulama: Minecraft]
exe = javaw.exe
baslik = minecraft

; Site kuralları: tarayıcı sekme başlığında aranan regex
; (Başlığında "Claude" geçen sekmeler hiçbir zaman engellenmez.)
[Site: Twitch]
baslik = \btwitch\b

[Site: Reddit]
baslik = \breddit\b

[Site: X]
baslik = \s/\sX(?:\sand \d+ more pages?)?(?:\s-\s|$)

[Site: Instagram]
baslik = \binstagram\b
)INI";

bool Mantiksal(const std::wstring& s, bool varsayilan) {
    std::wstring k = util::Kucuk(util::Kirp(s));
    if (k == L"evet" || k == L"true" || k == L"1" || k == L"acik" || k == L"açık") return true;
    if (k == L"hayir" || k == L"hayır" || k == L"false" || k == L"0" || k == L"kapali" || k == L"kapalı")
        return false;
    return varsayilan;
}

std::wregex Derle(const std::wstring& desen) {
    return std::wregex(desen, std::regex_constants::ECMAScript | std::regex_constants::icase);
}

}  // namespace

std::wstring VarsayilanAyarYolu() { return util::ExeKlasoru() + L"\\calisma_modu.ini"; }

bool AyarDosyasiniOku(const std::wstring& yol, Ayarlar& ayar, std::vector<std::wstring>& uyarilar) {
    if (!util::DosyaVar(yol)) {
        if (!util::DosyaYaz(yol, util::Genislet(VARSAYILAN_INI), true))
            uyarilar.push_back(L"Ayar dosyası oluşturulamadı: " + yol);
    }
    std::wstring icerik;
    if (!util::DosyaOku(yol, icerik)) {
        uyarilar.push_back(L"Ayar dosyası okunamadı: " + yol);
        ayar = Ayarlar{};
        return false;
    }

    Ayarlar a;
    std::map<std::wstring, std::wstring> degerler;   // "bolum.anahtar" -> deger
    enum class Tur { Genel, Uygulama, Site } tur = Tur::Genel;
    std::wstring bolum, siteAdi;
    int satirNo = 0;

    for (std::wstring satir : util::Bol(icerik, L'\n')) {
        satirNo++;
        satir = util::Kirp(satir);
        if (satir.empty() || satir[0] == L';' || satir[0] == L'#') continue;

        if (satir.front() == L'[' && satir.back() == L']') {
            bolum = util::Kirp(satir.substr(1, satir.size() - 2));
            std::wstring kucuk = util::Kucuk(bolum);
            size_t iki = bolum.find(L':');
            if (kucuk.rfind(L"uygulama:", 0) == 0) {
                tur = Tur::Uygulama;
                UygulamaKurali k;
                k.ad = util::Kirp(bolum.substr(iki + 1));
                a.uygulamalar.push_back(k);
            } else if (kucuk.rfind(L"site:", 0) == 0) {
                tur = Tur::Site;
                siteAdi = util::Kirp(bolum.substr(iki + 1));
            } else {
                tur = Tur::Genel;
            }
            continue;
        }

        size_t esit = satir.find(L'=');
        if (esit == std::wstring::npos) {
            uyarilar.push_back(L"Ayar satırı anlaşılamadı (satır " + std::to_wstring(satirNo) + L")");
            continue;
        }
        std::wstring anahtar = util::Kucuk(util::Kirp(satir.substr(0, esit)));
        std::wstring deger = util::Kirp(satir.substr(esit + 1));

        if (tur == Tur::Uygulama) {
            UygulamaKurali& k = a.uygulamalar.back();
            if (anahtar == L"exe") {
                for (auto& e : util::Bol(deger, L','))
                    if (!util::Kirp(e).empty()) k.exeler.push_back(util::Kirp(e));
            } else if (anahtar == L"yol") {
                k.yol = deger;
            } else if (anahtar == L"baslik" && !deger.empty()) {
                try {
                    k.baslik = Derle(deger);
                    k.baslikVar = true;
                } catch (const std::regex_error&) {
                    uyarilar.push_back(L"Geçersiz başlık regex'i: " + k.ad);
                }
            }
        } else if (tur == Tur::Site) {
            if (anahtar == L"baslik" && !deger.empty()) {
                try {
                    a.siteler.push_back(SiteKurali{siteAdi, Derle(deger)});
                } catch (const std::regex_error&) {
                    uyarilar.push_back(L"Geçersiz site regex'i: " + siteAdi);
                }
            }
        } else if (util::Kucuk(bolum) == L"haric" && anahtar == L"yol") {
            if (!deger.empty()) a.haricYollar.push_back(deger);
        } else if (util::Kucuk(bolum) == L"dersler" && anahtar == L"ders") {
            if (!deger.empty()) a.dersler.push_back(deger);
        } else {
            degerler[util::Kucuk(bolum) + L"." + anahtar] = deger;
        }
    }

    auto metin = [&](const wchar_t* k, std::wstring& hedef) {
        auto it = degerler.find(k);
        if (it != degerler.end()) hedef = it->second;
    };
    auto sayi = [&](const wchar_t* k, int& hedef) {
        auto it = degerler.find(k);
        if (it == degerler.end()) return;
        int v = 0;
        if (util::TamSayi(it->second, v) && v >= 0)
            hedef = v;
        else
            uyarilar.push_back(std::wstring(L"Sayı olmalı: ") + k);
    };
    auto mantik = [&](const wchar_t* k, bool& hedef) {
        auto it = degerler.find(k);
        if (it != degerler.end()) hedef = Mantiksal(it->second, hedef);
    };

    metin(L"kisayollar.baslat", a.baslatTusu);
    metin(L"kisayollar.bitir", a.bitirTusu);
    metin(L"kisayollar.mola", a.molaTusu);
    metin(L"kisayollar.not", a.notTusu);

    metin(L"masaustu.mod", a.masaustuModu);
    sayi(L"masaustu.calisma_masaustu", a.calismaMasaustu);
    sayi(L"masaustu.ev_masaustu", a.evMasaustu);

    mantik(L"uygulamalar.claude_ac", a.claudeAc);
    metin(L"uygulamalar.claude_appid", a.claudeAppId);
    mantik(L"uygulamalar.tarayici_ac", a.tarayiciAc);
    metin(L"uygulamalar.tarayici_exe", a.tarayiciExe);
    metin(L"uygulamalar.tarayici_url", a.tarayiciUrl);
    mantik(L"uygulamalar.ikonlari_gizle", a.ikonlariGizle);
    mantik(L"uygulamalar.steam_kapat", a.steamKapat);
    metin(L"uygulamalar.steam_exe", a.steamExe);

    sayi(L"pomodoro.mola_oneri_dk", a.molaOneriDk);
    sayi(L"pomodoro.mola_oneri_tekrar_dk", a.molaOneriTekrarDk);
    sayi(L"pomodoro.mola_dk", a.molaDk);
    sayi(L"pomodoro.mola_hatirlatma_dk", a.molaHatirlatmaDk);
    sayi(L"pomodoro.uzun_mola_her", a.uzunMolaHer);
    sayi(L"pomodoro.uzun_mola_dk", a.uzunMolaDk);
    sayi(L"pomodoro.pomodoro_min_dk", a.pomodoroMinDk);
    sayi(L"pomodoro.hareketsiz_soru_dk", a.hareketsizSoruDk);

    metin(L"gunluk.dosya", a.gunlukDosyasi);

    sayi(L"engelleme.tekrar_suresi_sn", a.tekrarSuresiSn);
    sayi(L"engelleme.izin_dk", a.izinDk);
    std::wstring tarayicilar = L"brave.exe, msedge.exe, chrome.exe, firefox.exe, opera.exe";
    metin(L"engelleme.tarayicilar", tarayicilar);
    for (auto& t : util::Bol(tarayicilar, L','))
        if (!util::Kirp(t).empty()) a.tarayicilar.push_back(util::Kirp(t));

    if (a.molaHatirlatmaDk < 1) a.molaHatirlatmaDk = 1;
    if (a.molaOneriTekrarDk < 1) a.molaOneriTekrarDk = 1;
    if (a.calismaMasaustu < 1) a.calismaMasaustu = 1;
    if (a.evMasaustu < 1) a.evMasaustu = 1;

    ayar = std::move(a);
    return true;
}
