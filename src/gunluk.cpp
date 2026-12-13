#include "gunluk.h"

#include <format>
#include <vector>

#include "util.h"

namespace {
const std::wstring BASLIK = L"tarih;baslangic;bitis;dakika;kacma_denemesi;devam_edilen;detay;mola_dk;pomodoro";
}

bool Gunluk::Yaz(const OturumKaydi& k, std::wstring* yedekYolu) {
    std::wstring satir = std::format(L"{};{};{};{};{};{};{};{};{}\n", k.tarih, k.baslangic, k.bitis, k.dk, k.kacma,
                                     k.devam, k.detay, k.molaDk, k.pomodoro);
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

std::map<std::wstring, GunVerisi> Gunluk::GunlereGore() const {
    std::map<std::wstring, GunVerisi> gunler;
    std::wstring icerik;
    if (!util::DosyaOku(yol_, icerik)) return gunler;
    for (std::wstring satir : util::Bol(icerik, L'\n')) {
        if (!satir.empty() && satir.back() == L'\r') satir.pop_back();
        std::vector<std::wstring> alan = util::Bol(satir, L';');
        int dk = 0;
        if (alan.size() < 4 || !util::TamSayi(alan[3], dk)) continue;   // baslik ve bozuk satirlar atlanir
        GunVerisi& g = gunler[alan[0]];
        int v = 0;
        g.dk += dk;
        if (alan.size() >= 5 && util::TamSayi(alan[4], v)) g.kacma += v;
        if (alan.size() >= 8 && util::TamSayi(alan[7], v)) g.mola += v;
        if (alan.size() >= 9 && util::TamSayi(alan[8], v)) g.pomo += v;
    }
    return gunler;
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
