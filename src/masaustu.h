#pragma once
#include <windows.h>

#include <string>

#include "ayarlar.h"

// Windows ile ilgili yardimcilar: virtual desktop, masaustu ikonlari, pencere/surec bulma.
namespace masaustu {

struct Bilgi {
    int sayi = 1;   // toplam virtual desktop
    int sira = 0;   // su anki, 0'dan
};
Bilgi MasaustuBilgisi();
void MasaustuneGit(int hedef);           // 1'den baslayan sira; yoksa olusturur
int PencereninMasaustu(HWND pencere);    // 1'den; tum masaustlerine sabitlenmisse veya bilinmiyorsa 0
bool MevcutMasaustundeMi(HWND pencere);
void WinTuslariBirakilsin();             // kisayoldaki Win tusu birakilana kadar bekler (en fazla 2 sn)

bool SimgeListesiVar();   // Explorer masaustunu kurdu mu
bool IkonlarGorunurMu();
void IkonlariAyarla(bool goster);

std::wstring PencereExe(HWND pencere, std::wstring* tamYol = nullptr);
std::wstring PencereBasligi(HWND pencere);
HWND PencereBul(const std::wstring& exe, bool sadeceBuMasaustu);   // en buyuk gorunur pencere
void OneGetir(HWND pencere);

bool HaricMi(const Ayarlar& ayar, const std::wstring& yol);
bool OyunCalisiyorMu(const Ayarlar& ayar);
bool SurecCalisiyorMu(const std::wstring& exe);
void SteamKapat(const Ayarlar& ayar);
void Calistir(const std::wstring& dosya, const std::wstring& parametre = L"");

}  // namespace masaustu
