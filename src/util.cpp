#include "util.h"

#include <shlobj.h>

#include <cwchar>
#include <format>
#include <iterator>

namespace util {

std::wstring Genislet(const std::string& s) {
    if (s.empty()) return {};
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
    std::wstring w(n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), w.data(), n);
    return w;
}

std::string Daralt(const std::wstring& w) {
    if (w.empty()) return {};
    int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    std::string s(n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), s.data(), n, nullptr, nullptr);
    return s;
}

std::wstring Kirp(const std::wstring& s) {
    const wchar_t* bosluk = L" \t\r\n";
    size_t a = s.find_first_not_of(bosluk);
    if (a == std::wstring::npos) return {};
    size_t b = s.find_last_not_of(bosluk);
    return s.substr(a, b - a + 1);
}

std::wstring Kucuk(std::wstring s) {
    if (!s.empty()) CharLowerBuffW(s.data(), (DWORD)s.size());
    return s;
}

bool Icerir(const std::wstring& metin, const std::wstring& parca) {
    if (parca.empty() || metin.empty()) return false;
    return Kucuk(metin).find(Kucuk(parca)) != std::wstring::npos;
}

bool Esit(const std::wstring& a, const std::wstring& b) {
    return CompareStringOrdinal(a.c_str(), (int)a.size(), b.c_str(), (int)b.size(), TRUE) == CSTR_EQUAL;
}

std::vector<std::wstring> Bol(const std::wstring& s, wchar_t ayirici) {
    std::vector<std::wstring> parcalar;
    size_t bas = 0;
    while (true) {
        size_t i = s.find(ayirici, bas);
        if (i == std::wstring::npos) {
            parcalar.push_back(s.substr(bas));
            break;
        }
        parcalar.push_back(s.substr(bas, i - bas));
        bas = i + 1;
    }
    return parcalar;
}

bool TamSayi(const std::wstring& s, int& sonuc) {
    std::wstring k = Kirp(s);
    if (k.empty()) return false;
    wchar_t* son = nullptr;
    long v = wcstol(k.c_str(), &son, 10);
    if (!son || *son != L'\0') return false;
    sonuc = (int)v;
    return true;
}

std::wstring SureMetni(int dk) {
    if (dk < 0) dk = 0;
    if (dk >= 60) return std::format(L"{} sa {} dk", dk / 60, dk % 60);
    return std::format(L"{} dk", dk);
}

std::wstring SureMetni(int calisma, int okuma) {
    if (okuma <= 0) return SureMetni(calisma);
    return SureMetni(calisma) + L" çalışma · " + SureMetni(okuma) + L" okuma";
}

static DWORD RegDword(const wchar_t* yol, const wchar_t* ad, DWORD varsayilan) {
    DWORD deger = 0, boy = sizeof(deger);
    if (RegGetValueW(HKEY_CURRENT_USER, yol, ad, RRF_RT_REG_DWORD, nullptr, &deger, &boy) == ERROR_SUCCESS)
        return deger;
    return varsayilan;
}

bool KoyuTema() {
    return RegDword(L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize", L"AppsUseLightTheme", 1) == 0;
}

COLORREF VurguRengi() {
    DWORD abgr = RegDword(L"Software\\Microsoft\\Windows\\DWM", L"AccentColor", 0xFFD47800);   // varsayilan #0078D4
    return RGB(abgr & 0xFF, (abgr >> 8) & 0xFF, (abgr >> 16) & 0xFF);
}

std::wstring ExeYolu() {
    wchar_t yol[MAX_PATH * 4];
    DWORD n = GetModuleFileNameW(nullptr, yol, (DWORD)std::size(yol));
    return std::wstring(yol, n);
}

std::wstring ExeKlasoru() {
    std::wstring s = ExeYolu();
    size_t i = s.find_last_of(L"\\/");
    return i == std::wstring::npos ? L"." : s.substr(0, i);
}

std::wstring OrtamGenislet(const std::wstring& s) {
    wchar_t buf[4096];
    DWORD n = ExpandEnvironmentStringsW(s.c_str(), buf, (DWORD)std::size(buf));
    return (n > 0 && n <= std::size(buf)) ? std::wstring(buf) : s;
}

int64_t SimdiMs() { return (int64_t)GetTickCount64(); }

SYSTEMTIME YerelSimdi() {
    SYSTEMTIME st;
    GetLocalTime(&st);
    return st;
}

std::wstring TarihMetni(const SYSTEMTIME& st) {
    return std::format(L"{:04}-{:02}-{:02}", st.wYear, st.wMonth, st.wDay);
}

std::wstring SaatMetni(const SYSTEMTIME& st) {
    return std::format(L"{:02}:{:02}", st.wHour, st.wMinute);
}

SYSTEMTIME GunEkle(const SYSTEMTIME& st, int gun) {
    FILETIME ft;
    SystemTimeToFileTime(&st, &ft);
    ULARGE_INTEGER u;
    u.LowPart = ft.dwLowDateTime;
    u.HighPart = ft.dwHighDateTime;
    long long deger = (long long)u.QuadPart + (long long)gun * 864000000000LL;   // 1 gun = 864e9 * 100ns
    u.QuadPart = (unsigned long long)deger;
    ft.dwLowDateTime = u.LowPart;
    ft.dwHighDateTime = u.HighPart;
    SYSTEMTIME sonuc;
    FileTimeToSystemTime(&ft, &sonuc);   // wDayOfWeek da doldurulur
    return sonuc;
}

bool TarihCoz(const std::wstring& s, SYSTEMTIME& sonuc) {
    int y = 0, m = 0, d = 0;
    if (swscanf_s(s.c_str(), L"%d-%d-%d", &y, &m, &d) != 3) return false;
    SYSTEMTIME st{};
    st.wYear = (WORD)y;
    st.wMonth = (WORD)m;
    st.wDay = (WORD)d;
    st.wHour = 12;
    FILETIME ft;
    if (!SystemTimeToFileTime(&st, &ft)) return false;
    return FileTimeToSystemTime(&ft, &sonuc) != FALSE;
}

std::wstring BuHaftaninPazartesisi() {
    SYSTEMTIME st = YerelSimdi();
    int geri = (st.wDayOfWeek + 6) % 7;   // Pazartesi = 0
    return TarihMetni(GunEkle(st, -geri));
}

const wchar_t* GunKisaAdi(int haftaGunu) {
    static const wchar_t* adlar[] = {L"Paz", L"Pzt", L"Sal", L"Çar", L"Per", L"Cum", L"Cmt"};
    return adlar[((haftaGunu % 7) + 7) % 7];
}

bool DosyaVar(const std::wstring& yol) {
    DWORD a = GetFileAttributesW(yol.c_str());
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}

bool DosyaOku(const std::wstring& yol, std::wstring& icerik) {
    HANDLE h = CreateFileW(yol.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                           nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER boy{};
    GetFileSizeEx(h, &boy);
    std::string veri((size_t)boy.QuadPart, '\0');
    DWORD okunan = 0;
    BOOL ok = TRUE;
    if (!veri.empty()) ok = ReadFile(h, veri.data(), (DWORD)veri.size(), &okunan, nullptr);
    CloseHandle(h);
    if (!ok) return false;
    veri.resize(okunan);
    if (veri.size() >= 3 && (unsigned char)veri[0] == 0xEF && (unsigned char)veri[1] == 0xBB &&
        (unsigned char)veri[2] == 0xBF)
        veri.erase(0, 3);
    icerik = Genislet(veri);
    return true;
}

bool DosyaYaz(const std::wstring& yol, const std::wstring& icerik, bool bom) {
    KlasoruOlustur(yol);
    HANDLE h = CreateFileW(yol.c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_ALWAYS,
                           FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    std::string veri = Daralt(icerik);
    if (bom) veri.insert(0, "\xEF\xBB\xBF");
    DWORD yazilan = 0;
    BOOL ok = WriteFile(h, veri.data(), (DWORD)veri.size(), &yazilan, nullptr);
    CloseHandle(h);
    return ok && yazilan == veri.size();
}

bool DosyaYazGuvenli(const std::wstring& yol, const std::wstring& icerik) {
    std::wstring gecici = yol + L".tmp";
    HANDLE h = CreateFileW(gecici.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    std::string veri = Daralt(icerik);
    DWORD yazilan = 0;
    BOOL ok = WriteFile(h, veri.data(), (DWORD)veri.size(), &yazilan, nullptr) && FlushFileBuffers(h);
    CloseHandle(h);
    return ok && yazilan == veri.size() &&
           MoveFileExW(gecici.c_str(), yol.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
}

bool BaslatMenusuneEkle(const std::wstring& ad, const std::wstring& exe) {
    PWSTR klasor = nullptr;
    if (FAILED(SHGetKnownFolderPath(FOLDERID_Programs, KF_FLAG_CREATE, nullptr, &klasor))) {
        CoTaskMemFree(klasor);
        return false;
    }
    std::wstring yol = std::wstring(klasor) + L"\\" + ad + L".lnk";
    CoTaskMemFree(klasor);

    IShellLinkW* k = nullptr;
    if (FAILED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&k)))) return false;
    IPersistFile* f = nullptr;
    bool ok = false;
    if (SUCCEEDED(k->QueryInterface(IID_PPV_ARGS(&f)))) {
        wchar_t hedef[MAX_PATH * 2] = {};
        ok = DosyaVar(yol) && SUCCEEDED(f->Load(yol.c_str(), STGM_READ)) &&
             k->GetPath(hedef, (int)std::size(hedef), nullptr, SLGP_RAWPATH) == S_OK && Esit(hedef, exe);
        if (!ok) {
            k->SetPath(exe.c_str());
            k->SetWorkingDirectory(exe.substr(0, exe.find_last_of(L"\\/")).c_str());
            ok = SUCCEEDED(f->Save(yol.c_str(), TRUE));
        }
        f->Release();
    }
    k->Release();
    return ok;
}

bool KlasorVar(const std::wstring& yol) {
    DWORD a = GetFileAttributesW(yol.c_str());
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY);
}

bool DosyayaEkle(const std::wstring& yol, const std::wstring& icerik) {
    KlasoruOlustur(yol);
    HANDLE h = CreateFileW(yol.c_str(), FILE_APPEND_DATA, FILE_SHARE_READ, nullptr, OPEN_ALWAYS,
                           FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    std::string veri = Daralt(icerik);
    DWORD yazilan = 0;
    BOOL ok = WriteFile(h, veri.data(), (DWORD)veri.size(), &yazilan, nullptr);
    CloseHandle(h);
    return ok && yazilan == veri.size();
}

void KlasoruOlustur(const std::wstring& dosyaYolu) {
    size_t i = dosyaYolu.find_last_of(L"\\/");
    if (i == std::wstring::npos || i == 0) return;
    std::wstring klasor = dosyaYolu.substr(0, i);
    if (GetFileAttributesW(klasor.c_str()) == INVALID_FILE_ATTRIBUTES)
        SHCreateDirectoryExW(nullptr, klasor.c_str(), nullptr);
}

namespace {
// "C:\a\calisma_gunlugu.csv" -> ("C:\a\", "calisma_gunlugu", ".csv")
void YolAyir(const std::wstring& yol, std::wstring& klasor, std::wstring& kok, std::wstring& uzanti) {
    size_t ayrac = yol.find_last_of(L"\\/");
    klasor = ayrac == std::wstring::npos ? L"" : yol.substr(0, ayrac + 1);
    std::wstring ad = yol.substr(klasor.size());
    size_t nokta = ad.find_last_of(L'.');
    kok = nokta == std::wstring::npos ? ad : ad.substr(0, nokta);
    uzanti = nokta == std::wstring::npos ? L"" : ad.substr(nokta);
}

bool AdKarakteri(wchar_t c) {
    return (c >= L'a' && c <= L'z') || (c >= L'A' && c <= L'Z') || (c >= L'0' && c <= L'9') || c == L'-' || c == L'_';
}
}  // namespace

std::wstring BilgisayarAdi() {
    wchar_t ad[MAX_COMPUTERNAME_LENGTH + 1] = {};
    DWORD boy = MAX_COMPUTERNAME_LENGTH + 1;
    std::wstring s = GetComputerNameW(ad, &boy) ? std::wstring(ad, boy) : L"";
    for (wchar_t& c : s)
        if (!AdKarakteri(c)) c = L'_';
    return s.empty() ? L"PC" : s;
}

std::wstring BilgisayarDosyasi(const std::wstring& temel) {
    std::wstring klasor, kok, uzanti;
    YolAyir(temel, klasor, kok, uzanti);
    return klasor + kok + L"." + BilgisayarAdi() + uzanti;
}

std::vector<std::wstring> KardesDosyalar(const std::wstring& temel) {
    std::vector<std::wstring> liste;
    if (DosyaVar(temel)) liste.push_back(temel);
    std::wstring klasor, kok, uzanti;
    YolAyir(temel, klasor, kok, uzanti);
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW((klasor + kok + L".*" + uzanti).c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return liste;
    do {
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        std::wstring ad = fd.cFileName;
        // kok + "." + bilgisayar + uzanti; bilgisayar kismi sadece ad karakterlerinden olusmali
        if (ad.size() <= kok.size() + 1 + uzanti.size() || !Esit(ad.substr(0, kok.size() + 1), kok + L".") ||
            !Esit(ad.substr(ad.size() - uzanti.size()), uzanti))
            continue;
        std::wstring orta = ad.substr(kok.size() + 1, ad.size() - kok.size() - 1 - uzanti.size());
        bool uygun = !orta.empty();
        for (wchar_t c : orta)
            if (!AdKarakteri(c)) uygun = false;
        if (uygun) liste.push_back(klasor + ad);
    } while (FindNextFileW(h, &fd));
    FindClose(h);
    return liste;
}

}  // namespace util
