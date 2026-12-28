#include "ayarlar.h"

#include <map>

#include "util.h"

namespace {

// Ilk calistirmada yazilan kurallar
Ayarlar VarsayilanAyarlar() {
    Ayarlar a;
    a.tarayicilar = {L"brave.exe", L"msedge.exe", L"chrome.exe", L"firefox.exe", L"opera.exe"};
    a.haricYollar = {L"\\wallpaper_engine\\"};
    auto uyg = [&](const wchar_t* ad, std::vector<std::wstring> exeler, const wchar_t* yol, const wchar_t* baslik) {
        UygulamaKurali k;
        k.ad = ad;
        k.exeler = std::move(exeler);
        k.yol = yol;
        k.baslikDesen = baslik;
        a.uygulamalar.push_back(std::move(k));
    };
    uyg(L"Steam", {L"steam.exe", L"steamwebhelper.exe"}, L"", L"");
    uyg(L"Steam oyunu", {}, L"\\steamapps\\common\\", L"");
    uyg(L"Epic", {}, L"\\Epic Games\\", L"");
    uyg(L"Riot", {}, L"\\Riot Games\\", L"");
    uyg(L"Battle.net", {}, L"\\Battle.net\\", L"");
    uyg(L"BlueStacks", {L"HD-Player.exe", L"BlueStacks X.exe"}, L"", L"");
    uyg(L"Minecraft", {L"Minecraft.exe", L"MinecraftLauncher.exe", L"CurseForge.exe"}, L"", L"");
    uyg(L"Minecraft", {L"javaw.exe"}, L"", L"minecraft");
    auto site = [&](const wchar_t* ad, const wchar_t* desen) {
        SiteKurali k;
        k.ad = ad;
        k.baslikDesen = desen;
        a.siteler.push_back(std::move(k));
    };
    site(L"Twitch", L"\\btwitch\\b");
    site(L"Reddit", L"\\breddit\\b");
    site(L"X", L"\\s/\\sX(?:\\sand \\d+ more pages?)?(?:\\s-\\s|$)");
    site(L"Instagram", L"\\binstagram\\b");
    return a;
}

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
        if (!util::DosyaYaz(yol, AyarMetni(VarsayilanAyarlar()), true))
            uyarilar.push_back(L"Ayar dosyası oluşturulamadı: " + yol);
    }
    std::wstring icerik;
    if (!util::DosyaOku(yol, icerik)) {
        uyarilar.push_back(L"Ayar dosyası okunamadı: " + yol);
        ayar = Ayarlar{};
        return false;
    }
    ayar = AyarMetniniCoz(icerik, uyarilar);
    return true;
}

Ayarlar AyarMetniniCoz(const std::wstring& icerik, std::vector<std::wstring>& uyarilar) {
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
                k.baslikDesen = deger;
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
                    a.siteler.push_back(SiteKurali{siteAdi, deger, Derle(deger)});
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

    metin(L"dersler.kitap_klasoru", a.kitapKlasoru);
    metin(L"gunluk.dosya", a.gunlukDosyasi);
    mantik(L"genel.guncelleme_kontrol", a.guncellemeKontrol);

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

    return a;
}

namespace {

std::wstring Evet(bool b) { return b ? L"evet" : L"hayir"; }

std::wstring Birlestir(const std::vector<std::wstring>& liste) {
    std::wstring s;
    for (const auto& x : liste) s += (s.empty() ? L"" : L", ") + x;
    return s;
}

// Deger satir sonu icermesin (INI tek satirlik)
std::wstring Tek(std::wstring s) {
    for (wchar_t& c : s)
        if (c == L'\r' || c == L'\n') c = L' ';
    return util::Kirp(s);
}

}  // namespace

std::wstring AyarMetni(const Ayarlar& a) {
    std::wstring m;
    auto satir = [&](const std::wstring& s) { m += s + L"\n"; };
    auto deger = [&](const wchar_t* anahtar, const std::wstring& v) {
        std::wstring t = Tek(v);
        m += std::wstring(anahtar) + (t.empty() ? L" =" : L" = " + t) + L"\n";
    };
    auto sayi = [&](const wchar_t* anahtar, int v) { deger(anahtar, std::to_wstring(v)); };

    satir(L"; FocusMode ayarları");
    satir(L"; İstatistik penceresindeki Ayarlar sayfasından düzenleyebilirsin. Elle değiştirirsen");
    satir(L"; tray menüsünden \"Ayarları yeniden yükle\" de.");
    satir(L"; ; veya # ile başlayan satırlar açıklamadır.");
    satir(L"");
    satir(L"[Kisayollar]");
    satir(L"; Örnekler: Win+F9, Ctrl+Win+F9, Ctrl+Alt+K");
    satir(L"; Win+F11 kullanma: Windows'ta Xbox modunu açıyor.");
    deger(L"baslat", a.baslatTusu);
    deger(L"bitir", a.bitirTusu);
    deger(L"mola", a.molaTusu);
    satir(L"; Hızlı not kutusu: aklına takılanı yaz, molada önüne gelsin");
    deger(L"not", a.notTusu);
    satir(L"");
    satir(L"[Masaustu]");
    satir(L"; claude : Claude hangi masaüstünde açıksa oraya geç (Claude kapalıysa bulunduğun yerde kal)");
    satir(L"; mevcut : bulunduğun masaüstünde kal");
    satir(L"; sabit  : her zaman calisma_masaustu'ne geç, bitince ev_masaustu'ne dön");
    deger(L"mod", a.masaustuModu);
    sayi(L"calisma_masaustu", a.calismaMasaustu);
    sayi(L"ev_masaustu", a.evMasaustu);
    satir(L"");
    satir(L"[Uygulamalar]");
    deger(L"claude_ac", Evet(a.claudeAc));
    deger(L"claude_appid", a.claudeAppId);
    deger(L"tarayici_ac", Evet(a.tarayiciAc));
    deger(L"tarayici_exe", a.tarayiciExe);
    satir(L"; Boş bırakırsan yeni sekme açılır");
    deger(L"tarayici_url", a.tarayiciUrl);
    deger(L"ikonlari_gizle", Evet(a.ikonlariGizle));
    deger(L"steam_kapat", Evet(a.steamKapat));
    deger(L"steam_exe", a.steamExe);
    satir(L"");
    satir(L"[Pomodoro]");
    satir(L"; 0 yazarsan o özellik kapanır");
    sayi(L"mola_oneri_dk", a.molaOneriDk);
    sayi(L"mola_oneri_tekrar_dk", a.molaOneriTekrarDk);
    sayi(L"mola_dk", a.molaDk);
    sayi(L"mola_hatirlatma_dk", a.molaHatirlatmaDk);
    sayi(L"uzun_mola_her", a.uzunMolaHer);
    sayi(L"uzun_mola_dk", a.uzunMolaDk);
    sayi(L"pomodoro_min_dk", a.pomodoroMinDk);
    sayi(L"hareketsiz_soru_dk", a.hareketsizSoruDk);
    satir(L"");
    satir(L"[Dersler]");
    satir(L"; Win+F9'a basınca ne çalıştığını seçersin; istatistikler derse göre ayrılır.");
    satir(L"; Her ders için bir \"ders =\" satırı yaz (en fazla 9 tanesi rakamla seçilir).");
    satir(L"; Hiç ders yoksa seçim kutusu açılmaz, oturum etiketsiz başlar.");
    if (a.dersler.empty()) {
        satir(L"; ders = Matematik");
        satir(L"; ders = Fizik");
    }
    for (const auto& d : a.dersler)
        if (!Tek(d).empty()) deger(L"ders", d);
    satir(L"; Kitap notlarının klasörü (Obsidian gibi, .md dosyaları). Başında \"durum: okunuyor\" yazan notlar");
    satir(L"; seçim kutusunda \"Okuma: <not adı>\" olarak çıkar. Notlara dokunulmaz. Boşsa kapalı.");
    deger(L"kitap_klasoru", a.kitapKlasoru);
    satir(L"");
    satir(L"[Gunluk]");
    satir(L"; Çalışma günlüğü (CSV). Boş bırakırsan exe'nin yanındaki calisma_gunlugu.csv kullanılır.");
    satir(L"; Birden fazla bilgisayarda aynı günlüğü kullanmak için senkronize bir klasör ver.");
    satir(L"; Her bilgisayar yanına kendi dosyasını yazar (calisma_gunlugu.<BILGISAYAR>.csv),");
    satir(L"; istatistikler hepsini birlikte okur. Böylece Drive'da çakışma kopyası oluşmaz.");
    satir(L"; %USERPROFILE% gibi değişkenler kullanılabilir.");
    deger(L"dosya", a.gunlukDosyasi);
    satir(L"");
    satir(L"[Genel]");
    satir(L"; Açılıştan 1 dk sonra ve günde bir GitHub'da yeni sürüm var mı diye bakılır.");
    satir(L"; Yeni sürüm varsa tray menüsünde \"Güncelle\" çıkar; kendiliğinden kurulmaz.");
    deger(L"guncelleme_kontrol", Evet(a.guncellemeKontrol));
    satir(L"");
    satir(L"[Engelleme]");
    satir(L"; Uyarıdan sonra bu kadar saniye içinde tekrar açarsan izin verilir");
    sayi(L"tekrar_suresi_sn", a.tekrarSuresiSn);
    satir(L"; İzin verilince kaç dakika rahat bırakılsın");
    sayi(L"izin_dk", a.izinDk);
    deger(L"tarayicilar", Birlestir(a.tarayicilar));
    satir(L"");
    satir(L"; Oyun sayılmayacak programlar (exe yolunda geçen parça). Birden fazla \"yol =\" satırı yazılabilir.");
    satir(L"[Haric]");
    for (const auto& y : a.haricYollar)
        if (!Tek(y).empty()) deger(L"yol", y);
    satir(L"");
    satir(L"; Uygulama kuralları");
    satir(L";   exe    = exe adları (virgülle)");
    satir(L";   yol    = exe yolunda geçen parça");
    satir(L";   baslik = pencere başlığı için regex (büyük/küçük harf duyarsız)");
    satir(L"; Verilen koşulların hepsi tutarsa pencere engellenir.");
    if (a.uygulamalar.empty()) satir(L"");
    for (const auto& k : a.uygulamalar) {
        satir(L"[Uygulama: " + Tek(k.ad) + L"]");
        if (!k.exeler.empty()) deger(L"exe", Birlestir(k.exeler));
        if (!Tek(k.yol).empty()) deger(L"yol", k.yol);
        if (!Tek(k.baslikDesen).empty()) deger(L"baslik", k.baslikDesen);
        satir(L"");
    }
    satir(L"; Site kuralları: tarayıcı sekme başlığında aranan regex");
    satir(L"; (Başlığında \"Claude\" geçen sekmeler hiçbir zaman engellenmez.)");
    for (const auto& k : a.siteler) {
        satir(L"[Site: " + Tek(k.ad) + L"]");
        deger(L"baslik", k.baslikDesen);
        satir(L"");
    }
    return m;
}

bool AyarDosyasiniYaz(const std::wstring& yol, const Ayarlar& ayar) {
    if (util::DosyaVar(yol)) CopyFileW(yol.c_str(), (yol + L".bak").c_str(), FALSE);
    return util::DosyaYaz(yol, AyarMetni(ayar), true);
}

bool KisayolCoz(const std::wstring& metin, unsigned& mod, unsigned& vk) {
    mod = MOD_NOREPEAT;
    vk = 0;
    for (auto& parca : util::Bol(metin, L'+')) {
        std::wstring p = util::Kucuk(util::Kirp(parca));
        if (p == L"win") mod |= MOD_WIN;
        else if (p == L"ctrl" || p == L"control") mod |= MOD_CONTROL;
        else if (p == L"alt") mod |= MOD_ALT;
        else if (p == L"shift") mod |= MOD_SHIFT;
        else if (vk) return false;   // ikinci tus
        else if (p.size() >= 2 && p[0] == L'f' && iswdigit(p[1])) {
            int n = _wtoi(p.c_str() + 1);
            if (n >= 1 && n <= 24) vk = VK_F1 + n - 1;
            else return false;
        } else if (p.size() == 1 && iswalnum(p[0]) && p[0] < 128) vk = towupper(p[0]);
        else if (p == L"pause") vk = VK_PAUSE;
        else if (p == L"scrolllock") vk = VK_SCROLL;
        else if (p == L"insert") vk = VK_INSERT;
        else if (p == L"home") vk = VK_HOME;
        else if (p == L"end") vk = VK_END;
        else return false;
    }
    return vk != 0;
}
