#include "gunluk.h"

#include <algorithm>
#include <format>

#include "kitaplar.h"
#include "util.h"

namespace {

const std::wstring BASLIK =
    L"tarih;baslangic;bitis;dakika;kacma_denemesi;devam_edilen;detay;mola_dk;pomodoro;ders";

// CSV alanina ayirici ya da satir sonu girmesin
std::wstring Alan(std::wstring s) {
    for (wchar_t& c : s)
        if (c == L';' || c == L'\n' || c == L'\r') c = L' ';
    return util::Kirp(s);
}

}  // namespace

std::wstring Gunluk::SatirMetni(const OturumKaydi& k) {
    return std::format(L"{};{};{};{};{};{};{};{};{};{}", Alan(k.tarih), Alan(k.baslangic), Alan(k.bitis), k.dk, k.kacma,
                       k.devam, Alan(k.detay), k.molaDk, k.pomodoro, Alan(k.ders));
}

OturumKaydi Gunluk::KayittanOturum(const Kayit& k) {
    OturumKaydi o;
    o.tarih = k.tarih;
    o.baslangic = k.baslangic;
    o.bitis = k.bitis;
    o.detay = k.detay;
    o.ders = k.ders;
    o.dk = k.dk;
    o.kacma = k.kacma;
    o.devam = k.devam;
    o.molaDk = k.mola;
    o.pomodoro = k.pomo;
    return o;
}

bool Gunluk::SatirCoz(const std::wstring& satir, Kayit& k) {
    std::vector<std::wstring> alan = util::Bol(satir, L';');
    if (alan.size() < 4 || !util::TamSayi(alan[3], k.dk)) return false;
    k.tarih = alan[0];
    k.baslangic = alan[1];
    k.bitis = alan[2];
    int v = 0;
    if (alan.size() >= 5 && util::TamSayi(alan[4], v)) k.kacma = v;
    if (alan.size() >= 6 && util::TamSayi(alan[5], v)) k.devam = v;
    if (alan.size() >= 7) k.detay = alan[6];
    if (alan.size() >= 8 && util::TamSayi(alan[7], v)) k.mola = v;
    if (alan.size() >= 9 && util::TamSayi(alan[8], v)) k.pomo = v;
    if (alan.size() >= 10) k.ders = util::Kirp(alan[9]);
    return true;
}

void Gunluk::DosyaAyarla(const std::wstring& temel) {
    temel_ = temel;
    yol_ = util::BilgisayarDosyasi(temel);
}

bool Gunluk::Yaz(const OturumKaydi& k, std::wstring* yedekYolu) {
    std::wstring satir = SatirMetni(k) + L"\n";
    bool ok = false;
    if (!util::DosyaVar(yol_)) {
        ok = util::DosyaYaz(yol_, BASLIK + L"\n" + satir, true);
    } else {
        std::wstring icerik;
        if (util::DosyaOku(yol_, icerik)) {
            size_t i = icerik.find(L'\n');
            std::wstring ilk = icerik.substr(0, i);
            if (!ilk.empty() && ilk.back() == L'\r') ilk.pop_back();
            if (ilk != BASLIK) {
                // Eski surumun basligi: basligi guncelleyip dosyayi yeniden yaz
                std::wstring govde = (i == std::wstring::npos) ? L"\n" : icerik.substr(i);
                if (govde.back() != L'\n') govde += L"\n";
                ok = util::DosyaYaz(yol_, BASLIK + govde + satir, true);
            } else {
                if (!icerik.empty() && icerik.back() != L'\n') satir = L"\n" + satir;
                ok = util::DosyayaEkle(yol_, satir);
            }
        }
    }
    if (!ok) {
        std::wstring yedek = util::ExeKlasoru() + L"\\calisma_gunlugu_yedek.csv";
        if (!util::DosyaVar(yedek))
            util::DosyaYaz(yedek, BASLIK + L"\n" + satir, true);
        else
            util::DosyayaEkle(yedek, satir);
        if (yedekYolu) *yedekYolu = yedek;
    }
    return ok;
}

std::vector<Kayit> Gunluk::Kayitlar() const {
    std::vector<Kayit> liste;
    for (const std::wstring& dosya : util::KardesDosyalar(temel_)) {
        std::wstring icerik;
        if (!util::DosyaOku(dosya, icerik)) continue;
        std::vector<std::wstring> satirlar = util::Bol(icerik, L'\n');
        for (int no = 0; no < (int)satirlar.size(); no++) {
            std::wstring satir = satirlar[no];
            if (!satir.empty() && satir.back() == L'\r') satir.pop_back();
            Kayit k;
            if (!SatirCoz(satir, k)) continue;   // baslik ve bozuk satirlar atlanir
            k.dosya = dosya;
            k.satir = no;
            k.ham = satir;
            liste.push_back(std::move(k));
        }
    }
    std::stable_sort(liste.begin(), liste.end(), [](const Kayit& a, const Kayit& b) {
        if (a.tarih != b.tarih) return a.tarih < b.tarih;
        return a.baslangic < b.baslangic;
    });
    return liste;
}

bool Gunluk::Duzenle(const std::vector<Kayit>& silinen, const std::vector<std::pair<Kayit, Kayit>>& degisen,
                     const std::vector<OturumKaydi>& eklenen, std::wstring& hata) {
    // Dosya -> (satir -> yeni metin; bos opsiyon: sil)
    struct Islem {
        std::map<int, std::pair<std::wstring, bool>> satirlar;   // satir -> (yeni metin, silinsin mi)
        std::map<int, std::wstring> beklenen;                    // satir -> okunurkenki hali
    };
    std::map<std::wstring, Islem> islemler;
    for (const Kayit& k : silinen) {
        Islem& is = islemler[k.dosya];
        is.satirlar[k.satir] = {L"", true};
        is.beklenen[k.satir] = k.ham;
    }
    for (const auto& [eski, yeni] : degisen) {
        Islem& is = islemler[eski.dosya];
        is.satirlar[eski.satir] = {SatirMetni(KayittanOturum(yeni)), false};
        is.beklenen[eski.satir] = eski.ham;
    }

    // Once hepsini kontrol et, sonra yaz: yarim kalan duzenleme olmasin
    std::map<std::wstring, std::wstring> yeniIcerik;
    for (auto& [dosya, is] : islemler) {
        std::wstring icerik;
        if (!util::DosyaOku(dosya, icerik)) {
            hata = L"Dosya okunamadı: " + dosya;
            return false;
        }
        std::vector<std::wstring> satirlar = util::Bol(icerik, L'\n');
        for (auto& s : satirlar)
            if (!s.empty() && s.back() == L'\r') s.pop_back();
        for (auto& [no, ham] : is.beklenen) {
            if (no < 0 || no >= (int)satirlar.size() || satirlar[no] != ham) {
                hata = L"Günlük bu arada değişmiş (başka bir bilgisayardan yazılmış olabilir). Değişikliklerin kaydedilmedi.";
                return false;
            }
        }
        std::wstring yeni;
        for (int no = 0; no < (int)satirlar.size(); no++) {
            auto it = is.satirlar.find(no);
            if (it != is.satirlar.end()) {
                if (!it->second.second) yeni += it->second.first + L"\n";
            } else if (no + 1 < (int)satirlar.size() || !satirlar[no].empty()) {
                yeni += satirlar[no] + L"\n";
            }
        }
        yeniIcerik[dosya] = yeni;
    }
    for (auto& [dosya, icerik] : yeniIcerik) {
        if (!util::DosyaYaz(dosya, icerik, true)) {
            hata = L"Dosyaya yazılamadı (açık ya da kilitli olabilir): " + dosya;
            return false;
        }
    }
    for (const OturumKaydi& k : eklenen) {
        std::wstring yedek;
        if (!Yaz(k, &yedek)) {
            hata = L"Yeni oturum günlüğe yazılamadı, şuraya kaydedildi: " + yedek;
            return false;
        }
    }
    return true;
}

std::map<std::wstring, GunVerisi> Gunluk::GunlereTopla(const std::vector<Kayit>& kayitlar, const std::wstring* ders) {
    std::map<std::wstring, GunVerisi> gunler;
    for (const Kayit& k : kayitlar) {
        if (ders && (ders->empty() ? !k.ders.empty() : !DersKapsar(*ders, k.ders))) continue;
        GunVerisi& g = gunler[k.tarih];
        (!ders && OkumaMi(k.ders) ? g.okuma : g.dk) += k.dk;
        g.pomo += k.pomo;
        g.mola += k.mola;
        g.kacma += k.kacma;
    }
    return gunler;
}

std::wstring Gunluk::SonDers() const {
    std::vector<Kayit> liste = Kayitlar();
    for (auto it = liste.rbegin(); it != liste.rend(); ++it)
        if (!it->ders.empty()) return it->ders;
    return {};
}

Gunluk::Toplam Gunluk::Toplamlar() const {
    Toplam t;
    std::wstring bugun = util::TarihMetni(util::YerelSimdi());
    std::wstring pazartesi = util::BuHaftaninPazartesisi();
    for (auto& [tarih, g] : GunlereGore()) {
        if (tarih == bugun) {
            t.bugun += g.dk;
            t.bugunOkuma += g.okuma;
            t.pomodoro += g.pomo;
        }
        if (tarih >= pazartesi && tarih <= bugun) {
            t.hafta += g.dk;
            t.haftaOkuma += g.okuma;
        }
    }
    return t;
}
