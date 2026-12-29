# FocusMode

Windows için küçük bir odaklanma aracı: pomodoro, mola hatırlatmaları, dikkat dağıtan uygulama ve sitelere "soft-block", çalışma günlüğü ve istatistik penceresi. Tray'de çalışır, tek bir exe'dir, boştayken birkaç MB bellek kullanır.

## Ne yapar?

| Kısayol | |
|---|---|
| `Win + F9` | Çalışmaya başla: ne çalıştığını seç (son ders seçili gelir, Enter yeter). Açıksa durumu gösterir, moladaysan geri döner |
| `Win + F12` | Mola başlat / bitir |
| `Win + F10` | Çalışmayı bitir, oturum özetini göster |
| `Win + F8` | Hızlı not: aklına takılanı yaz, Enter'la kaydet, işine dön |

Aynı işler istatistik penceresinden de yapılır: Özet sekmesinde oturum yokken **Çalışmaya başla**, çalışırken **Mola ver** / **Çalışmaya dön**, **Dersi değiştir** ve **Bitir** butonları var.

- **Pomodoro:** 25 dakika aralıksız çalışınca mola önerir, her 4 pomodoroda bir uzun mola. Sadece öneri, zorunlu değil.
- **Soft-block:** Çalışırken oyun ya da dikkat dağıtan bir site öne gelirse pencere küçültülür. 60 saniye içinde tekrar açarsan 10 dakika karışmaz. Yasak değil, refleksi bilinçli karara çevirir.
- **Beklenmedik kapanma:** Oturum sürerken elektrik kesilir ya da uygulama çökerse sonraki açılışta gizlenen masaüstü simgeleri geri gelir ve yarım kalan oturum günlüğe eklenir (en fazla son 15 saniye eksik).
- **Hareketsizlik:** 30 dakika klavyeye/fareye dokunmazsan dönüşte "bu süre çalışma sayılsın mı?" diye sorar.
- **Virtual desktop:** Çalışmaya başlayınca Claude'un açık olduğu masaüstüne geçer.
- **Hızlı not:** Çalışırken aklına başka bir şey gelirse (bir site, bir soru) sekme açmak yerine küçük kutuya yaz. Notlar molada bildirimde önüne gelir, hepsi istatistik penceresinin **Notlar** sekmesinde durur. Dosya: günlüğün yanında `calisma_notlari.<BILGISAYAR>.txt`.
- **Liste:** Her gün, haftanın belli günlerinde ya da haftada bir yaptığın şeyler ve tek seferlik yapılacaklar. İstatistik penceresinin **Liste** sekmesinde tıklayarak işaretlenir; her sabah temiz başlar, kaçırılan gün ya da seri tutulmaz. Bir madde isteğe bağlı olarak bir derse bağlanabilir: o gün (haftalıkta o hafta) o derste çalışınca kendiliğinden işaretlenir. Günün ilk oturumunu başlatınca bildirimde bir kez "Bugünün listesi: …" yazar. Tek seferlikler yapıldığı günden sonra listeden kalkar. Dosyalar günlüğün yanında: maddeler `calisma_listesi.txt` (elle de düzenlenebilir), işaretler `calisma_listesi.<BILGISAYAR>.csv`.
- **Ders etiketi:** Ayarlara ders listeni yazarsan `Win + F9` küçük bir seçim kutusu açar: `1`-`9` ders seçer, `0` etiketsiz, `Esc` vazgeçer. Çalışırken tray menüsündeki **Dersi değiştir** ile geçebilirsin; o ana kadarki süre eski dersin kaydı olarak yazılır.
- **Kitaplar:** Kitap notlarını Obsidian gibi bir yerde `.md` dosyaları olarak tutuyorsan ayarlardan klasörünü seç: başında (frontmatter) `durum: okunuyor` yazan her not, seçim kutusunda derslerin altında `Okuma: <not adı>` olarak çıkar. Yeni kitap eklenince listeye girer, durumu değişince kalkar; notlara hiçbir şey yazılmaz. Ders listende `Okuma` da varsa en sonda kalır (notunu henüz açmadığın kitap için).
- **Okuma ayrı sayılır:** `Okuma`, `Okuma: …` ve `Kuran` etiketli oturumlar çalışma toplamlarına karışmaz; Özet'te kendi kutusu ve sütunu vardır. Pomodorolar ikisini birlikte sayar.
- **Günlük ve istatistik:** Her oturum bir CSV'ye yazılır. Tray ikonuna tıklayınca istatistik penceresi açılır:
  - **Özet:** bugün, bu hafta, son 14 günün grafiği ve gün gün liste. Listede bir güne tıklayınca o günün oturumları açılır: başlangıç, süre, pomodoro ve ders düzeltilebilir, oturum silinebilir. **+ Oturum ekle** ile bilgisayarsız çalıştığın bir süreyi de yazabilirsin.
  - **Liste:** bugünün maddeleri; **Düzenle** ile madde ekleme, sıralama, tür / gün / ders seçme.
  - **Dersler:** bu hafta / son 30 gün / tümü için ders başına süre ve en son ne zaman çalışıldığı.
  - **Takvim:** son 12 ayın ısı haritası (GitHub tarzı), ders filtresi ve yıl özeti. "Tüm dersler" yalnız çalışmadır; **Okuma (tümü)** bütün kitapları toplar. Bir günün üstüne gelince o gün hangi derse ne kadar çalıştığın görünür.
  - **Notlar:** hızlı notların hepsi.
- **Güncelleme:** Günde bir GitHub'da yeni sürüm var mı diye bakar. Varsa tray menüsünde **Güncelle (vX)** çıkar; tıklayınca indirir, kendini değiştirir ve yeniden başlar. Kendiliğinden kurmaz, çalışma sürerken de güncellemez.

Tray ikonu durumu gösterir: gri halka = kapalı, yeşil = çalışıyor, turuncu = mola.

## Kurulum

1. [Releases](../../releases) sayfasından `FocusMode.exe`'yi indir ve sabit bir klasöre koy (örneğin `%LOCALAPPDATA%\FocusMode`).
2. Çalıştır. İlk açılışta yanına `calisma_modu.ini` ayar dosyasını oluşturur ve Başlat menüsüne **FocusMode** kısayolunu ekler.
3. Tray menüsünden **Windows açılınca başlat**'ı işaretle.

GitHub CLI ile:

```
gh release download --repo EfeBeskazalioglu/FocusMode --pattern FocusMode.exe
```

Uygulamanın eski adı Çalışma Modu'ydu. Eski sürümler kendini yerinde günceller (exe'nin dosya adı değişmez); ayar ve günlük dosyalarının adları da aynı kaldı (`calisma_modu.ini`, `calisma_gunlugu.*.csv`).

## Ayarlar

İstatistik penceresindeki **Ayarlar** düğmesi (ya da tray menüsündeki **Ayarlar…**) ayar sayfasını açar: kısayollar, pomodoro süreleri, ders listesi, kitap klasörü, masaüstü modu, çalışma başlarken açılacak uygulamalar, engellenen uygulama ve siteler, günlük dosyasının yeri, Windows açılınca başlatma ve güncelleme denetimi. **Kaydet** deyince değişiklikler hemen geçerli olur; kullanılamayan bir kısayol varsa orada gösterilir.

Ayarların hepsi exe'nin yanındaki `calisma_modu.ini` dosyasında durur (sayfadaki **INI dosyasını aç** bağlantısı). Elle düzenlersen tray menüsünden **Ayarları yeniden yükle** de. Sayfadan kaydedince dosya açıklamalarıyla birlikte yeniden yazılır, önceki hali `calisma_modu.ini.bak` olarak kalır.

Birden fazla bilgisayarda aynı günlüğü kullanmak için `[Gunluk]` bölümündeki `dosya` ayarını senkronize bir klasöre (Google Drive, OneDrive...) yönlendir. Her bilgisayar o dosyanın yanına kendi adıyla ayrı bir dosyaya yazar (`calisma_gunlugu.LAPTOP.csv`, `calisma_gunlugu.MASAUSTU.csv`...), istatistikler hepsini birlikte okur. İki bilgisayar aynı dosyaya yazmadığı için Drive'da çakışma kopyası oluşmaz, kayıt kaybolmaz. Eski sürümlerin yazdığı ortak `calisma_gunlugu.csv` de okunmaya devam eder.

## Derleme

Gerekenler: Visual Studio Build Tools (C++ masaüstü geliştirme), CMake ve Ninja (Build Tools ile gelir).

```
build.bat
```

Çıktı: `build\FocusMode.exe`. [Dear ImGui](https://github.com/ocornut/imgui) CMake tarafından otomatik indirilir. Her `v*` etiketi GitHub Actions'ta derlenip Releases'a eklenir.

Denerken gerçek ayar ve günlüğe dokunmamak için ayrı bir ayar dosyası ver: `FocusMode.exe --config C:\yol\test.ini`. Farklı ayar dosyasıyla açılan kopya, kurulu olanla aynı anda çalışabilir (kısayolları farklı seç). Güncellemeyi denemek için eski sürüm gibi görünen bir derleme: `cmake ... -DTEST_SURUMU=0.0.1`.

Pencere gerektirmeyen kısımların testleri: `cmake ... -DTESTLER=ON`, derle, `ctest`. GitHub Actions her derlemede çalıştırır.

## Kod düzeni

| Dosya | |
|---|---|
| `src/uygulama.*` | Tray, kısayollar, oturum/mola durumu, soft-block |
| `src/istatistik.*` | Dear ImGui + DirectX 11 istatistik penceresi (Özet, Dersler, Takvim, Notlar) |
| `src/ayarsayfasi.cpp` | İstatistik penceresindeki Ayarlar sayfası |
| `src/gunduzenle.cpp` | Bir günün oturumlarını düzeltme / silme / ekleme penceresi |
| `src/listesekmesi.cpp` | Liste sekmesi: işaretleme ve düzenleme |
| `src/arayuz.h` | Pencere ve ayar sayfasının paylaştığı tema ve metin yardımcıları |
| `src/derssecici.*` | Çalışmaya başlarken açılan ders seçim kutusu |
| `src/guncelleme.*` | GitHub'da yeni sürüm denetimi ve indirme (WinHTTP) |
| `src/masaustu.*` | Virtual desktop, masaüstü ikonları, pencere ve süreç yardımcıları |
| `src/acikoturum.*` | Açık oturumun yedeği (beklenmedik kapanmadan sonra tamamlamak için) |
| `src/gunluk.*` | CSV günlüğü (bilgisayar başına dosya), toplamlar, kayıt düzeltme |
| `src/kitaplar.*` | Okuma etiketleri, okunmakta olan kitaplar, seçim listesi |
| `src/ayarlar.*` | INI ayar dosyası: okuma, açıklamalarıyla yazma, varsayılanlar |
| `src/bildirim.*` | Sağ altta beliren bildirim penceresi |
| `src/hizlinot.*` | Hızlı not kutusu (Win32 popup) |
| `src/notlar.*` | Not dosyaları: ekle, listele, sil |
| `src/liste.*` | Liste dosyaları: maddeler, bilgisayar başına işaretler, derse bağlı maddeler |
| `test/testler.cpp` | Testler |
