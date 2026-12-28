#include "liste.h"

#include <algorithm>
#include <format>
#include <random>

#include "kitaplar.h"
#include "util.h"

namespace {

// Dosyadaki gun kodlari, wDayOfWeek sirasiyla (0 = Pazar)
const wchar_t* GUN_KODLARI[] = {L"paz", L"pzt", L"sal", L"car", L"per", L"cum", L"cmt"};

const wchar_t* BASLIK =
    L"# FocusMode listesi. Her satır: id;tür;günler;ders;madde\n"
    L"# tür: her_gun, gunler, haftalik, tek   ·   günler: pzt,sal,car,per,cum,cmt,paz   ·   ders boş olabilir\n";

std::wstring TurKodu(MaddeTuru t) {
    switch (t) {
        case MaddeTuru::Gunler: return L"gunler";
        case MaddeTuru::Haftalik: return L"haftalik";
        case MaddeTuru::Tek: return L"tek";
        default: return L"her_gun";
    }
}

bool TurCoz(const std::wstring& s, MaddeTuru& t) {
    std::wstring k = util::Kucuk(util::Kirp(s));
    if (k == L"her_gun") t = MaddeTuru::HerGun;
    else if (k == L"gunler") t = MaddeTuru::Gunler;
    else if (k == L"haftalik") t = MaddeTuru::Haftalik;
    else if (k == L"tek") t = MaddeTuru::Tek;
    else return false;
    return true;
}

std::wstring Temizle(std::wstring s) {
    for (auto& c : s)
        if (c == L';' || c == L'\r' || c == L'\n' || c == L'\t') c = L' ';
    return util::Kirp(s);
}

std::wstring Satir(const Madde& m) {
    std::wstring gunler;
    if (m.tur == MaddeTuru::Gunler) {
        for (int g : {1, 2, 3, 4, 5, 6, 0})   // Pazartesi'den baslayarak
            if (m.gunler & (1 << g)) gunler += (gunler.empty() ? L"" : L",") + std::wstring(GUN_KODLARI[g]);
    }
    std::wstring ders = m.tur == MaddeTuru::Tek ? L"" : Temizle(m.ders);
    return m.id + L";" + TurKodu(m.tur) + L";" + gunler + L";" + ders + L";" + Temizle(m.metin) + L"\n";
}

std::vector<Madde> TanimlariCoz(const std::wstring& icerik) {
    std::vector<Madde> liste;
    for (std::wstring satir : util::Bol(icerik, L'\n')) {
        if (!satir.empty() && satir.back() == L'\r') satir.pop_back();
        if (util::Kirp(satir).empty() || satir[0] == L'#') continue;
        // Son alan (madde) ';' icerebilsin diye ilk dort ayiractan bolunur
        std::vector<std::wstring> alan;
        size_t bas = 0;
        for (int i = 0; i < 4; i++) {
            size_t p = satir.find(L';', bas);
            if (p == std::wstring::npos) break;
            alan.push_back(satir.substr(bas, p - bas));
            bas = p + 1;
        }
        if (alan.size() < 4) continue;
        alan.push_back(satir.substr(bas));
        Madde m;
        m.id = util::Kirp(alan[0]);
        m.metin = util::Kirp(alan[4]);
        if (m.id.empty() || m.metin.empty() || !TurCoz(alan[1], m.tur)) continue;
        for (const std::wstring& g : util::Bol(alan[2], L','))
            for (int i = 0; i < 7; i++)
                if (util::Esit(util::Kirp(g), GUN_KODLARI[i])) m.gunler |= 1 << i;
        if (m.tur == MaddeTuru::Gunler && m.gunler == 0) continue;
        if (m.tur != MaddeTuru::Tek) m.ders = util::Kirp(alan[3]);
        liste.push_back(m);
    }
    return liste;
}

std::wstring SaniyeliSaat(const SYSTEMTIME& st) { return std::format(L"{:02}:{:02}:{:02}", st.wHour, st.wMinute, st.wSecond); }

}  // namespace

void Liste::DosyaAyarla(const std::wstring& klasor) {
    tanimYolu_ = klasor + L"calisma_listesi.txt";
    isaretTemel_ = klasor + L"calisma_listesi.csv";
    isaretYolu_ = util::BilgisayarDosyasi(isaretTemel_);
}

void Liste::Yukle() {
    ham_.clear();
    maddeler_.clear();
    if (util::DosyaOku(tanimYolu_, ham_)) maddeler_ = TanimlariCoz(ham_);

    isaretler_.clear();
    struct Tam {
        std::wstring id;
        Isaret i;
    };
    std::vector<Tam> hepsi;
    for (const std::wstring& dosya : util::KardesDosyalar(isaretTemel_)) {
        std::wstring icerik;
        if (!util::DosyaOku(dosya, icerik)) continue;
        for (std::wstring satir : util::Bol(icerik, L'\n')) {
            if (!satir.empty() && satir.back() == L'\r') satir.pop_back();
            std::vector<std::wstring> a = util::Bol(satir, L';');
            if (a.size() < 4 || a[0].size() != 10 || a[2].empty()) continue;
            hepsi.push_back({a[2], Isaret{a[0], a[1], util::Kirp(a[3]) == L"1"}});
        }
    }
    std::stable_sort(hepsi.begin(), hepsi.end(), [](const Tam& x, const Tam& y) {
        if (x.i.tarih != y.i.tarih) return x.i.tarih < y.i.tarih;
        return x.i.saat < y.i.saat;
    });
    for (auto& t : hepsi) isaretler_[t.id].push_back(t.i);
}

bool Liste::Kaydet(const std::vector<Madde>& yeni, std::wstring& hata) {
    std::wstring simdiki;
    util::DosyaOku(tanimYolu_, simdiki);
    if (simdiki != ham_) {
        Yukle();
        hata = L"Liste bu arada başka bir yerde değişmiş. Güncel hali yüklendi; değişikliğini tekrar yap.";
        return false;
    }
    std::wstring icerik = BASLIK;
    for (const Madde& m : yeni)
        if (!Temizle(m.metin).empty()) icerik += Satir(m);
    if (!util::DosyaYaz(tanimYolu_, icerik, true)) {
        hata = L"Liste dosyasına yazılamadı:\n" + tanimYolu_;
        return false;
    }
    Yukle();
    return true;
}

bool Liste::Ekle(Madde m, std::wstring& hata) {
    m.metin = Temizle(m.metin);
    if (m.metin.empty()) return false;
    std::wstring simdiki;
    bool var = util::DosyaOku(tanimYolu_, simdiki);
    if (m.id.empty()) m.id = YeniId(TanimlariCoz(simdiki));
    std::wstring icerik = var ? simdiki : std::wstring(BASLIK);
    if (!icerik.empty() && icerik.back() != L'\n') icerik += L"\n";
    icerik += Satir(m);
    if (!util::DosyaYaz(tanimYolu_, icerik, true)) {
        hata = L"Liste dosyasına yazılamadı:\n" + tanimYolu_;
        return false;
    }
    Yukle();
    return true;
}

bool Liste::Isaretle(const std::wstring& id, bool yapildi) {
    SYSTEMTIME st = util::YerelSimdi();
    std::wstring satir = util::TarihMetni(st) + L";" + SaniyeliSaat(st) + L";" + id + L";" + (yapildi ? L"1" : L"0") + L"\n";
    bool ok;
    if (!util::DosyaVar(isaretYolu_)) {
        ok = util::DosyaYaz(isaretYolu_, satir, true);
    } else {
        std::wstring icerik;
        if (util::DosyaOku(isaretYolu_, icerik) && !icerik.empty() && icerik.back() != L'\n') satir = L"\n" + satir;
        ok = util::DosyayaEkle(isaretYolu_, satir);
    }
    Yukle();
    return ok;
}

bool Liste::BugunGorunur(const Madde& m, const SYSTEMTIME& bugun) {
    return m.tur != MaddeTuru::Gunler || (m.gunler & (1 << bugun.wDayOfWeek));
}

MaddeDurumu Liste::Durum(const Madde& m, const std::wstring& bugun, const std::wstring& haftaBasi,
                         const std::set<std::wstring>& bugunDersler, const std::set<std::wstring>& haftaDersler) const {
    MaddeDurumu d;
    if (auto it = isaretler_.find(m.id); it != isaretler_.end()) {
        // Gecerli donemin son isareti: gunluk maddelerde bugun, haftalikta bu hafta, tek seferlikte herhangi
        for (auto i = it->second.rbegin(); i != it->second.rend(); ++i) {
            bool donemde = m.tur == MaddeTuru::Tek        ? true
                           : m.tur == MaddeTuru::Haftalik ? (i->tarih >= haftaBasi && i->tarih <= bugun)
                                                          : i->tarih == bugun;
            if (!donemde) continue;
            d.yapildi = i->yapildi;
            d.saat = i->saat.substr(0, 5);
            d.tarih = i->tarih;
            break;
        }
    }
    if (!m.ders.empty() && m.tur != MaddeTuru::Tek) {
        const auto& dersler = m.tur == MaddeTuru::Haftalik ? haftaDersler : bugunDersler;
        for (const std::wstring& ders : dersler)
            if (DersKapsar(m.ders, ders)) d.otomatik = true;
    }
    return d;
}

std::vector<Madde> Liste::Bekleyenler(const std::set<std::wstring>& bugunDersler,
                                      const std::set<std::wstring>& haftaDersler) const {
    SYSTEMTIME st = util::YerelSimdi();
    std::wstring bugun = util::TarihMetni(st), haftaBasi = util::BuHaftaninPazartesisi();
    std::vector<Madde> sonuc;
    for (const Madde& m : maddeler_)
        if (BugunGorunur(m, st) && !Durum(m, bugun, haftaBasi, bugunDersler, haftaDersler).Tamam()) sonuc.push_back(m);
    return sonuc;
}

std::wstring Liste::YeniId(const std::vector<Madde>& mevcut) {
    static std::mt19937 rng{std::random_device{}()};
    const wchar_t* harfler = L"abcdefghijkmnpqrstuvwxyz23456789";
    while (true) {
        std::wstring id;
        for (int i = 0; i < 6; i++) id += harfler[rng() % 32];
        if (std::none_of(mevcut.begin(), mevcut.end(), [&](const Madde& m) { return m.id == id; })) return id;
    }
}
