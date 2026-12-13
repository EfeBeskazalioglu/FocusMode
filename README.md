# Çalışma Modu

Windows için küçük bir odaklanma aracı: pomodoro, mola hatırlatmaları, dikkat dağıtan uygulama ve sitelere "soft-block", çalışma günlüğü ve istatistik penceresi. Tray'de çalışır, tek bir exe'dir, boştayken birkaç MB bellek kullanır.

## Ne yapar?

| Kısayol | |
|---|---|
| `Win + F9` | Çalışmaya başla (açıksa durumu gösterir, moladaysan geri döner) |
| `Win + F12` | Mola başlat / bitir |
| `Win + F10` | Çalışmayı bitir, oturum özetini göster |
| `Win + F8` | Hızlı not: aklına takılanı yaz, Enter'la kaydet, işine dön |

- **Pomodoro:** 25 dakika aralıksız çalışınca mola önerir, her 4 pomodoroda bir uzun mola. Sadece öneri, zorunlu değil.
- **Soft-block:** Çalışırken oyun ya da dikkat dağıtan bir site öne gelirse pencere küçültülür. 60 saniye içinde tekrar açarsan 10 dakika karışmaz. Yasak değil, refleksi bilinçli karara çevirir.
- **Hareketsizlik:** 30 dakika klavyeye/fareye dokunmazsan dönüşte "bu süre çalışma sayılsın mı?" diye sorar.
- **Virtual desktop:** Çalışmaya başlayınca Claude'un açık olduğu masaüstüne geçer.
- **Hızlı not:** Çalışırken aklına başka bir şey gelirse (bir site, bir soru) sekme açmak yerine küçük kutuya yaz. Notlar molada bildirimde önüne gelir, hepsi istatistik penceresinin **Notlar** sekmesinde durur. Dosya: günlüğün yanında `calisma_notlari.txt`.
- **Günlük ve istatistik:** Her oturum bir CSV'ye yazılır. Tray ikonuna tıklayınca son 14 günün grafiği ve gün gün liste açılır.

Tray ikonu durumu gösterir: gri halka = kapalı, yeşil = çalışıyor, turuncu = mola.

## Kurulum

1. [Releases](../../releases) sayfasından `CalismaModu.exe`'yi indir ve sabit bir klasöre koy (örneğin `%LOCALAPPDATA%\CalismaModu`).
2. Çalıştır. İlk açılışta yanına `calisma_modu.ini` ayar dosyasını oluşturur.
3. Tray menüsünden **Windows açılınca başlat**'ı işaretle.

GitHub CLI ile:

```
gh release download --repo EfeBeskazalioglu/calisma-modu --pattern CalismaModu.exe
```

## Ayarlar

Her şey `calisma_modu.ini` dosyasında: kısayollar, pomodoro süreleri, engellenen uygulama ve siteler, günlük dosyasının yeri. Tray menüsündeki **Ayarları aç** ile düzenleyip **Ayarları yeniden yükle** demen yeterli.

Birden fazla bilgisayarda aynı günlüğü kullanmak için `[Gunluk]` bölümündeki `dosya` ayarını senkronize bir klasöre (Google Drive, OneDrive...) yönlendir.

## Derleme

Gerekenler: Visual Studio Build Tools (C++ masaüstü geliştirme), CMake ve Ninja (Build Tools ile gelir).

```
build.bat
```

Çıktı: `build\CalismaModu.exe`. [Dear ImGui](https://github.com/ocornut/imgui) CMake tarafından otomatik indirilir. Her `v*` etiketi GitHub Actions'ta derlenip Releases'a eklenir.

## Kod düzeni

| Dosya | |
|---|---|
| `src/uygulama.*` | Tray, kısayollar, oturum/mola durumu, soft-block |
| `src/istatistik.*` | Dear ImGui + DirectX 11 istatistik penceresi |
| `src/masaustu.*` | Virtual desktop, masaüstü ikonları, pencere ve süreç yardımcıları |
| `src/gunluk.*` | CSV günlüğü ve toplamlar |
| `src/ayarlar.*` | INI ayar dosyası ve varsayılanlar |
| `src/bildirim.*` | Sağ altta beliren bildirim penceresi |
| `src/hizlinot.*` | Hızlı not kutusu (Win32 popup) |
| `src/notlar.*` | Not dosyası: ekle, listele, sil |
