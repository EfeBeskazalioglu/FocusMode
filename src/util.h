#pragma once
#include <windows.h>
#include <cstdint>
#include <string>
#include <vector>

// Kucuk yardimci fonksiyonlar: metin donusumu, tarih, dosya.
namespace util {

std::wstring Genislet(const std::string& utf8);   // UTF-8 -> UTF-16
std::string Daralt(const std::wstring& wide);     // UTF-16 -> UTF-8

std::wstring Kirp(const std::wstring& s);
std::wstring Kucuk(std::wstring s);
bool Icerir(const std::wstring& metin, const std::wstring& parca);   // buyuk/kucuk harf duyarsiz
bool Esit(const std::wstring& a, const std::wstring& b);             // buyuk/kucuk harf duyarsiz
std::vector<std::wstring> Bol(const std::wstring& s, wchar_t ayirici);
bool TamSayi(const std::wstring& s, int& sonuc);

std::wstring SureMetni(int dakika);   // "2 sa 5 dk" / "45 dk"
std::wstring SureMetni(int calisma, int okuma);   // okuma varsa "2 sa 5 dk çalışma · 45 dk okuma"

// Windows gorunumu
bool KoyuTema();           // uygulamalar icin koyu tema secili mi
COLORREF VurguRengi();     // Windows vurgu rengi
std::wstring ExeKlasoru();
std::wstring ExeYolu();
std::wstring OrtamGenislet(const std::wstring& s);
int64_t SimdiMs();

// Tarih (yerel saat)
SYSTEMTIME YerelSimdi();
std::wstring TarihMetni(const SYSTEMTIME& st);   // yyyy-MM-dd
std::wstring SaatMetni(const SYSTEMTIME& st);    // HH:mm
SYSTEMTIME GunEkle(const SYSTEMTIME& st, int gun);
bool TarihCoz(const std::wstring& s, SYSTEMTIME& sonuc);
std::wstring BuHaftaninPazartesisi();
const wchar_t* GunKisaAdi(int haftaGunu);       // 0 = Pazar

// Dosya (UTF-8)
bool DosyaVar(const std::wstring& yol);
bool DosyaOku(const std::wstring& yol, std::wstring& icerik);
bool DosyaYaz(const std::wstring& yol, const std::wstring& icerik, bool bom);
// Once gecici dosyaya yazip yerine gecirir: elektrik kesilirse eski hali ya da yeni hali kalir, yarim dosya kalmaz
bool DosyaYazGuvenli(const std::wstring& yol, const std::wstring& icerik);
bool KlasorVar(const std::wstring& yol);
// Baslat menusune kisayol koyar; zaten bu exe'yi gosteriyorsa dokunmaz. COM acik olmali.
bool BaslatMenusuneEkle(const std::wstring& ad, const std::wstring& exe);
bool DosyayaEkle(const std::wstring& yol, const std::wstring& icerik);
void KlasoruOlustur(const std::wstring& dosyaYolu);

// Senkronize klasorde (Drive) iki bilgisayar ayni dosyaya yazinca cakisma kopyasi olusur.
// Bu yuzden her bilgisayar kendi dosyasina yazar: calisma_gunlugu.csv -> calisma_gunlugu.<BILGISAYAR>.csv
std::wstring BilgisayarAdi();                                  // dosya adina uygun (A-Z 0-9 - _)
std::wstring BilgisayarDosyasi(const std::wstring& temel);     // bu bilgisayarin dosyasi
// Okunacak dosyalar: temel dosya (varsa, eski surumlerin yazdigi) + tum bilgisayarlarin dosyalari.
// Drive'in "ad (1).csv" gibi cakisma kopyalari alinmaz.
std::vector<std::wstring> KardesDosyalar(const std::wstring& temel);

}  // namespace util
