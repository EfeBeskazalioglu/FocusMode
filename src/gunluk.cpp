#include "gunluk.h"

#include <format>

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

bool Gunluk::Yaz(const OturumKaydi& k, std::wstring* yedekYolu) {
    std::wstring satir = std::format(L"{};{};{};{};{};{};{};{};{};{}\n", k.tarih, k.baslangic, k.bitis, k.dk, k.kacma,
                                     k.devam, Alan(k.detay), k.molaDk, k.pomodoro, Alan(k.ders));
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
    std::wstring icerik;
    if (!util::DosyaOku(yol_, icerik)) return liste;
    for (std::wstring satir : util::Bol(icerik, L'\n')) {
        if (!satir.empty() && satir.back() == L'\r') satir.pop_back();
        std::vector<std::wstring> alan = util::Bol(satir, L';');
        Kayit k;
        if (alan.size() < 4 || !util::TamSayi(alan[3], k.dk)) continue;   // baslik ve bozuk satirlar atlanir
        k.tarih = alan[0];
        int v = 0;
        if (alan.size() >= 5 && util::TamSayi(alan[4], v)) k.kacma = v;
        if (alan.size() >= 8 && util::TamSayi(alan[7], v)) k.mola = v;
        if (alan.size() >= 9 && util::TamSayi(alan[8], v)) k.pomo = v;
        if (alan.size() >= 10) k.ders = util::Kirp(alan[9]);
        liste.push_back(std::move(k));
    }
    return liste;
}

std::map<std::wstring, GunVerisi> Gunluk::GunlereTopla(const std::vector<Kayit>& kayitlar, const std::wstring* ders) {
    std::map<std::wstring, GunVerisi> gunler;
    for (const Kayit& k : kayitlar) {
        if (ders && k.ders != *ders) continue;
        GunVerisi& g = gunler[k.tarih];
        g.dk += k.dk;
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
            t.pomodoro += g.pomo;
        }
        if (tarih >= pazartesi && tarih <= bugun) t.hafta += g.dk;
    }
    return t;
}
