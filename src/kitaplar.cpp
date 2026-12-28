#include "kitaplar.h"

#include <windows.h>

#include <algorithm>
#include <iterator>

#include "util.h"

namespace {

const std::wstring OKUMA = L"Okuma";

// Aksanlar ve harf olmayanlar atilinca "kuran" ile mi basliyor: Kuran, Kur'an, Kur’ân Meali...
bool KuranMi(const std::wstring& ad) {
    if (ad.empty()) return false;
    std::wstring ayrik(ad.size() * 4 + 1, L'\0');   // MAP_COMPOSITE: â -> a + isaret
    int n = FoldStringW(MAP_COMPOSITE, ad.c_str(), (int)ad.size(), ayrik.data(), (int)ayrik.size());
    if (n <= 0) return false;
    std::wstring harfler;
    for (int i = 0; i < n && harfler.size() < 5; i++) {
        wchar_t c = ayrik[i];
        if ((c >= L'a' && c <= L'z') || (c >= L'A' && c <= L'Z')) harfler += c;
    }
    return util::Esit(harfler, L"kuran");
}

// "Okuma" ya da "Okuma: ..." ise true; kitap: iki noktadan sonrasi
bool OkumaEtiketiCoz(const std::wstring& ders, std::wstring& kitap) {
    std::wstring d = util::Kirp(ders);
    if (d.size() < OKUMA.size() || !util::Esit(d.substr(0, OKUMA.size()), OKUMA)) return false;
    std::wstring kalan = util::Kirp(d.substr(OKUMA.size()));
    if (kalan.empty()) return true;
    if (kalan[0] != L':') return false;   // "Okuma Notlari" ayri bir derstir
    kitap = util::Kirp(kalan.substr(1));
    return true;
}

}  // namespace

bool OkumaMi(const std::wstring& ders) {
    std::wstring kitap;
    return OkumaEtiketiCoz(ders, kitap) || KuranMi(ders);
}

std::wstring OkumaKitabi(const std::wstring& ders) {
    std::wstring kitap;
    OkumaEtiketiCoz(ders, kitap);
    return kitap;
}

std::wstring OkumaEtiketi(const std::wstring& kitap) {
    // Gunluk CSV'sinde ayirici olan ";" bosluga cevrilir; etiket bastan oyle olsun ki karsilastirmalar tutsun
    std::wstring ad = kitap;
    std::replace(ad.begin(), ad.end(), L';', L' ');
    return OKUMA + L": " + util::Kirp(ad);
}

std::wstring KisaAd(const std::wstring& ders, size_t enFazla) {
    std::wstring ad = OkumaKitabi(ders);
    if (ad.empty()) ad = ders;
    if (ad.size() > enFazla) ad = util::Kirp(ad.substr(0, enFazla - 1)) + L"…";
    return ad;
}

bool DersKapsar(const std::wstring& secilen, const std::wstring& ders) {
    if (util::Esit(secilen, ders)) return true;
    if (util::Esit(util::Kirp(secilen), OKUMA)) return OkumaMi(ders);
    return KuranMi(secilen) && KuranMi(OkumaKitabi(ders));
}

bool OkunuyorMu(const std::wstring& metin) {
    bool ilk = true;
    for (std::wstring satir : util::Bol(metin, L'\n')) {
        if (!satir.empty() && satir.back() == L'\r') satir.pop_back();
        if (ilk) {
            if (satir != L"---") return false;   // frontmatter yok
            ilk = false;
            continue;
        }
        if (satir.rfind(L"---", 0) == 0) return false;   // bitti, durum yazmiyor
        size_t iki = satir.find(L':');
        if (iki == std::wstring::npos || !util::Esit(satir.substr(0, iki), L"durum")) continue;
        std::wstring deger = util::Kirp(satir.substr(iki + 1));
        if (deger.size() >= 2 && (deger.front() == L'"' || deger.front() == L'\'') && deger.back() == deger.front())
            deger = util::Kirp(deger.substr(1, deger.size() - 2));
        return util::Esit(deger, L"okunuyor");
    }
    return false;
}

std::vector<std::wstring> DersSecenekleri(const std::vector<std::wstring>& dersler,
                                          const std::vector<std::wstring>& kitaplar) {
    if (kitaplar.empty()) return dersler;
    bool mealVar = std::any_of(kitaplar.begin(), kitaplar.end(), KuranMi);
    std::vector<std::wstring> liste;
    bool okumaVar = false;
    for (const std::wstring& d : dersler) {
        if (util::Esit(util::Kirp(d), OKUMA)) okumaVar = true;
        else if (!(mealVar && KuranMi(d))) liste.push_back(d);   // meal kitaplarin arasinda cikiyor
    }
    for (const std::wstring& k : kitaplar) liste.push_back(OkumaEtiketi(k));
    if (okumaVar) liste.push_back(OKUMA);
    return liste;
}

void Kitaplar::KlasorAyarla(const std::wstring& klasor) {
    std::wstring yeni = util::Kirp(klasor);
    if (!yeni.empty() && yeni.back() != L'\\' && yeni.back() != L'/') yeni += L'\\';
    if (yeni == klasor_) return;
    klasor_ = yeni;
    onbellek_.clear();
}

bool Kitaplar::KlasorVar() const {
    if (klasor_.empty()) return false;
    DWORD a = GetFileAttributesW(klasor_.c_str());
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY);
}

std::vector<std::wstring> Kitaplar::Okunanlar() {
    std::vector<std::wstring> liste;
    if (klasor_.empty()) return liste;
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW((klasor_ + L"*.md").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return liste;
    do {
        std::wstring ad = fd.cFileName;
        // "*.md" kisa dosya adlari yuzunden ".mdx" gibi uzantilari da getirebilir
        if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || ad.size() <= 3 ||
            !util::Esit(ad.substr(ad.size() - 3), L".md"))
            continue;
        unsigned long long zaman =
            ((unsigned long long)fd.ftLastWriteTime.dwHighDateTime << 32) | fd.ftLastWriteTime.dwLowDateTime;
        unsigned long long boy = ((unsigned long long)fd.nFileSizeHigh << 32) | fd.nFileSizeLow;
        auto it = onbellek_.find(ad);
        if (it == onbellek_.end() || it->second.zaman != zaman || it->second.boy != boy) {
            std::wstring metin;
            if (util::DosyaOku(klasor_ + ad, metin))
                it = onbellek_.insert_or_assign(ad, Bilgi{zaman, boy, OkunuyorMu(metin)}).first;
            // okunamadiysa (kilitli, cevrimdisi) en son bilinen durum gecerli
        }
        if (it != onbellek_.end() && it->second.okunuyor) liste.push_back(ad.substr(0, ad.size() - 3));
    } while (FindNextFileW(h, &fd));
    FindClose(h);
    std::sort(liste.begin(), liste.end(), [](const std::wstring& a, const std::wstring& b) {
        return CompareStringEx(L"tr-TR", LINGUISTIC_IGNORECASE, a.c_str(), (int)a.size(), b.c_str(), (int)b.size(),
                               nullptr, nullptr, 0) == CSTR_LESS_THAN;
    });
    return liste;
}
