// Pencere gerektirmeyen kisimlarin testleri: okuma etiketleri, kitap notlari, secim listesi, toplamlar, liste, ayarlar.
// Derleme: cmake ... -DTESTLER=ON; calistirma: ctest
#include <windows.h>

#include <cstdio>
#include <filesystem>

#include "acikoturum.h"
#include "ayarlar.h"
#include "gunluk.h"
#include "kitaplar.h"
#include "liste.h"
#include "util.h"

static int hata = 0;
#define BEKLE(x) \
    do { \
        if (!(x)) { \
            std::printf("HATA %s:%d  %s\n", __FILE__, __LINE__, #x); \
            hata++; \
        } \
    } while (0)

using Metinler = std::vector<std::wstring>;

static std::wstring Klasor() {
    wchar_t t[MAX_PATH];
    GetTempPathW(MAX_PATH, t);
    return std::wstring(t) + L"focusmode_test_" + std::to_wstring(GetCurrentProcessId()) + L"\\";
}

static void Etiketler() {
    for (const wchar_t* d : {L"Okuma", L"okuma", L" Okuma ", L"Okuma: Kitap", L"okuma : Kitap", L"Okuma:", L"Kuran",
                             L"Kur'an", L"Kur’ân Meali", L"KURAN"})
        BEKLE(OkumaMi(d));
    for (const wchar_t* d : {L"", L"Okuma Notları", L"Okumalar", L"Matematik", L"Ku", L"Etiketsiz"}) BEKLE(!OkumaMi(d));
    BEKLE(OkumaKitabi(L"Okuma: İnce Memed: 1") == L"İnce Memed: 1");
    BEKLE(OkumaKitabi(L"Okuma").empty() && OkumaKitabi(L"Matematik").empty());
    BEKLE(OkumaEtiketi(L"A; B") == L"Okuma: A  B");
    BEKLE(KisaAd(L"Okuma: Kitap") == L"Kitap" && KisaAd(L"Okuma") == L"Okuma" && KisaAd(L"").empty());
    BEKLE(KisaAd(L"Okuma: " + std::wstring(50, L'a'), 10) == std::wstring(9, L'a') + L"…");
    BEKLE(DersKapsar(L"Okuma", L"Okuma: Kitap") && DersKapsar(L"Okuma", L"Kuran") && DersKapsar(L"Kuran", L"Okuma: Kur'an Meali"));
    BEKLE(!DersKapsar(L"Okuma: A", L"Okuma: B") && !DersKapsar(L"Matematik", L"Okuma") && !DersKapsar(L"Okuma", L""));
}

static void Notlar() {
    BEKLE(OkunuyorMu(L"---\nyazar: X\ndurum: okunuyor\n---\nmetin"));
    BEKLE(OkunuyorMu(L"---\r\ndurum: \"Okunuyor\"\r\n---\r\n"));
    BEKLE(!OkunuyorMu(L"---\ndurum: bitti\n---\ndurum: okunuyor"));
    BEKLE(!OkunuyorMu(L"---\nyazar: X\n---\ndurum: okunuyor"));
    BEKLE(!OkunuyorMu(L"durum: okunuyor") && !OkunuyorMu(L"") && !OkunuyorMu(L"---\ndurum:\n---\n"));

    std::wstring k = Klasor() + L"Kitap Notları\\";
    const std::wstring okunuyor = L"---\ndurum: okunuyor\n---\n";
    util::DosyaYaz(k + L"Şeker Portakalı.md", okunuyor, false);
    util::DosyaYaz(k + L"Çalıkuşu.md", okunuyor, true);
    util::DosyaYaz(k + L"Dune.md", L"---\ndurum: bitti\n---\n", false);
    util::DosyaYaz(k + L"Zeytindağı.txt", okunuyor, false);
    util::DosyaYaz(k + L"Alt\\Gizli.md", okunuyor, false);
    Kitaplar kit;
    BEKLE(kit.Okunanlar().empty() && !kit.KlasorVar());
    kit.KlasorAyarla(k.substr(0, k.size() - 1));
    BEKLE(kit.KlasorVar());
    BEKLE((kit.Okunanlar() == Metinler{L"Çalıkuşu", L"Şeker Portakalı"}));   // Turkce sira
    // Kitap bitince kalkar, yenisi eklenir
    util::DosyaYaz(k + L"Çalıkuşu.md", L"---\ndurum: bitti\nbitis: 2026-01-02\n---\n", false);
    util::DosyaYaz(k + L"Dune.md", okunuyor, false);
    BEKLE((kit.Okunanlar() == Metinler{L"Dune", L"Şeker Portakalı"}));
    // Okunamayan not en son bilinen halinde kalir
    HANDLE h = CreateFileW((k + L"Dune.md").c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
    FILETIME ft{1, 30000000};
    SetFileTime(h, nullptr, nullptr, &ft);
    BEKLE((kit.Okunanlar() == Metinler{L"Dune", L"Şeker Portakalı"}));
    CloseHandle(h);
    kit.KlasorAyarla(k + L"yok");
    BEKLE(!kit.KlasorVar() && kit.Okunanlar().empty());
}

static void Secenekler() {
    Metinler d{L"Matematik", L"Okuma", L"Kuran", L"Fizik"};
    BEKLE(DersSecenekleri(d, {}) == d);   // kitap yoksa eskisi gibi
    BEKLE((DersSecenekleri(d, {L"A"}) == Metinler{L"Matematik", L"Kuran", L"Fizik", L"Okuma: A", L"Okuma"}));
    BEKLE((DersSecenekleri(d, {L"A", L"Kur'an Meali"}) ==
           Metinler{L"Matematik", L"Fizik", L"Okuma: A", L"Okuma: Kur'an Meali", L"Okuma"}));
    BEKLE((DersSecenekleri({}, {L"A"}) == Metinler{L"Okuma: A"}));
}

static void Toplamlar() {
    SYSTEMTIME simdi = util::YerelSimdi();
    std::wstring bugun = util::TarihMetni(simdi), eski = util::TarihMetni(util::GunEkle(simdi, -30));
    Gunluk g;
    g.DosyaAyarla(Klasor() + L"calisma_gunlugu.csv");
    auto yaz = [&](const std::wstring& tarih, const wchar_t* saat, int dk, const std::wstring& ders) {
        OturumKaydi k;
        k.tarih = tarih;
        k.baslangic = k.bitis = saat;
        k.dk = dk;
        k.pomodoro = 1;
        k.ders = ders;
        BEKLE(g.Yaz(k));
    };
    yaz(bugun, L"09:00", 50, L"Matematik");
    yaz(bugun, L"10:00", 25, L"");
    yaz(bugun, L"11:00", 40, OkumaEtiketi(L"A; B"));
    yaz(bugun, L"12:00", 15, L"Kuran");
    yaz(eski, L"12:00", 30, L"Okuma");
    Gunluk::Toplam t = g.Toplamlar();
    BEKLE(t.bugun == 75 && t.bugunOkuma == 55 && t.hafta == 75 && t.haftaOkuma == 55 && t.pomodoro == 4);
    std::vector<Kayit> k = g.Kayitlar();
    BEKLE(k.size() == 5 && k[3].ders == OkumaEtiketi(L"A; B"));   // gunlukten ayni etiketle doner
    auto gunler = Gunluk::GunlereTopla(k);
    BEKLE(gunler[bugun].dk == 75 && gunler[bugun].okuma == 55 && gunler[eski].dk == 0 && gunler[eski].okuma == 30);
    std::wstring okuma = L"Okuma", etiketsiz, mat = L"Matematik";
    auto o = Gunluk::GunlereTopla(k, &okuma), e = Gunluk::GunlereTopla(k, &etiketsiz), m = Gunluk::GunlereTopla(k, &mat);
    BEKLE(o[bugun].dk == 55 && o[bugun].okuma == 0 && o[eski].dk == 30);
    BEKLE(e[bugun].dk == 25 && e.size() == 1 && m[bugun].dk == 50);
    BEKLE(util::SureMetni(75, 55) == L"1 sa 15 dk çalışma · 55 dk okuma" && util::SureMetni(75, 0) == L"1 sa 15 dk");
}

static void ListeMaddesi() {
    Liste l;
    l.DosyaAyarla(Klasor());
    Madde m;
    m.id = L"x";
    m.metin = L"Kitap";
    m.ders = L"Okuma";
    BEKLE(l.Durum(m, L"2026-01-02", L"2025-12-29", {L"Okuma: A"}, {}).otomatik);
    BEKLE(!l.Durum(m, L"2026-01-02", L"2025-12-29", {L"Matematik"}, {}).otomatik);
}

static void YarimKalan() {
    AcikOturum a;
    BEKLE(a.Bos() && AcikOturumCoz(AcikOturumMetni(a)).Bos());
    a.simgelerGizli = true;
    OturumKaydi k;
    k.tarih = L"2026-01-02";
    k.baslangic = L"10:00";
    k.bitis = L"10:45";
    k.dk = 40;
    k.molaDk = 5;
    k.pomodoro = 1;
    k.kacma = 2;
    k.detay = L"Oyun 2";
    k.ders = L"Okuma: Şeker Portakalı";
    a.kayitlar = {k};
    AcikOturum b = AcikOturumCoz(AcikOturumMetni(a));
    BEKLE(b.simgelerGizli && b.kayitlar.size() == 1 && Gunluk::SatirMetni(b.kayitlar[0]) == Gunluk::SatirMetni(k));
    // Bozuk dosya: elektrik kesilince sifirlarla dolmus ya da yarim kalmis olabilir
    BEKLE(AcikOturumCoz(std::wstring(64, L'\0')).Bos() && AcikOturumCoz(L"").Bos());
    BEKLE(AcikOturumCoz(L"simgeler_gizli=1\n2026-01-02;10:00;10").kayitlar.empty());
    BEKLE(AcikOturumCoz(L"tarih;baslangic;bitis;dakika\n2026-01-02;10:00;10:00;0").Bos());

    std::wstring yol = Klasor() + L"durum.oturum", okunan;
    util::KlasoruOlustur(yol);
    BEKLE(util::DosyaYazGuvenli(yol, L"bir") && util::DosyaYazGuvenli(yol, L"iki"));
    BEKLE(util::DosyaOku(yol, okunan) && okunan == L"iki" && !util::DosyaVar(yol + L".tmp"));
    BEKLE(util::KlasorVar(Klasor()) && !util::KlasorVar(yol) && !util::KlasorVar(Klasor() + L"yok"));
}

static void AyarGidisDonus() {
    Metinler uyarilar;
    Ayarlar a = AyarMetniniCoz(L"[Dersler]\nders = Fizik\nders = Okuma\n", uyarilar);   // eski dosya
    BEKLE(a.kitapKlasoru.empty() && a.dersler.size() == 2);
    a.kitapKlasoru = L"D:\\Senkron'um\\Kitap Notları";
    Ayarlar b = AyarMetniniCoz(AyarMetni(a), uyarilar);
    BEKLE(b.kitapKlasoru == a.kitapKlasoru && b.dersler == a.dersler && uyarilar.empty());
    BEKLE(AyarMetni(b) == AyarMetni(a));
}

int main() {
    Etiketler();
    Notlar();
    Secenekler();
    Toplamlar();
    ListeMaddesi();
    YarimKalan();
    AyarGidisDonus();
    std::error_code ec;
    std::filesystem::remove_all(Klasor(), ec);
    std::printf(hata ? "%d hata\n" : "Hepsi gecti\n", hata);
    return hata ? 1 : 0;
}
