#include "acikoturum.h"

#include "util.h"

std::wstring AcikOturumMetni(const AcikOturum& a) {
    std::wstring m = std::wstring(L"simgeler_gizli=") + (a.simgelerGizli ? L"1" : L"0") + L"\n";
    for (const OturumKaydi& k : a.kayitlar) m += Gunluk::SatirMetni(k) + L"\n";
    return m;
}

AcikOturum AcikOturumCoz(const std::wstring& metin) {
    AcikOturum a;
    for (const std::wstring& ham : util::Bol(metin, L'\n')) {
        std::wstring satir = util::Kirp(ham);
        if (satir == L"simgeler_gizli=1") a.simgelerGizli = true;
        Kayit k;
        SYSTEMTIME st;
        if (!Gunluk::SatirCoz(satir, k) || k.dk <= 0 || k.tarih.size() != 10 || !util::TarihCoz(k.tarih, st)) continue;
        a.kayitlar.push_back(Gunluk::KayittanOturum(k));
    }
    return a;
}
