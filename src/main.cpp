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
    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    for (int i = 1; argv && i + 1 < argc; i++)
        if (_wcsicmp(argv[i], L"--config") == 0) ayarYolu = argv[i + 1];
    if (argv) LocalFree(argv);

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
        if (uygulama.Baslat(inst, ayarYolu)) sonuc = uygulama.Calistir();
        gUygulama = nullptr;
    }
    CoUninitialize();
    if (kilit) CloseHandle(kilit);
    return sonuc;
}
