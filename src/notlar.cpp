#include "notlar.h"

#include "util.h"

namespace {

std::wstring Temizle(std::wstring s) {
    for (auto& c : s)
        if (c == L'\t' || c == L'\r' || c == L'\n') c = L' ';
    return util::Kirp(s);
}

std::wstring Satir(const Not& n) { return n.tarih + L"\t" + n.saat + L"\t" + n.metin + L"\n"; }

}  // namespace

bool Notlar::Ekle(const std::wstring& metin) {
    Not n;
    SYSTEMTIME simdi = util::YerelSimdi();
    n.tarih = util::TarihMetni(simdi);
    n.saat = util::SaatMetni(simdi);
    n.metin = Temizle(metin);
    if (n.metin.empty()) return false;
    if (!util::DosyaVar(yol_)) return util::DosyaYaz(yol_, Satir(n), true);
    std::wstring icerik;
    std::wstring satir = Satir(n);
    if (util::DosyaOku(yol_, icerik) && !icerik.empty() && icerik.back() != L'\n') satir = L"\n" + satir;
    return util::DosyayaEkle(yol_, satir);
}

std::vector<Not> Notlar::Hepsi() const {
    std::vector<Not> liste;
    std::wstring icerik;
    if (!util::DosyaOku(yol_, icerik)) return liste;
    for (std::wstring satir : util::Bol(icerik, L'\n')) {
        if (!satir.empty() && satir.back() == L'\r') satir.pop_back();
        std::vector<std::wstring> alan = util::Bol(satir, L'\t');
        if (alan.size() < 3 || alan[2].empty()) continue;
        liste.push_back(Not{alan[0], alan[1], alan[2]});
    }
    return liste;
}

bool Notlar::Sil(const Not& silinecek) {
    std::vector<Not> liste = Hepsi();
    std::wstring yeni;
    bool silindi = false;
    for (const Not& n : liste) {
        if (!silindi && n.tarih == silinecek.tarih && n.saat == silinecek.saat && n.metin == silinecek.metin) {
            silindi = true;
            continue;
        }
        yeni += Satir(n);
    }
    return silindi && util::DosyaYaz(yol_, yeni, true);
}
