// Calisma Modu: odaklanma, pomodoro ve calisma takibi icin kucuk bir Windows tray uygulamasi.
#include <windows.h>
#include <objbase.h>
#include <shellapi.h>

#include <functional>
#include <string>

#include "ayarlar.h"
#include "util.h"
#include "uygulama.h"

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, PWSTR, int) {
    std::wstring ayarYolu = VarsayilanAyarYolu();
    DWORD eskiPid = 0;   // --guncellendi: yerine gectigimiz kopya
    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    for (int i = 1; argv && i + 1 < argc; i++) {
        if (_wcsicmp(argv[i], L"--config") == 0) ayarYolu = argv[i + 1];
        if (_wcsicmp(argv[i], L"--guncellendi") == 0) eskiPid = (DWORD)_wtoi(argv[i + 1]);
    }
    if (argv) LocalFree(argv);

    // Guncellemeden sonra: eski kopya kapanana kadar bekle (tek kopya kilidini o tutuyor), sonra eski exe'yi sil
    std::wstring eskiExe = util::ExeYolu();
    eskiExe = eskiExe.substr(0, eskiExe.size() - 4) + L".old.exe";
    if (eskiPid) {
        if (HANDLE h = OpenProcess(SYNCHRONIZE, FALSE, eskiPid)) {
            WaitForSingleObject(h, 20000);
            CloseHandle(h);
        }
    }
    for (int i = 0; i < 10 && util::DosyaVar(eskiExe) && !DeleteFileW(eskiExe.c_str()); i++) Sleep(200);

    // Tek kopya: zaten calisiyorsa istatistik penceresini ac ve cik.
    // Baska bir ayar dosyasiyla (--config) calisan kopya ayri sayilir (test icin).
    std::wstring kilitAdi = L"Local\\CalismaModu.TekKopya";
    if (!util::Esit(ayarYolu, VarsayilanAyarYolu()))
        kilitAdi += L"." + std::to_wstring(std::hash<std::wstring>{}(util::Kucuk(ayarYolu)));
    HANDLE kilit = CreateMutexW(nullptr, TRUE, kilitAdi.c_str());
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        if (HWND w = FindWindowW(L"CalismaModuAna", nullptr)) PostMessageW(w, WM_UYGULAMA_GOSTER, 0, 0);
        if (kilit) CloseHandle(kilit);
        return 0;
    }

    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    int sonuc = 1;
    {
        Uygulama uygulama;
        gUygulama = &uygulama;
        if (uygulama.Baslat(inst, ayarYolu, eskiPid != 0)) sonuc = uygulama.Calistir();
        gUygulama = nullptr;
    }
    CoUninitialize();
    if (kilit) CloseHandle(kilit);
    return sonuc;
}
