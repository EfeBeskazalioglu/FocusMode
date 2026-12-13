#include "guncelleme.h"

#include <winhttp.h>

#include <vector>

#include "util.h"

#ifndef CALISMA_MODU_SURUM
#define CALISMA_MODU_SURUM "dev"
#endif

namespace {

const wchar_t* API_ADRESI = L"https://api.github.com/repos/EfeBeskazalioglu/FocusMode/releases/latest";
// Release varligi; eski adli olan v0.5.0 ve oncesi icin de yuklenir
const wchar_t* EXE_ADLARI[] = {L"FocusMode.exe", L"CalismaModu.exe"};
constexpr DWORD ILK_BEKLEME_MS = 60 * 1000;
constexpr DWORD ARALIK_MS = 24 * 60 * 60 * 1000;

// Basit HTTPS GET. 'dosya' verilirse govde oraya yazilir, yoksa 'govde'ye.
bool HttpAl(const std::wstring& adres, std::string* govde, HANDLE dosya, const wchar_t* kabul) {
    URL_COMPONENTS uc{};
    uc.dwStructSize = sizeof(uc);
    wchar_t sunucu[256] = {}, yol[2048] = {};
    uc.lpszHostName = sunucu;
    uc.dwHostNameLength = 256;
    uc.lpszUrlPath = yol;
    uc.dwUrlPathLength = 2048;
    if (!WinHttpCrackUrl(adres.c_str(), 0, 0, &uc) || uc.nScheme != INTERNET_SCHEME_HTTPS) return false;

    std::wstring ajan = L"FocusMode/" + util::Genislet(CALISMA_MODU_SURUM);
    HINTERNET oturum = WinHttpOpen(ajan.c_str(), WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME,
                                   WINHTTP_NO_PROXY_BYPASS, 0);
    if (!oturum) return false;
    WinHttpSetTimeouts(oturum, 10000, 10000, 15000, 30000);
    bool ok = false;
    HINTERNET baglanti = WinHttpConnect(oturum, sunucu, uc.nPort, 0);
    HINTERNET istek = baglanti ? WinHttpOpenRequest(baglanti, L"GET", yol, nullptr, WINHTTP_NO_REFERER,
                                                    WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE)
                               : nullptr;
    if (istek) {
        std::wstring basliklar = std::wstring(L"Accept: ") + kabul;
        if (WinHttpSendRequest(istek, basliklar.c_str(), (DWORD)-1L, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) &&
            WinHttpReceiveResponse(istek, nullptr)) {
            DWORD durum = 0, boy = sizeof(durum);
            WinHttpQueryHeaders(istek, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX,
                                &durum, &boy, WINHTTP_NO_HEADER_INDEX);
            if (durum == 200) {
                ok = true;
                std::vector<char> tampon(64 * 1024);
                while (true) {
                    DWORD okunan = 0;
                    if (!WinHttpReadData(istek, tampon.data(), (DWORD)tampon.size(), &okunan)) {
                        ok = false;
                        break;
                    }
                    if (okunan == 0) break;
                    if (dosya) {
                        DWORD yazilan = 0;
                        if (!WriteFile(dosya, tampon.data(), okunan, &yazilan, nullptr) || yazilan != okunan) {
                            ok = false;
                            break;
                        }
                    } else if (govde) {
                        govde->append(tampon.data(), okunan);
                    }
                }
            }
        }
        WinHttpCloseHandle(istek);
    }
    if (baglanti) WinHttpCloseHandle(baglanti);
    WinHttpCloseHandle(oturum);
    return ok;
}

// JSON'da "anahtar": "deger" ciftinin degeri (pos'tan itibaren). Bulamazsa npos.
size_t JsonMetin(const std::string& json, const std::string& anahtar, size_t pos, std::string& deger) {
    std::string ara = "\"" + anahtar + "\"";
    size_t i = json.find(ara, pos);
    if (i == std::string::npos) return std::string::npos;
    i = json.find(':', i + ara.size());
    if (i == std::string::npos) return std::string::npos;
    i = json.find('"', i);
    if (i == std::string::npos) return std::string::npos;
    deger.clear();
    for (size_t j = i + 1; j < json.size(); j++) {
        char c = json[j];
        if (c == '\\' && j + 1 < json.size()) {
            deger += json[++j];   // \/ ve \" icin yeterli
        } else if (c == '"') {
            return j + 1;
        } else {
            deger += c;
        }
    }
    return std::string::npos;
}

void SurumParcala(const std::wstring& s, int p[3]) {
    p[0] = p[1] = p[2] = 0;
    size_t i = 0;
    while (i < s.size() && !iswdigit(s[i])) i++;
    for (int k = 0; k < 3 && i < s.size(); k++) {
        int v = 0;
        while (i < s.size() && iswdigit(s[i])) v = v * 10 + (s[i++] - L'0');
        p[k] = v;
        if (i < s.size() && s[i] == L'.') i++;
        else break;
    }
}

}  // namespace

bool Guncelleme::DahaYeni(const std::wstring& etiket, const std::wstring& mevcut) {
    int a[3], b[3];
    SurumParcala(etiket, a);
    SurumParcala(mevcut, b);
    for (int i = 0; i < 3; i++)
        if (a[i] != b[i]) return a[i] > b[i];
    return false;
}

void Guncelleme::Baslat(HWND hedef, UINT mesaj, bool etkin) {
    hedef_ = hedef;
    mesaj_ = mesaj;
    etkin_ = etkin;
    if (is_) return;
    dur_ = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    is_ = CreateThread(nullptr, 0, KontrolIsi, this, 0, nullptr);
}

void Guncelleme::Durdur() {
    if (dur_) SetEvent(dur_);
    // Ag istegi suruyorsa en fazla 2 sn bekle; surec zaten kapaniyor
    for (HANDLE* h : {&is_, &indirmeIsi_}) {
        if (*h) {
            WaitForSingleObject(*h, 2000);
            CloseHandle(*h);
            *h = nullptr;
        }
    }
    if (dur_) {
        CloseHandle(dur_);
        dur_ = nullptr;
    }
}

DWORD WINAPI Guncelleme::KontrolIsi(LPVOID p) {
    auto* g = static_cast<Guncelleme*>(p);
    DWORD bekle = ILK_BEKLEME_MS;
    while (WaitForSingleObject(g->dur_, bekle) == WAIT_TIMEOUT) {
        if (g->etkin_) g->Kontrol();
        bekle = ARALIK_MS;
    }
    return 0;
}

void Guncelleme::Kontrol() {
    std::string json;
    if (!HttpAl(API_ADRESI, &json, nullptr, L"application/vnd.github+json")) return;
    std::string etiket;
    if (JsonMetin(json, "tag_name", 0, etiket) == std::string::npos) return;
    // Varliklar arasinda FocusMode.exe (yoksa eski adiyla CalismaModu.exe)
    std::string adres, bulunanAdres;
    for (const wchar_t* exeAdi : EXE_ADLARI) {
        std::wstring son = L"/" + std::wstring(exeAdi);
        size_t pos = 0;
        while ((pos = JsonMetin(json, "browser_download_url", pos, adres)) != std::string::npos) {
            std::wstring a = util::Genislet(adres);
            if (a.size() > son.size() && util::Esit(a.substr(a.size() - son.size()), son)) {
                bulunanAdres = adres;
                break;
            }
        }
        if (!bulunanAdres.empty()) break;
    }
    std::wstring e = util::Genislet(etiket);
    if (bulunanAdres.empty() || !DahaYeni(e, util::Genislet(CALISMA_MODU_SURUM))) return;
    {
        std::lock_guard<std::mutex> k(kilit_);
        bulunan_ = Surum{e, util::Genislet(bulunanAdres)};
    }
    PostMessageW(hedef_, mesaj_, GUNCELLEME_VAR, 0);
}

bool Guncelleme::Bulunan(Surum& s) const {
    std::lock_guard<std::mutex> k(kilit_);
    if (bulunan_.etiket.empty()) return false;
    s = bulunan_;
    return true;
}

void Guncelleme::Indir(const std::wstring& hedefYol) {
    if (indirmeIsi_) {
        if (WaitForSingleObject(indirmeIsi_, 0) == WAIT_TIMEOUT) return;   // zaten indiriliyor
        CloseHandle(indirmeIsi_);
        indirmeIsi_ = nullptr;
    }
    indirmeYolu_ = hedefYol;
    indirmeIsi_ = CreateThread(nullptr, 0, IndirmeIsi, this, 0, nullptr);
}

DWORD WINAPI Guncelleme::IndirmeIsi(LPVOID p) {
    auto* g = static_cast<Guncelleme*>(p);
    Surum s;
    bool ok = false;
    if (g->Bulunan(s)) {
        HANDLE f = CreateFileW(g->indirmeYolu_.c_str(), GENERIC_WRITE | GENERIC_READ, 0, nullptr, CREATE_ALWAYS,
                               FILE_ATTRIBUTE_NORMAL, nullptr);
        if (f != INVALID_HANDLE_VALUE) {
            ok = HttpAl(s.adres, nullptr, f, L"application/octet-stream");
            // Yarim ya da bozuk indirme exe yerine gecmesin: en az 100 KB ve "MZ" ile baslamali
            LARGE_INTEGER boy{};
            GetFileSizeEx(f, &boy);
            char imza[2] = {};
            DWORD okunan = 0;
            SetFilePointer(f, 0, nullptr, FILE_BEGIN);
            ReadFile(f, imza, 2, &okunan, nullptr);
            if (boy.QuadPart < 100 * 1024 || okunan != 2 || imza[0] != 'M' || imza[1] != 'Z') ok = false;
            CloseHandle(f);
            if (!ok) DeleteFileW(g->indirmeYolu_.c_str());
        }
    }
    PostMessageW(g->hedef_, g->mesaj_, ok ? GUNCELLEME_INDIRILDI : GUNCELLEME_HATA, 0);
    return 0;
}
