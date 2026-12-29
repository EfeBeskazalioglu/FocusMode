#pragma once
#include <windows.h>

#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "acikoturum.h"
#include "ayarlar.h"
#include "bildirim.h"
#include "derssecici.h"
#include "guncelleme.h"
#include "gunluk.h"
#include "hizlinot.h"
#include "istatistik.h"
#include "kitaplar.h"
#include "liste.h"
#include "notlar.h"

constexpr UINT WM_UYGULAMA_TRAY = WM_APP + 1;
constexpr UINT WM_UYGULAMA_GOSTER = WM_APP + 2;   // ikinci kopya acilmaya calisirsa
constexpr UINT WM_UYGULAMA_GUNCELLEME = WM_APP + 3;   // guncelleme denetimi/indirmesi bitti

// Calisma modunun beyni: tray ikonu, kisayollar, oturum/mola durumu, soft-block.
class Uygulama {
public:
    // guncellendi: kendini guncelleyen eski kopyanin yerine acildi
    bool Baslat(HINSTANCE inst, const std::wstring& ayarYolu, bool guncellendi);
    int Calistir();

    // WinEvent hook'undan cagrilir
    void OnPlanDegisti(HWND pencere);
    void PencereyiKontrolEt(HWND pencere);

private:
    static LRESULT CALLBACK PencereIslevi(HWND h, UINT m, WPARAM w, LPARAM l);
    LRESULT Mesaj(UINT m, WPARAM w, LPARAM l);

    // Komutlar
    void CalismaBaslat();
    void OturumuBaslat(const std::wstring& ders);
    void DersSec();
    void DersiDegistir(const std::wstring& yeni);
    void MolaDegistir();
    void CalismaBitir();
    void HizliNot();
    void Guncelle();
    void GuncellemeMesaji(WPARAM tur);
    void GuncellemeyiKur();
    void Kapanirken(bool windowsKapaniyor = false);
    std::wstring BekleyenNotlarMetni(size_t enFazla);
    std::wstring ListeHatirlatmasi();
    std::vector<std::wstring> DersListesi() { return DersSecenekleri(ayar_.dersler, kitaplar_.Okunanlar()); }

    // Oturum yardimcilari
    void Zamanlayici();
    void HareketsizlikSor(int64_t donus);
    bool UygulamalariAc();
    int HedefMasaustu();
    bool PomodoroSay();
    int BugunPomodoro() const { return bugunPomodoroOnceki_ + oturumPomodoro_; }
    int64_t CalismaSuresiMs() const;
    std::wstring DurumMetni() const;
    std::wstring BugunMetni(int netDk) const;   // "Bugün: ..." satiri; netDk: acik oturumun suresi
    void GunToplaminiAl();                      // bugunOnceki_ ve arkadaslari
    void GunlugeYaz(int dk);
    OturumKaydi AcikKayit(int dk) const;

    // Beklenmedik kapanma (elektrik kesintisi, cokme): bkz. acikoturum.h
    void AcikOturumuSakla();
    void YarimKalaniYukle();
    void YarimKalaniTamamla();   // simgeleri geri ac, oturumu gunluge yaz (Explorer ve gunluk klasoru hazir olunca)
    CanliDurum Canli() const;

    // Soft-block
    void HookBaslat();
    void HookDurdur();
    void BaslikHookunuGuncelle(HWND pencere);
    std::wstring KuralBul(const std::wstring& exe, const std::wstring& yol, const std::wstring& baslik) const;

    // Arayuz ve ayarlar
    void TrayEkle();
    void TrayGuncelle();
    void MenuGoster();
    std::vector<std::wstring> AyarlariYukle(bool ilk, bool sessiz = false);
    std::vector<std::wstring> AyarlariKaydet(const Ayarlar& yeni);
    void KisayollariKaydet(std::wstring& uyari);
    void GunlukKlasorunuAc();
    bool OtomatikBaslatmaAcik() const;
    void EskiOtomatikBaslatmayiTasi();
    void OtomatikBaslatmaDegistir();

    HINSTANCE inst_ = nullptr;
    HWND hwnd_ = nullptr;
    UINT taskbarCreated_ = 0;
    std::wstring ayarYolu_;
    bool ozelAyarYolu_ = false;
    Ayarlar ayar_;
    Gunluk gunluk_;
    Bildirim bildirim_;
    IstatistikPenceresi istatistik_;
    HizliNotKutusu notKutusu_;
    DersSecici dersSecici_;
    Notlar notlar_;
    Liste liste_;
    Kitaplar kitaplar_;
    std::wstring listeBildirimi_;   // listenin hatirlatildigi gun (gunde bir kez)
    Guncelleme guncelleme_;
    std::wstring yeniSurum_, bildirilenSurum_;   // bulunan guncelleme ("v0.4.0")
    bool guncelleniyor_ = false;
    std::vector<std::wstring> bekleyenNotlar_;   // bu calisma parcasinda alinan, molada gosterilecek notlar
    HICON ikonKapali_ = nullptr, ikonCalisma_ = nullptr, ikonMola_ = nullptr;
    HWINEVENTHOOK onPlanHook_ = nullptr, baslikHook_ = nullptr;
    DWORD baslikPid_ = 0;

    // Oturum durumu
    bool aktif_ = false, molada_ = false, uzunMola_ = false, soruAcik_ = false;
    int oturumNo_ = 0;
    std::wstring baslangicSaati_;
    std::wstring ders_;                 // bu oturumun dersi (bos: etiketsiz)
    int64_t calismaMs_ = 0;             // biten calisma parcalarinin toplami (net)
    int64_t segmentBaslangic_ = 0;      // su anki calisma parcasinin baslangici
    int64_t kesintisizBaslangic_ = 0;   // son moladan beri
    int64_t molaMs_ = 0, molaBaslangic_ = 0, molaSonHatirlatma_ = 0, sonMolaOnerisi_ = 0;
    int64_t haricMs_ = 0, hareketsizlikBaslangic_ = 0;
    int molaSayisi_ = 0, oturumPomodoro_ = 0;
    int bugunOnceki_ = 0, bugunOkumaOnceki_ = 0, bugunPomodoroOnceki_ = 0;   // bugun, acik oturumdan once
    int calismaMasaustu_ = 1;
    int denemeSayisi_ = 0, devamSayisi_ = 0;
    std::map<std::wstring, int> detay_;
    std::map<std::wstring, int64_t> uyarildi_, izinBitis_;
    bool ikonlarBaslangictaGorunur_ = true;

    // Onceki calismadan yarim kalanlar
    AcikOturum yarim_;
    std::wstring sonSaklanan_;            // dosyadaki metin (degismedikce yeniden yazilmaz)
    int yarimDeneme_ = 0, simgeDeneme_ = 0, simgeAyni_ = 0;   // simgeAyni_: masaustu ust uste kac kez ayni halde goruldu
    bool simgeGorunur_ = false;
};

extern Uygulama* gUygulama;
