#include "masaustu.h"

#include <shellapi.h>
#include <shobjidl.h>
#include <tlhelp32.h>

#include <algorithm>
#include <cstring>
#include <iterator>
#include <vector>

#include "util.h"

namespace masaustu {

namespace {

const wchar_t* VD_ANAHTARI = L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\VirtualDesktops";

std::vector<BYTE> RegIkili(const wchar_t* ad) {
    std::vector<BYTE> v;
    HKEY k;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, VD_ANAHTARI, 0, KEY_READ, &k) != ERROR_SUCCESS) return v;
    DWORD tip = 0, boy = 0;
    if (RegQueryValueExW(k, ad, nullptr, &tip, nullptr, &boy) == ERROR_SUCCESS && tip == REG_BINARY && boy > 0) {
        v.resize(boy);
        if (RegQueryValueExW(k, ad, nullptr, &tip, v.data(), &boy) == ERROR_SUCCESS)
            v.resize(boy);
        else
            v.clear();
    }
    RegCloseKey(k);
    return v;
}

IVirtualDesktopManager* Yonetici() {
    static IVirtualDesktopManager* y = nullptr;
    if (!y) CoCreateInstance(CLSID_VirtualDesktopManager, nullptr, CLSCTX_ALL, IID_PPV_ARGS(&y));
    return y;
}

void TusBas(std::initializer_list<WORD> tuslar) {
    std::vector<INPUT> girdiler;
    auto ekle = [&](WORD vk, bool birak) {
        INPUT in{};
        in.type = INPUT_KEYBOARD;
        in.ki.wVk = vk;
        in.ki.dwFlags = birak ? KEYEVENTF_KEYUP : 0;
        if (vk == VK_LEFT || vk == VK_RIGHT || vk == VK_LWIN) in.ki.dwFlags |= KEYEVENTF_EXTENDEDKEY;
        girdiler.push_back(in);
    };
    for (WORD t : tuslar) ekle(t, false);
    for (auto it = std::rbegin(tuslar); it != std::rend(tuslar); ++it) ekle(*it, true);
    SendInput((UINT)girdiler.size(), girdiler.data(), sizeof(INPUT));
}

HWND MasaustuListesi() {
    HWND prog = FindWindowW(L"Progman", nullptr);
    if (prog) {
        HWND dv = FindWindowExW(prog, nullptr, L"SHELLDLL_DefView", nullptr);
        if (dv) return FindWindowExW(dv, nullptr, L"SysListView32", nullptr);
    }
    HWND w = nullptr;
    while ((w = FindWindowExW(nullptr, w, L"WorkerW", nullptr)) != nullptr) {
        HWND dv = FindWindowExW(w, nullptr, L"SHELLDLL_DefView", nullptr);
        if (dv) return FindWindowExW(dv, nullptr, L"SysListView32", nullptr);
    }
    return nullptr;
}

std::wstring SurecYolu(DWORD pid) {
    HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!h) return {};
    wchar_t buf[MAX_PATH * 2];
    DWORD n = (DWORD)std::size(buf);
    std::wstring yol;
    if (QueryFullProcessImageNameW(h, 0, buf, &n)) yol.assign(buf, n);
    CloseHandle(h);
    return yol;
}

std::wstring DosyaAdi(const std::wstring& yol) {
    size_t i = yol.find_last_of(L"\\/");
    return i == std::wstring::npos ? yol : yol.substr(i + 1);
}

template <class F>
void SurecleriGez(F f) {
    HANDLE s = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (s == INVALID_HANDLE_VALUE) return;
    PROCESSENTRY32W pe{};
    pe.dwSize = sizeof(pe);
    if (Process32FirstW(s, &pe)) {
        do {
            if (!f(pe)) break;
        } while (Process32NextW(s, &pe));
    }
    CloseHandle(s);
}

}  // namespace

Bilgi MasaustuBilgisi() {
    std::vector<BYTE> ids = RegIkili(L"VirtualDesktopIDs");
    std::vector<BYTE> su = RegIkili(L"CurrentVirtualDesktop");
    Bilgi b;
    int sayi = (int)ids.size() / 16;
    b.sayi = std::max(1, sayi);
    if (su.size() == 16) {
        for (int i = 0; i < sayi; i++) {
            if (std::memcmp(ids.data() + i * 16, su.data(), 16) == 0) {
                b.sira = i;
                break;
            }
        }
    }
    return b;
}

void MasaustuneGit(int hedef1) {
    int hedef = hedef1 - 1;
    if (hedef < 0) return;
    Bilgi b = MasaustuBilgisi();
    for (int deneme = 0; b.sayi <= hedef && deneme < 5; deneme++) {
        TusBas({VK_CONTROL, VK_LWIN, 'D'});   // yeni masaustu olustur (ve ona gec)
        Sleep(600);
        b = MasaustuBilgisi();
    }
    int fark = hedef - b.sira;
    for (int i = 0; i < std::abs(fark); i++) {
        TusBas({VK_CONTROL, VK_LWIN, (WORD)(fark > 0 ? VK_RIGHT : VK_LEFT)});
        Sleep(300);
    }
}

int PencereninMasaustu(HWND pencere) {
    IVirtualDesktopManager* y = Yonetici();
    if (!y || !pencere) return 0;
    GUID g{};
    if (FAILED(y->GetWindowDesktopId(pencere, &g))) return 0;
    std::vector<BYTE> ids = RegIkili(L"VirtualDesktopIDs");
    for (int i = 0; i < (int)ids.size() / 16; i++)
        if (std::memcmp(ids.data() + i * 16, &g, 16) == 0) return i + 1;
    return 0;
}

bool MevcutMasaustundeMi(HWND pencere) {
    IVirtualDesktopManager* y = Yonetici();
    if (!y) return true;
    BOOL burada = TRUE;
    if (FAILED(y->IsWindowOnCurrentVirtualDesktop(pencere, &burada))) return true;
    return burada != FALSE;
}

void WinTuslariBirakilsin() {
    for (int i = 0; i < 130; i++) {
        if (!(GetAsyncKeyState(VK_LWIN) & 0x8000) && !(GetAsyncKeyState(VK_RWIN) & 0x8000)) return;
        Sleep(15);
    }
}

bool SimgeListesiVar() { return MasaustuListesi() != nullptr; }

bool IkonlarGorunurMu() {
    HWND lv = MasaustuListesi();
    return lv ? IsWindowVisible(lv) != FALSE : true;
}

void IkonlariAyarla(bool goster) {
    HWND lv = MasaustuListesi();
    if (!lv) return;
    if ((IsWindowVisible(lv) != FALSE) != goster)
        PostMessageW(GetParent(lv), WM_COMMAND, 0x7402, 0);   // Explorer'in "Masaustu simgelerini goster" komutu
}

std::wstring PencereExe(HWND pencere, std::wstring* tamYol) {
    DWORD pid = 0;
    GetWindowThreadProcessId(pencere, &pid);
    if (!pid) return {};
    std::wstring yol = SurecYolu(pid);
    if (tamYol) *tamYol = yol;
    return DosyaAdi(yol);
}

std::wstring PencereBasligi(HWND pencere) {
    wchar_t buf[512];
    int n = GetWindowTextW(pencere, buf, (int)std::size(buf));
    return std::wstring(buf, n > 0 ? n : 0);
}

HWND PencereBul(const std::wstring& exe, bool sadeceBuMasaustu) {
    struct Arama {
        const std::wstring* exe;
        bool buMasaustu;
        HWND sonuc = nullptr;
        long long enBuyuk = -1;
    } a{&exe, sadeceBuMasaustu};

    EnumWindows(
        [](HWND h, LPARAM l) -> BOOL {
            auto* a = reinterpret_cast<Arama*>(l);
            if (!IsWindowVisible(h) || GetWindow(h, GW_OWNER) != nullptr) return TRUE;
            if (GetWindowTextLengthW(h) == 0) return TRUE;
            if (GetWindowLongPtrW(h, GWL_EXSTYLE) & WS_EX_TOOLWINDOW) return TRUE;
            if (!util::Esit(PencereExe(h), *a->exe)) return TRUE;
            if (a->buMasaustu && !MevcutMasaustundeMi(h)) return TRUE;
            RECT r{};
            GetWindowRect(h, &r);
            long long alan = (long long)(r.right - r.left) * (r.bottom - r.top);
            if (alan > a->enBuyuk) {
                a->enBuyuk = alan;
                a->sonuc = h;
            }
            return TRUE;
        },
        reinterpret_cast<LPARAM>(&a));
    return a.sonuc;
}

void OneGetir(HWND h) {
    if (!h) return;
    if (IsIconic(h)) ShowWindow(h, SW_RESTORE);
    HWND on = GetForegroundWindow();
    DWORD onIs = on ? GetWindowThreadProcessId(on, nullptr) : 0;
    DWORD bizIs = GetCurrentThreadId();
    if (onIs && onIs != bizIs) AttachThreadInput(bizIs, onIs, TRUE);
    BringWindowToTop(h);
    SetForegroundWindow(h);
    if (onIs && onIs != bizIs) AttachThreadInput(bizIs, onIs, FALSE);
    if (GetForegroundWindow() != h) {
        // Windows arka plandaki surecin pencere one getirmesine izin vermezse: Alt tusu hilesi
        INPUT in[2]{};
        in[0].type = in[1].type = INPUT_KEYBOARD;
        in[0].ki.wVk = in[1].ki.wVk = VK_MENU;
        in[1].ki.dwFlags = KEYEVENTF_KEYUP;
        SendInput(2, in, sizeof(INPUT));
        SetForegroundWindow(h);
    }
}

bool HaricMi(const Ayarlar& ayar, const std::wstring& yol) {
    for (auto& h : ayar.haricYollar)
        if (util::Icerir(yol, h)) return true;
    return false;
}

bool OyunCalisiyorMu(const Ayarlar& ayar) {
    bool var = false;
    SurecleriGez([&](const PROCESSENTRY32W& pe) {
        std::wstring yol = SurecYolu(pe.th32ProcessID);
        if (util::Icerir(yol, L"\\steamapps\\common\\") && !HaricMi(ayar, yol)) {
            var = true;
            return false;
        }
        return true;
    });
    return var;
}

bool SurecCalisiyorMu(const std::wstring& exe) {
    bool var = false;
    SurecleriGez([&](const PROCESSENTRY32W& pe) {
        if (util::Esit(pe.szExeFile, exe)) {
            var = true;
            return false;
        }
        return true;
    });
    return var;
}

void SteamKapat(const Ayarlar& ayar) {
    if (!SurecCalisiyorMu(L"steam.exe")) return;
    if (OyunCalisiyorMu(ayar)) return;   // acik oyun varsa dokunma
    Calistir(ayar.steamExe, L"-shutdown");
}

void Calistir(const std::wstring& dosya, const std::wstring& parametre) {
    ShellExecuteW(nullptr, L"open", dosya.c_str(), parametre.empty() ? nullptr : parametre.c_str(), nullptr,
                  SW_SHOWNORMAL);
}

}  // namespace masaustu
