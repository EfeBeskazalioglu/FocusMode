#include "uygulama.h"

#include <shellapi.h>

#include <algorithm>
#include <cmath>
#include <format>
#include <set>
#include <vector>

#include "masaustu.h"
#include "util.h"

Uygulama* gUygulama = nullptr;

namespace {

const wchar_t* ANA_SINIF = L"CalismaModuAna";
const wchar_t* RUN_ANAHTARI = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
const wchar_t* RUN_DEGERI = L"FocusMode";
const wchar_t* ESKI_RUN_DEGERI = L"CalismaModu";   // v0.5.0 ve oncesi

constexpr UINT_PTR ZMN_TIK = 1;        // 15 sn: mola onerileri, hareketsizlik, tray
constexpr UINT_PTR ZMN_YARIM = 3;      // 2 sn: beklenmedik kapanmadan kalanlar tamamlanana kadar
constexpr UINT_PTR ZMN_KONTROL = 2;    // 1.5 sn: hook'larin kacirdigi bir sey olursa diye yedek kontrol
constexpr int KISAYOL_BASLAT = 1, KISAYOL_BITIR = 2, KISAYOL_MOLA = 3, KISAYOL_NOT = 4;

enum Komut : UINT {
    K_ISTATISTIK = 100,
    K_BASLAT,
    K_MOLA,
    K_BITIR,
    K_AYAR_AC,
    K_AYAR_YENILE,
    K_GUNLUK_AC,
    K_OTOMATIK,
    K_CIKIS,
    K_NOT,
    K_DERS,
    K_GUNCELLE,
};

// Tray icin yuvarlak ikon (calisirken yesil, molada turuncu, kapaliyken gri halka)
HICON DaireIkonu(COLORREF renk, bool halka) {
    int s = GetSystemMetricsForDpi(SM_CXSMICON, GetDpiForSystem());
    BITMAPV5HEADER bi{};
    bi.bV5Size = sizeof(bi);
    bi.bV5Width = s;
    bi.bV5Height = -s;
    bi.bV5Planes = 1;
    bi.bV5BitCount = 32;
    bi.bV5Compression = BI_BITFIELDS;
    bi.bV5RedMask = 0x00FF0000;
    bi.bV5GreenMask = 0x0000FF00;
    bi.bV5BlueMask = 0x000000FF;
    bi.bV5AlphaMask = 0xFF000000;
    void* bitler = nullptr;
    HDC dc = GetDC(nullptr);
    HBITMAP renkli = CreateDIBSection(dc, reinterpret_cast<BITMAPINFO*>(&bi), DIB_RGB_COLORS, &bitler, nullptr, 0);
    ReleaseDC(nullptr, dc);
    if (!renkli) return LoadIcon(nullptr, IDI_APPLICATION);
    std::vector<BYTE> maskeBit(((s + 15) / 16) * 2 * s, 0);
    HBITMAP maske = CreateBitmap(s, s, 1, 1, maskeBit.data());

    auto* p = static_cast<uint32_t*>(bitler);
    float m = (s - 1) / 2.0f, r = s / 2.0f - 0.5f;
    float ic = halka ? r - std::max(1.6f, s / 7.0f) : -1.0f;
    for (int y = 0; y < s; y++) {
        for (int x = 0; x < s; x++) {
            float d = std::hypot(x - m, y - m);
            float a = std::clamp(r + 0.5f - d, 0.0f, 1.0f);
            if (halka) a *= std::clamp(d - ic + 0.5f, 0.0f, 1.0f);
            uint32_t A = (uint32_t)(a * 255.0f + 0.5f);
            p[y * s + x] = (A << 24) | ((uint32_t)GetRValue(renk) << 16) | ((uint32_t)GetGValue(renk) << 8) |
                           GetBValue(renk);
        }
    }
    ICONINFO ii{};
    ii.fIcon = TRUE;
    ii.hbmColor = renkli;
    ii.hbmMask = maske;
    HICON ikon = CreateIconIndirect(&ii);
    DeleteObject(renkli);
    DeleteObject(maske);
    return ikon;
}

// Zaman asimli mesaj kutusu (user32'deki belgelenmemis MessageBoxTimeoutW; yoksa normal MessageBox)
int MesajKutusu(const std::wstring& metin, const std::wstring& baslik, UINT tip, DWORD ms) {
    using Fn = int(WINAPI*)(HWND, LPCWSTR, LPCWSTR, UINT, WORD, DWORD);
    static Fn fn = reinterpret_cast<Fn>(GetProcAddress(GetModuleHandleW(L"user32.dll"), "MessageBoxTimeoutW"));
    tip |= MB_TOPMOST | MB_SETFOREGROUND;
    if (fn) return fn(nullptr, metin.c_str(), baslik.c_str(), tip, 0, ms);
    return MessageBoxW(nullptr, metin.c_str(), baslik.c_str(), tip);
}

void CALLBACK OlayGeriCagirma(HWINEVENTHOOK, DWORD olay, HWND hwnd, LONG idObject, LONG idChild, DWORD, DWORD) {
    if (!gUygulama || !hwnd) return;
    if (olay == EVENT_SYSTEM_FOREGROUND) {
        gUygulama->OnPlanDegisti(hwnd);
    } else if (olay == EVENT_OBJECT_NAMECHANGE && idObject == OBJID_WINDOW && idChild == CHILDID_SELF &&
               hwnd == GetForegroundWindow()) {
        gUygulama->PencereyiKontrolEt(hwnd);   // tarayicida sekme degisti
    }
}

int Dakika(int64_t ms) { return (int)std::llround(ms / 60000.0); }

}  // namespace

// ============================== Baslatma ve dongu ==============================

bool Uygulama::Baslat(HINSTANCE inst, const std::wstring& ayarYolu, bool guncellendi) {
    inst_ = inst;
    ayarYolu_ = ayarYolu;
    ozelAyarYolu_ = !util::Esit(ayarYolu, VarsayilanAyarYolu());

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = PencereIslevi;
    wc.hInstance = inst;
    wc.lpszClassName = ANA_SINIF;
    RegisterClassExW(&wc);
    hwnd_ = CreateWindowExW(0, ANA_SINIF, L"FocusMode", WS_OVERLAPPED, 0, 0, 0, 0, nullptr, nullptr, inst, this);
    if (!hwnd_) return false;
    taskbarCreated_ = RegisterWindowMessageW(L"TaskbarCreated");

    ikonKapali_ = DaireIkonu(RGB(140, 146, 156), true);
    ikonCalisma_ = DaireIkonu(RGB(46, 158, 79), false);
    ikonMola_ = DaireIkonu(RGB(230, 140, 40), false);

    bildirim_.Olustur(inst);
    notKutusu_.Olustur(inst);
    dersSecici_.Olustur(inst);
    IstatistikPenceresi::Baglanti b;
    b.notlar = [this] { return notlar_.Hepsi(); };
    b.notSil = [this](const Not& n) { notlar_.Sil(n); };
    b.notTusu = [this] { return ayar_.notTusu; };
    b.liste = [this]() -> Liste& { return liste_; };
    b.kayitlar = [this] { return gunluk_.Kayitlar(); };
    b.dersler = [this] { return DersListesi(); };
    b.canli = [this] { return Canli(); };
    b.komut = [this](OturumKomutu k) {
        UINT id = k == OturumKomutu::Baslat ? K_BASLAT
                : k == OturumKomutu::Mola   ? K_MOLA
                : k == OturumKomutu::Bitir  ? K_BITIR
                                            : K_DERS;
        PostMessageW(hwnd_, WM_COMMAND, id, 0);
    };
    b.gunlukAc = [this] { GunlukKlasorunuAc(); };
    b.ayarlar = [this] { return ayar_; };
    b.ayarlariKaydet = [this](const Ayarlar& a) { return AyarlariKaydet(a); };
    b.otomatikAcik = [this] { return OtomatikBaslatmaAcik(); };
    b.otomatikAyarla = [this](bool acik) {
        if (acik != OtomatikBaslatmaAcik()) OtomatikBaslatmaDegistir();
    };
    b.kayitDuzenle = [this](const std::vector<Kayit>& silinen, const std::vector<std::pair<Kayit, Kayit>>& degisen,
                            const std::vector<OturumKaydi>& eklenen, std::wstring& hata) {
        if (!gunluk_.Duzenle(silinen, degisen, eklenen, hata)) return false;
        if (aktif_) {   // tray'deki "bugun" toplami acik oturumdan oncesini onbellekte tutuyor
            GunToplaminiAl();
            TrayGuncelle();
        }
        return true;
    };
    b.iniAc = [this] { masaustu::Calistir(L"notepad.exe", L"\"" + ayarYolu_ + L"\""); };
    istatistik_.Ayarla(inst, ikonCalisma_, std::move(b));

    AyarlariYukle(true);
    TrayEkle();
    if (!ozelAyarYolu_) {   // test kopyalari kayit defterine ve Baslat menusune dokunmasin
        EskiOtomatikBaslatmayiTasi();
        util::BaslatMenusuneEkle(L"FocusMode", util::ExeYolu());   // exe'nin adi eski kalmis olsa da aramada ciksin
    }
    guncelleme_.Baslat(hwnd_, WM_UYGULAMA_GUNCELLEME, ayar_.guncellemeKontrol);
    YarimKalaniYukle();
    if (guncellendi) bildirim_.Goster(L"FocusMode güncellendi: v" + util::Genislet(CALISMA_MODU_SURUM), 6000);
    return true;
}

int Uygulama::Calistir() {
    MSG msg;
    // Mesajdan sonra yarim saniye beklemeden cizilir: ImGui girdiyi kareler arasina yayar, ipuclari gecikmeli acilir
    DWORD sonMesaj = 0;
    while (true) {
        if (istatistik_.Acik()) {
            // Istatistik penceresi ondeyken her kare cizilir; arkadayken bir mesaj gelene kadar beklenir
            DWORD bekle = istatistik_.Bekleme();
            if (bekle && GetTickCount() - sonMesaj > 500)
                MsgWaitForMultipleObjectsEx(0, nullptr, bekle, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
            while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
                if (msg.message == WM_QUIT) return (int)msg.wParam;
                // Sadece pencerenin kendi mesajlari (fare, klavye...); oturum zamanlayicilari tek kare cizdirir
                if (msg.hwnd == istatistik_.Pencere()) sonMesaj = GetTickCount();
                TranslateMessage(&msg);
                DispatchMessageW(&msg);
            }
            istatistik_.Kare();
        } else {
            BOOL r = GetMessageW(&msg, nullptr, 0, 0);
            if (r <= 0) return r == 0 ? (int)msg.wParam : 1;
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
}

LRESULT CALLBACK Uygulama::PencereIslevi(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(l);
        SetWindowLongPtrW(h, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(cs->lpCreateParams));
    }
    auto* self = reinterpret_cast<Uygulama*>(GetWindowLongPtrW(h, GWLP_USERDATA));
    if (self && self->hwnd_ == h) return self->Mesaj(m, w, l);
    return DefWindowProcW(h, m, w, l);
}

LRESULT Uygulama::Mesaj(UINT m, WPARAM w, LPARAM l) {
    switch (m) {
        case WM_HOTKEY:
            if (w == KISAYOL_BASLAT) CalismaBaslat();
            else if (w == KISAYOL_BITIR) CalismaBitir();
            else if (w == KISAYOL_MOLA) MolaDegistir();
            else if (w == KISAYOL_NOT) HizliNot();
            return 0;
        case WM_TIMER:
            if (w == ZMN_TIK) Zamanlayici();
            else if (w == ZMN_YARIM) YarimKalaniTamamla();
            else if (w == ZMN_KONTROL) PencereyiKontrolEt(GetForegroundWindow());
            return 0;
        case WM_UYGULAMA_TRAY:
            switch (LOWORD(l)) {
                case NIN_SELECT:
                case NIN_KEYSELECT:
                    istatistik_.Ac();
                    break;
                case WM_CONTEXTMENU:
                    MenuGoster();
                    break;
            }
            return 0;
        case WM_UYGULAMA_GOSTER:
            istatistik_.Ac();
            return 0;
        case WM_UYGULAMA_GUNCELLEME:
            GuncellemeMesaji(w);
            return 0;
        case WM_COMMAND:
            switch (LOWORD(w)) {
                case K_ISTATISTIK: istatistik_.Ac(); break;
                case K_BASLAT: CalismaBaslat(); break;
                case K_MOLA: MolaDegistir(); break;
                case K_BITIR: CalismaBitir(); break;
                case K_NOT: HizliNot(); break;
                case K_DERS: DersSec(); break;
                case K_GUNCELLE: Guncelle(); break;
                case K_AYAR_AC: istatistik_.AyarlariAc(); break;
                case K_AYAR_YENILE: AyarlariYukle(false); break;
                case K_GUNLUK_AC: GunlukKlasorunuAc(); break;
                case K_OTOMATIK: OtomatikBaslatmaDegistir(); break;
                case K_CIKIS:
                    Kapanirken();
                    DestroyWindow(hwnd_);
                    break;
            }
            return 0;
        case WM_QUERYENDSESSION:
            return TRUE;
        case WM_ENDSESSION:
            if (w) Kapanirken(true);   // Windows kapanirken acik oturum kaybolmasin
            return 0;
        case WM_DESTROY: {
            HookDurdur();
            guncelleme_.Durdur();
            NOTIFYICONDATAW nid{};
            nid.cbSize = sizeof(nid);
            nid.hWnd = hwnd_;
            nid.uID = 1;
            Shell_NotifyIconW(NIM_DELETE, &nid);
            PostQuitMessage(0);
            return 0;
        }
    }
    if (m == taskbarCreated_ && taskbarCreated_ != 0) {   // Explorer yeniden basladi
        TrayEkle();
        return 0;
    }
    return DefWindowProcW(hwnd_, m, w, l);
}

// ================================== Komutlar ===================================

void Uygulama::CalismaBaslat() {
    masaustu::WinTuslariBirakilsin();
    if (aktif_) {
        if (molada_) {   // moladayken basinca molayi bitirir
            MolaDegistir();
            return;
        }
        masaustu::MasaustuneGit(calismaMasaustu_);
        Sleep(300);
        if (!UygulamalariAc()) bildirim_.Goster(DurumMetni(), 6000);
        return;
    }
    std::vector<std::wstring> dersler = DersListesi();
    if (dersler.empty()) {
        OturumuBaslat(L"");
        return;
    }
    dersSecici_.Goster(dersler, gunluk_.SonDers(), L"Ne çalışıyorsun?", L"Enter: başla   ·   Esc: vazgeç",
                       [this](const std::wstring& ders) {
                           if (!aktif_) OturumuBaslat(ders);
                       });
}

// Calisirken dersi degistir: o ana kadarki sure eski dersin satiri olarak yazilir
void Uygulama::DersSec() {
    masaustu::WinTuslariBirakilsin();
    if (!aktif_) {
        CalismaBaslat();
        return;
    }
    if (molada_) {
        bildirim_.Goster(L"Dersi moladan dönünce değiştirebilirsin.");
        return;
    }
    std::vector<std::wstring> dersler = DersListesi();
    if (dersler.empty()) {
        bildirim_.Goster(L"Ders listesi boş. Ayarlardan ders ekleyebilirsin.");
        return;
    }
    // Hareketsiz gecen sure varsa once sorulsun: yoksa yeni dersin sayacindan dusulurdu
    if (hareketsizlikBaslangic_ && !soruAcik_) {
        LASTINPUTINFO li{sizeof(li)};
        GetLastInputInfo(&li);
        HareketsizlikSor(util::SimdiMs() - (int64_t)(DWORD)(GetTickCount() - li.dwTime));
        if (!aktif_ || molada_) return;
    }
    dersSecici_.Goster(dersler, ders_, L"Dersi değiştir", L"Enter: değiştir   ·   Esc: vazgeç",
                       [this](const std::wstring& ders) { DersiDegistir(ders); });
}

void Uygulama::DersiDegistir(const std::wstring& yeni) {
    if (!aktif_ || molada_ || yeni == ders_) return;
    int netDk = Dakika(CalismaSuresiMs());
    std::wstring eski = ders_.empty() ? L"Etiketsiz" : ders_;
    std::wstring mesaj;
    if (netDk > 0) {
        GunlugeYaz(netDk);
        // Yeni satir icin sayaclar sifirlanir; kesintisiz sure (pomodoro) kaldigi yerden devam eder
        GunToplaminiAl();
        oturumPomodoro_ = 0;
        calismaMs_ = 0;
        segmentBaslangic_ = util::SimdiMs();
        molaMs_ = 0;
        molaSayisi_ = 0;
        haricMs_ = 0;
        denemeSayisi_ = 0;
        devamSayisi_ = 0;
        detay_.clear();
        baslangicSaati_ = util::SaatMetni(util::YerelSimdi());
        mesaj = eski + L": " + util::SureMetni(netDk) + L" kaydedildi.\n";
    }
    ders_ = yeni;
    AcikOturumuSakla();
    mesaj += L"Şimdi: " + (ders_.empty() ? std::wstring(L"etiketsiz") : ders_);
    bildirim_.Goster(mesaj, 5000);
    TrayGuncelle();
    istatistik_.VeriYenile();
}

void Uygulama::OturumuBaslat(const std::wstring& ders) {
    ders_ = ders;
    aktif_ = true;
    molada_ = false;
    uzunMola_ = false;
    oturumNo_++;
    baslangicSaati_ = util::SaatMetni(util::YerelSimdi());
    int64_t simdi = util::SimdiMs();
    calismaMs_ = 0;
    segmentBaslangic_ = simdi;
    kesintisizBaslangic_ = simdi;
    molaMs_ = 0;
    molaSayisi_ = 0;
    sonMolaOnerisi_ = 0;
    haricMs_ = 0;
    hareketsizlikBaslangic_ = 0;
    GunToplaminiAl();
    oturumPomodoro_ = 0;
    denemeSayisi_ = 0;
    devamSayisi_ = 0;
    detay_.clear();
    uyarildi_.clear();
    izinBitis_.clear();
    bekleyenNotlar_.clear();

    if (ayar_.steamKapat) masaustu::SteamKapat(ayar_);
    if (ayar_.ikonlariGizle) {
        // Onceki calismadan gizli kaldiysa asil hali gorunurdur
        ikonlarBaslangictaGorunur_ = yarim_.simgelerGizli || masaustu::IkonlarGorunurMu();
        yarim_.simgelerGizli = false;
        AcikOturumuSakla();   // gizlemeden once: hemen ardindan elektrik kesilse de geri acilsin
        masaustu::IkonlariAyarla(false);
    }
    HookBaslat();
    SetTimer(hwnd_, ZMN_TIK, 15000, nullptr);
    SetTimer(hwnd_, ZMN_KONTROL, 1500, nullptr);
    TrayGuncelle();

    calismaMasaustu_ = HedefMasaustu();
    masaustu::MasaustuneGit(calismaMasaustu_);
    Sleep(300);
    if (!UygulamalariAc()) {
        std::wstring m = ders_.empty() ? L"FocusMode açık. İyi çalışmalar."
                                       : L"FocusMode açık: " + ders_ + L". İyi çalışmalar.";
        if (bugunOnceki_ > 0 || bugunOkumaOnceki_ > 0)
            m += L"\nBugün şimdiye kadar: " + util::SureMetni(bugunOnceki_, bugunOkumaOnceki_);
        std::wstring liste = ListeHatirlatmasi();
        if (!liste.empty()) m += L"\n" + liste;
        bildirim_.Goster(m, liste.empty() ? 4000 : 7000);
    }
}

void Uygulama::MolaDegistir() {
    masaustu::WinTuslariBirakilsin();
    if (!aktif_) {
        bildirim_.Goster(L"Mola için önce " + ayar_.baslatTusu + L" ile çalışmaya başla.");
        return;
    }
    int64_t simdi = util::SimdiMs();
    if (!molada_) {
        calismaMs_ += simdi - segmentBaslangic_;
        bool sayildi = PomodoroSay();
        uzunMola_ = sayildi && ayar_.uzunMolaHer > 0 && BugunPomodoro() % ayar_.uzunMolaHer == 0;
        molada_ = true;
        molaBaslangic_ = simdi;
        molaSonHatirlatma_ = 0;
        molaSayisi_++;
        hareketsizlikBaslangic_ = 0;
        std::wstring don = L"Dönünce " + ayar_.molaTusu + L" (ya da " + ayar_.baslatTusu + L").";
        std::wstring mesaj;
        if (uzunMola_)
            mesaj = std::format(L"{}. pomodoro tamam, uzun mola zamanı.\nYaklaşık {} dk dinlen. {}", BugunPomodoro(),
                                ayar_.uzunMolaDk, don);
        else if (sayildi)
            mesaj = std::format(L"{}. pomodoro tamam. Kısa mola, engeller kapalı.\n{}", BugunPomodoro(), don);
        else
            mesaj = L"Mola başladı, engeller kapalı.\n" + don;
        // Calisirken alinan notlar molada one gelir
        bool notVar = !bekleyenNotlar_.empty();
        if (notVar) mesaj += L"\n\nAldığın notlar:\n" + BekleyenNotlarMetni(5);
        bildirim_.Goster(mesaj, notVar ? 15000 : (uzunMola_ ? 6000 : 4000));
    } else {
        int64_t sure = simdi - molaBaslangic_;
        molaMs_ += sure;
        molada_ = false;
        segmentBaslangic_ = simdi;
        kesintisizBaslangic_ = simdi;
        sonMolaOnerisi_ = 0;
        uyarildi_.clear();
        masaustu::MasaustuneGit(calismaMasaustu_);
        if (HWND c = masaustu::PencereBul(L"claude.exe", true)) masaustu::OneGetir(c);
        bildirim_.Goster(L"Tekrar çalışmadasın. Mola " + util::SureMetni((int)(sure / 60000)) + L" sürdü.");
    }
    TrayGuncelle();
}

void Uygulama::CalismaBitir() {
    masaustu::WinTuslariBirakilsin();
    if (!aktif_) {
        Gunluk::Toplam t = gunluk_.Toplamlar();
        bildirim_.Goster(std::format(L"FocusMode kapalı.\nBugün: {} · {} pomodoro\nBu hafta: {}",
                                     util::SureMetni(t.bugun, t.bugunOkuma), t.pomodoro,
                                     util::SureMetni(t.hafta, t.haftaOkuma)),
                         6000);
        return;
    }
    if (!molada_) PomodoroSay();
    int netDk = Dakika(CalismaSuresiMs());
    if (molada_) molaMs_ += util::SimdiMs() - molaBaslangic_;
    aktif_ = false;
    molada_ = false;
    KillTimer(hwnd_, ZMN_TIK);
    KillTimer(hwnd_, ZMN_KONTROL);
    HookDurdur();
    TrayGuncelle();
    if (ayar_.ikonlariGizle) masaustu::IkonlariAyarla(ikonlarBaslangictaGorunur_);
    GunlugeYaz(netDk);
    AcikOturumuSakla();
    istatistik_.VeriYenile();
    Gunluk::Toplam t = gunluk_.Toplamlar();

    std::wstring kitap = OkumaKitabi(ders_);
    std::wstring ozet = ders_.empty() ? L"" : (kitap.empty() ? L"Ders: " + ders_ : L"Kitap: " + kitap) + L"\n";
    ozet += L"Bu oturum: " + util::SureMetni(netDk) + (OkumaMi(ders_) ? L" okuma" : L" çalışma");
    if (oturumPomodoro_) ozet += std::format(L", {} pomodoro", oturumPomodoro_);
    if (molaSayisi_) ozet += std::format(L"\nMola: {} kez, toplam {}", molaSayisi_, util::SureMetni(Dakika(molaMs_)));
    if (haricMs_ >= 60000) ozet += L"\nSayılmayan hareketsiz süre: " + util::SureMetni((int)(haricMs_ / 60000));
    ozet += std::format(L"\n\nKaçma denemesi: {}", denemeSayisi_);
    for (auto& [ad, sayi] : detay_) ozet += std::format(L"\n     • {}: {}", ad, sayi);
    if (devamSayisi_) ozet += std::format(L"\nBunlardan {} tanesinde yine de devam ettin.", devamSayisi_);
    if (!bekleyenNotlar_.empty()) ozet += L"\n\nAldığın notlar:\n" + BekleyenNotlarMetni(8);
    ozet += std::format(L"\n\nBugün toplam: {} · {} pomodoro\nBu hafta: {}", util::SureMetni(t.bugun, t.bugunOkuma),
                        t.pomodoro, util::SureMetni(t.hafta, t.haftaOkuma));

    if (util::Esit(ayar_.masaustuModu, L"sabit")) masaustu::MasaustuneGit(ayar_.evMasaustu);
    MesajKutusu(ozet, L"Çalışma oturumu bitti", MB_OK | MB_ICONINFORMATION, 60000);
}

void Uygulama::HizliNot() {
    masaustu::WinTuslariBirakilsin();
    notKutusu_.Goster([this](const std::wstring& metin) {
        if (!notlar_.Ekle(metin)) {
            bildirim_.Goster(L"Not kaydedilemedi:\n" + notlar_.Dosya(), 8000);
            return;
        }
        bool molayaKalsin = aktif_ && !molada_;
        if (molayaKalsin) bekleyenNotlar_.push_back(util::Kirp(metin));
        bildirim_.Goster(molayaKalsin ? L"Not alındı, molada önüne gelecek." : L"Not alındı.", 1800);
        istatistik_.VeriYenile();
    });
}

// Gunun ilk oturumunda tek satirlik hatirlatma: "Bugünün listesi: Su iç, Kitap · 2 yapılacak".
// Bugun zaten calisildiysa ya da bugun gosterildiyse bos doner.
std::wstring Uygulama::ListeHatirlatmasi() {
    std::wstring bugun = util::TarihMetni(util::YerelSimdi());
    if (bugunOnceki_ > 0 || bugunOkumaOnceki_ > 0 || listeBildirimi_ == bugun) return L"";
    liste_.Yukle();
    std::set<std::wstring> bugunDers, haftaDers;
    std::wstring pzt = util::BuHaftaninPazartesisi();
    for (const Kayit& k : gunluk_.Kayitlar())
        if (!k.ders.empty() && k.dk > 0 && k.tarih >= pzt && k.tarih <= bugun) haftaDers.insert(k.ders);
    if (!ders_.empty()) {   // simdi baslanan derse bagli madde zaten isaretlenecek
        bugunDers.insert(ders_);
        haftaDers.insert(ders_);
    }
    std::vector<Madde> bekleyen = liste_.Bekleyenler(bugunDers, haftaDers);
    if (bekleyen.empty()) return L"";
    listeBildirimi_ = bugun;
    std::wstring adlar;
    int gosterilen = 0, kalan = 0, tek = 0;
    for (const Madde& m : bekleyen) {
        if (m.tur == MaddeTuru::Tek) tek++;
        else if (gosterilen < 4) adlar += (gosterilen++ ? L", " : L"") + m.metin;
        else kalan++;
    }
    std::wstring s = L"Bugünün listesi: " + adlar;
    if (kalan) s += std::format(L" +{}", kalan);
    if (tek) s += (adlar.empty() ? L"" : L" · ") + std::format(L"{} yapılacak", tek);
    return s;
}

// Bekleyen notlari "• not" satirlari olarak verir ve listeyi bosaltir
std::wstring Uygulama::BekleyenNotlarMetni(size_t enFazla) {
    std::wstring m;
    for (size_t i = 0; i < bekleyenNotlar_.size() && i < enFazla; i++) {
        std::wstring n = bekleyenNotlar_[i];
        if (n.size() > 70) n = n.substr(0, 68) + L"…";
        m += (i ? L"\n• " : L"• ") + n;
    }
    if (bekleyenNotlar_.size() > enFazla)
        m += std::format(L"\n+{} not daha (İstatistikler → Notlar)", bekleyenNotlar_.size() - enFazla);
    bekleyenNotlar_.clear();
    return m;
}

void Uygulama::Kapanirken(bool windowsKapaniyor) {
    if (!aktif_) return;
    if (!molada_) PomodoroSay();
    int netDk = Dakika(CalismaSuresiMs());
    if (molada_) molaMs_ += util::SimdiMs() - molaBaslangic_;
    aktif_ = false;
    molada_ = false;
    GunlugeYaz(netDk);
    if (ayar_.ikonlariGizle) {
        masaustu::IkonlariAyarla(ikonlarBaslangictaGorunur_);
        // Explorer da kapaniyor, bunu yapamayabilir: sonraki acilista bir daha bakilir
        if (windowsKapaniyor && ikonlarBaslangictaGorunur_) yarim_.simgelerGizli = true;
    }
    AcikOturumuSakla();
}

OturumKaydi Uygulama::AcikKayit(int dk) const {
    OturumKaydi k;
    SYSTEMTIME simdi = util::YerelSimdi();
    k.tarih = util::TarihMetni(simdi);
    k.baslangic = baslangicSaati_;
    k.bitis = util::SaatMetni(simdi);
    k.dk = dk;
    k.kacma = denemeSayisi_;
    k.devam = devamSayisi_;
    for (auto& [ad, sayi] : detay_) k.detay += (k.detay.empty() ? L"" : L", ") + ad + L" " + std::to_wstring(sayi);
    k.molaDk = Dakika(molaMs_);
    k.pomodoro = oturumPomodoro_;
    k.ders = ders_;
    return k;
}

void Uygulama::GunlugeYaz(int dk) {
    OturumKaydi k = AcikKayit(dk);
    std::wstring yedek;
    if (!gunluk_.Yaz(k, &yedek))
        bildirim_.Goster(L"Günlük dosyasına yazılamadı (açık ya da kilitli olabilir).\nOturum şuraya kaydedildi: " + yedek,
                         10000);
}

// ============================= Beklenmedik kapanma =============================

void Uygulama::AcikOturumuSakla() {
    AcikOturum a = yarim_;
    if (aktif_) {
        a.simgelerGizli = a.simgelerGizli || (ayar_.ikonlariGizle && ikonlarBaslangictaGorunur_);
        int64_t simdi = util::SimdiMs(), ms = CalismaSuresiMs();
        // Bilgisayar basinda olunmayan sure daha sorulmadi: calisma sayma
        if (hareketsizlikBaslangic_) ms -= simdi - hareketsizlikBaslangic_;
        OturumKaydi k = AcikKayit(Dakika(ms));
        if (molada_) k.molaDk = Dakika(molaMs_ + simdi - molaBaslangic_);
        else if (!hareketsizlikBaslangic_ && simdi - kesintisizBaslangic_ >= (int64_t)ayar_.pomodoroMinDk * 60000)
            k.pomodoro++;
        if (k.dk > 0) a.kayitlar.push_back(k);
    }
    std::wstring metin = a.Bos() ? L"" : AcikOturumMetni(a);
    if (metin == sonSaklanan_) return;
    std::wstring yol = ayarYolu_ + L".oturum";
    if (metin.empty() ? (DeleteFileW(yol.c_str()) || !util::DosyaVar(yol)) : util::DosyaYazGuvenli(yol, metin))
        sonSaklanan_ = metin;
}

void Uygulama::YarimKalaniYukle() {
    std::wstring yol = ayarYolu_ + L".oturum", metin;
    if (!util::DosyaVar(yol) || !util::DosyaOku(yol, metin)) return;
    yarim_ = AcikOturumCoz(metin);
    sonSaklanan_ = metin;
    if (yarim_.Bos()) AcikOturumuSakla();
    else SetTimer(hwnd_, ZMN_YARIM, 2000, nullptr);
}

void Uygulama::YarimKalaniTamamla() {
    yarimDeneme_++;
    // Bilgisayar acilirken Explorer simgeleri once kurup sonra gosterir: uc kez ust uste ayni gorulmeden dokunma,
    // yoksa gosterilmek uzere olan simgeleri gizlerdik
    if (yarim_.simgelerGizli && !aktif_) {
        if (!masaustu::SimgeListesiVar()) {
            simgeAyni_ = 0;
        } else {
            bool gorunur = masaustu::IkonlarGorunurMu();
            simgeAyni_ = gorunur == simgeGorunur_ ? simgeAyni_ + 1 : 1;
            simgeGorunur_ = gorunur;
            if (simgeAyni_ >= 3) {
                if (gorunur || ++simgeDeneme_ > 3) yarim_.simgelerGizli = false;
                else masaustu::IkonlariAyarla(true);
                simgeAyni_ = 0;
            }
        }
    }
    // Gunluk senkronize bir surucude (Drive) olabilir, acilista gec baglanir. Klasor gelip bu bilgisayarin dosyasi
    // hala yoksa bir dakika bekle: dosya listesi henuz tamamlanmamis olabilir
    std::wstring dosya = gunluk_.Dosya();
    if (!yarim_.kayitlar.empty() && util::KlasorVar(dosya.substr(0, dosya.find_last_of(L"\\/"))) &&
        (util::DosyaVar(dosya) || yarimDeneme_ >= 30)) {
        std::vector<Kayit> mevcut = gunluk_.Kayitlar();
        std::wstring mesaj;
        for (const OturumKaydi& k : yarim_.kayitlar) {
            bool var = false;   // gunluge yazildiktan hemen sonra kapanmis olabilir
            for (const Kayit& m : mevcut)
                if (m.tarih == k.tarih && m.baslangic == k.baslangic && m.ders == k.ders && m.dk >= k.dk) var = true;
            if (var) continue;
            std::wstring yedek;
            bool yazildi = gunluk_.Yaz(k, &yedek);
            mesaj += L"\n" + (k.ders.empty() ? std::wstring(L"Etiketsiz") : k.ders) + L", " + k.baslangic + L"–" + k.bitis +
                     L": " + util::SureMetni(k.dk) + (yazildi ? L"" : L" (şuraya yazıldı: " + yedek + L")");
        }
        yarim_.kayitlar.clear();
        AcikOturumuSakla();
        if (aktif_) GunToplaminiAl();
        istatistik_.VeriYenile();
        if (!mesaj.empty())
            bildirim_.Goster(L"FocusMode beklenmedik kapanmıştı, yarım kalan oturumun günlüğe eklendi:" + mesaj, 12000);
    }
    if (yarim_.Bos()) KillTimer(hwnd_, ZMN_YARIM);
    AcikOturumuSakla();
}

// ============================ Sure takibi ve mola ==============================

void Uygulama::Zamanlayici() {
    if (!aktif_) return;
    AcikOturumuSakla();
    int64_t simdi = util::SimdiMs();
    if (molada_) {
        int gecenDk = (int)((simdi - molaBaslangic_) / 60000);
        int hedef = uzunMola_ ? ayar_.uzunMolaDk : ayar_.molaDk;
        if (hedef > 0 && gecenDk >= hedef &&
            (molaSonHatirlatma_ == 0 || simdi - molaSonHatirlatma_ >= (int64_t)ayar_.molaHatirlatmaDk * 60000)) {
            molaSonHatirlatma_ = simdi;
            bildirim_.Goster(std::format(L"Mola {} dk oldu. Dönmeye hazırsan {}.", gecenDk, ayar_.molaTusu), 8000);
        }
        TrayGuncelle();
        return;
    }

    if (ayar_.hareketsizSoruDk > 0 && !soruAcik_) {
        LASTINPUTINFO li{};
        li.cbSize = sizeof(li);
        GetLastInputInfo(&li);
        int64_t bosta = (int64_t)(DWORD)(GetTickCount() - li.dwTime);
        if (!hareketsizlikBaslangic_ && bosta >= (int64_t)ayar_.hareketsizSoruDk * 60000) {
            hareketsizlikBaslangic_ = simdi - bosta;
        } else if (hareketsizlikBaslangic_ && bosta < 20000) {
            HareketsizlikSor(simdi - bosta);
            if (!aktif_ || molada_) return;
        }
    }

    if (ayar_.molaOneriDk > 0 && !hareketsizlikBaslangic_) {
        int64_t s = util::SimdiMs();
        int kesintisizDk = (int)((s - kesintisizBaslangic_) / 60000);
        if (kesintisizDk >= ayar_.molaOneriDk &&
            (sonMolaOnerisi_ == 0 || s - sonMolaOnerisi_ >= (int64_t)ayar_.molaOneriTekrarDk * 60000)) {
            sonMolaOnerisi_ = s;
            int siradaki = BugunPomodoro() + 1;
            if (ayar_.uzunMolaHer > 0 && siradaki % ayar_.uzunMolaHer == 0)
                bildirim_.Goster(std::format(L"{} dk oldu, {}. pomodoro tamam.\nUzun mola zamanı ({} dk): {}.",
                                             kesintisizDk, siradaki, ayar_.uzunMolaDk, ayar_.molaTusu),
                                 8000);
            else
                bildirim_.Goster(std::format(L"{} dk oldu, {}. pomodoro tamam.\nKısa mola için {}.", kesintisizDk,
                                             siradaki, ayar_.molaTusu),
                                 8000);
        }
    }
    TrayGuncelle();
}

void Uygulama::HareketsizlikSor(int64_t donus) {
    int64_t bas = hareketsizlikBaslangic_;
    hareketsizlikBaslangic_ = 0;
    int64_t sure = donus - bas;
    if (sure < 60000) return;
    int oturum = oturumNo_;
    soruAcik_ = true;
    int cevap = MesajKutusu(std::format(L"{} boyunca bilgisayara dokunmadın.\n\nBu süre {} sayılsın mı?\n"
                                        L"({} Evet de.)",
                                        util::SureMetni((int)(sure / 60000)), OkumaMi(ders_) ? L"okuma" : L"çalışma",
                                        OkumaMi(ders_) ? L"Kitap okuyorsan" : L"Ders videosu izliyorsan"),
                            L"FocusMode", MB_YESNO | MB_ICONQUESTION, 300000);
    soruAcik_ = false;
    if (oturum != oturumNo_ || !aktif_ || cevap == IDYES) return;
    calismaMs_ -= sure;
    haricMs_ += sure;
    kesintisizBaslangic_ = util::SimdiMs();
    TrayGuncelle();
}

bool Uygulama::PomodoroSay() {
    if (util::SimdiMs() - kesintisizBaslangic_ >= (int64_t)ayar_.pomodoroMinDk * 60000) {
        oturumPomodoro_++;
        return true;
    }
    return false;
}

int64_t Uygulama::CalismaSuresiMs() const {
    return calismaMs_ + ((aktif_ && !molada_) ? util::SimdiMs() - segmentBaslangic_ : 0);
}

void Uygulama::GunToplaminiAl() {
    Gunluk::Toplam t = gunluk_.Toplamlar();
    bugunOnceki_ = t.bugun;
    bugunOkumaOnceki_ = t.bugunOkuma;
    bugunPomodoroOnceki_ = t.pomodoro;
}

std::wstring Uygulama::BugunMetni(int netDk) const {
    bool okuma = OkumaMi(ders_);
    return std::format(L"Bugün: {} · {} pomodoro",
                       util::SureMetni(bugunOnceki_ + (okuma ? 0 : netDk), bugunOkumaOnceki_ + (okuma ? netDk : 0)),
                       BugunPomodoro());
}

std::wstring Uygulama::DurumMetni() const {
    int net = Dakika(CalismaSuresiMs());
    std::wstring m = ders_.empty() ? L"" : ders_ + L"\n";
    m += L"Bu oturum: " + util::SureMetni(net) + L"\n" + BugunMetni(net);
    if (denemeSayisi_) m += std::format(L"\nKaçma denemesi: {}", denemeSayisi_);
    return m;
}

CanliDurum Uygulama::Canli() const {
    CanliDurum c;
    c.aktif = aktif_;
    if (!aktif_) return c;
    int64_t simdi = util::SimdiMs();
    c.molada = molada_;
    c.uzunMola = uzunMola_;
    c.calismaDk = Dakika(CalismaSuresiMs());
    c.molaDk = Dakika(molaMs_ + (molada_ ? simdi - molaBaslangic_ : 0));
    c.pomodoro = oturumPomodoro_;
    c.kacma = denemeSayisi_;
    c.moladaGecenDk = molada_ ? (int)((simdi - molaBaslangic_) / 60000) : 0;
    c.moladaGecenSn = molada_ ? (int)((simdi - molaBaslangic_) / 1000) : 0;
    c.kesintisizSn = molada_ ? 0 : (int)((simdi - kesintisizBaslangic_) / 1000);
    c.pomodoroHedefDk = ayar_.molaOneriDk;
    c.molaHedefDk = uzunMola_ ? ayar_.uzunMolaDk : ayar_.molaDk;
    c.siradakiPomodoro = BugunPomodoro() + 1;
    c.ders = ders_;
    return c;
}

int Uygulama::HedefMasaustu() {
    std::wstring mod = util::Kucuk(ayar_.masaustuModu);
    if (mod == L"sabit") return ayar_.calismaMasaustu;
    if (mod == L"claude") {
        if (HWND c = masaustu::PencereBul(L"claude.exe", false)) {
            int d = masaustu::PencereninMasaustu(c);
            if (d > 0) return d;
        }
    }
    return masaustu::MasaustuBilgisi().sira + 1;
}

// Claude baska masaustunde kalip uyari gosterildiyse true dondurur
bool Uygulama::UygulamalariAc() {
    if (ayar_.tarayiciAc && util::DosyaVar(ayar_.tarayiciExe)) {
        std::wstring exe = ayar_.tarayiciExe.substr(ayar_.tarayiciExe.find_last_of(L"\\/") + 1);
        if (!masaustu::PencereBul(exe, true)) {
            std::wstring p = L"--new-window";
            if (!ayar_.tarayiciUrl.empty()) p += L" \"" + ayar_.tarayiciUrl + L"\"";
            masaustu::Calistir(ayar_.tarayiciExe, p);
            Sleep(800);
        }
    }
    if (ayar_.claudeAc) {
        if (HWND c = masaustu::PencereBul(L"claude.exe", true)) {
            masaustu::OneGetir(c);
        } else if (masaustu::PencereBul(L"claude.exe", false)) {
            bildirim_.Goster(L"Claude diğer masaüstünde kaldı.\nBir kerelik: Win+Tab → Claude'a sağ tık →\n"
                             L"'bu uygulamanın pencerelerini tüm masaüstlerinde göster'.",
                             10000);
            return true;
        } else {
            masaustu::Calistir(L"shell:AppsFolder\\" + ayar_.claudeAppId);
        }
    }
    return false;
}

// ================================== Soft-block =================================

void Uygulama::HookBaslat() {
    if (!onPlanHook_)
        onPlanHook_ = SetWinEventHook(EVENT_SYSTEM_FOREGROUND, EVENT_SYSTEM_FOREGROUND, nullptr, OlayGeriCagirma, 0, 0,
                                      WINEVENT_OUTOFCONTEXT | WINEVENT_SKIPOWNPROCESS);
    BaslikHookunuGuncelle(GetForegroundWindow());
}

void Uygulama::HookDurdur() {
    if (onPlanHook_) UnhookWinEvent(onPlanHook_);
    if (baslikHook_) UnhookWinEvent(baslikHook_);
    onPlanHook_ = baslikHook_ = nullptr;
    baslikPid_ = 0;
}

// Baslik degisikliklerini sadece on plandaki surec icin dinle (tarayici sekme degisimleri icin)
void Uygulama::BaslikHookunuGuncelle(HWND pencere) {
    DWORD pid = 0;
    if (pencere) GetWindowThreadProcessId(pencere, &pid);
    if (pid == baslikPid_ && baslikHook_) return;
    if (baslikHook_) UnhookWinEvent(baslikHook_);
    baslikHook_ = nullptr;
    baslikPid_ = pid;
    if (pid && pid != GetCurrentProcessId())
        baslikHook_ = SetWinEventHook(EVENT_OBJECT_NAMECHANGE, EVENT_OBJECT_NAMECHANGE, nullptr, OlayGeriCagirma, pid,
                                      0, WINEVENT_OUTOFCONTEXT);
}

void Uygulama::OnPlanDegisti(HWND pencere) {
    if (!aktif_) return;
    BaslikHookunuGuncelle(pencere);
    PencereyiKontrolEt(pencere);
}

std::wstring Uygulama::KuralBul(const std::wstring& exe, const std::wstring& yol, const std::wstring& baslik) const {
    if (masaustu::HaricMi(ayar_, yol)) return {};
    try {
        for (const auto& k : ayar_.uygulamalar) {
            if (k.exeler.empty() && k.yol.empty() && !k.baslikVar) continue;   // bos kural her seyi yakalamasin
            if (!k.exeler.empty()) {
                bool eslesti = false;
                for (const auto& e : k.exeler)
                    if (util::Esit(e, exe)) {
                        eslesti = true;
                        break;
                    }
                if (!eslesti) continue;
            }
            if (!k.yol.empty() && !util::Icerir(yol, k.yol)) continue;
            if (k.baslikVar && !std::regex_search(baslik, k.baslik)) continue;
            return k.ad;
        }
        bool tarayici = false;
        for (const auto& t : ayar_.tarayicilar)
            if (util::Esit(t, exe)) {
                tarayici = true;
                break;
            }
        if (!tarayici || util::Icerir(baslik, L"Claude")) return {};
        for (const auto& s : ayar_.siteler)
            if (std::regex_search(baslik, s.baslik)) return s.ad;
    } catch (const std::exception&) {
    }
    return {};
}

void Uygulama::PencereyiKontrolEt(HWND pencere) {
    if (!aktif_ || molada_ || !pencere || pencere == hwnd_ || pencere == istatistik_.Pencere()) return;
    std::wstring yol;
    std::wstring exe = masaustu::PencereExe(pencere, &yol);
    if (exe.empty()) return;
    std::wstring kural = KuralBul(exe, yol, masaustu::PencereBasligi(pencere));
    if (kural.empty()) return;

    int64_t simdi = util::SimdiMs();
    if (auto it = izinBitis_.find(kural); it != izinBitis_.end() && simdi < it->second) return;
    if (auto it = uyarildi_.find(kural); it != uyarildi_.end()) {
        int64_t gecen = simdi - it->second;
        if (gecen < 1500) return;
        if (gecen < (int64_t)ayar_.tekrarSuresiSn * 1000) {
            // Uyaridan kisa sure sonra tekrar acti: bilincli secim, izin ver
            izinBitis_[kural] = simdi + (int64_t)ayar_.izinDk * 60000;
            uyarildi_.erase(it);
            devamSayisi_++;
            bildirim_.Goster(std::format(L"Tamam, {} {} dk serbest.", kural, ayar_.izinDk));
            return;
        }
    }

    uyarildi_[kural] = simdi;
    denemeSayisi_++;
    detay_[kural]++;
    ShowWindowAsync(pencere, SW_MINIMIZE);
    if (HWND c = masaustu::PencereBul(L"claude.exe", true)) masaustu::OneGetir(c);
    bildirim_.Goster(std::format(L"Çalışma modundasın ({}).\nYine de açmak istersen {} sn içinde tekrar aç.", kural,
                                 ayar_.tekrarSuresiSn));
}

// ================================= Guncelleme ==================================

namespace {
// CalismaModu.exe -> CalismaModu.new.exe / CalismaModu.old.exe
std::wstring YanDosya(const std::wstring& exe, const wchar_t* ek) {
    size_t n = exe.size();
    if (n > 4 && util::Esit(exe.substr(n - 4), L".exe")) return exe.substr(0, n - 4) + ek;
    return exe + ek;
}
}  // namespace

void Uygulama::GuncellemeMesaji(WPARAM tur) {
    Guncelleme::Surum s;
    if (tur == GUNCELLEME_VAR) {
        if (!guncelleme_.Bulunan(s)) return;
        yeniSurum_ = s.etiket;
        if (bildirilenSurum_ != s.etiket) {   // ayni surum icin bir kez
            bildirilenSurum_ = s.etiket;
            bildirim_.Goster(L"Yeni sürüm var: " + s.etiket + L"\nTray menüsünden \"Güncelle (" + s.etiket +
                                 L")\" ile kurabilirsin.",
                             8000);
        }
    } else if (tur == GUNCELLEME_INDIRILDI) {
        GuncellemeyiKur();
    } else {
        guncelleniyor_ = false;
        bildirim_.Goster(L"Güncelleme indirilemedi. Daha sonra tekrar dene.", 6000);
    }
}

void Uygulama::Guncelle() {
    if (guncelleniyor_ || yeniSurum_.empty()) return;
    if (aktif_) {   // acik oturum yarida kalmasin
        bildirim_.Goster(L"Güncellemeyi çalışmayı bitirince yapabilirsin (" + ayar_.bitirTusu + L").", 6000);
        return;
    }
    guncelleniyor_ = true;
    bildirim_.Goster(yeniSurum_ + L" indiriliyor…", 4000);
    guncelleme_.Indir(YanDosya(util::ExeYolu(), L".new.exe"));
}

// Indirilen exe'yi calisanin yerine koyar, yenisini baslatir ve kapanir
void Uygulama::GuncellemeyiKur() {
    std::wstring exe = util::ExeYolu();
    std::wstring yeni = YanDosya(exe, L".new.exe"), eski = YanDosya(exe, L".old.exe");
    auto vazgec = [&](const std::wstring& neden) {
        guncelleniyor_ = false;
        DeleteFileW(yeni.c_str());
        bildirim_.Goster(neden, 8000);
    };
    if (aktif_) {
        vazgec(L"Çalışma sürerken güncelleme kurulmadı. Bitirince tekrar dene.");
        return;
    }
    // Calisan exe silinemez ama yeniden adlandirilabilir
    DeleteFileW(eski.c_str());
    if (!MoveFileExW(exe.c_str(), eski.c_str(), MOVEFILE_REPLACE_EXISTING)) {
        vazgec(L"Güncelleme kurulamadı: exe yeniden adlandırılamadı.");
        return;
    }
    if (!MoveFileExW(yeni.c_str(), exe.c_str(), MOVEFILE_REPLACE_EXISTING)) {
        MoveFileExW(eski.c_str(), exe.c_str(), MOVEFILE_REPLACE_EXISTING);
        vazgec(L"Güncelleme kurulamadı: yeni exe yerine konamadı.");
        return;
    }
    std::wstring komut = L"\"" + exe + L"\" --guncellendi " + std::to_wstring(GetCurrentProcessId());
    if (ozelAyarYolu_) komut += L" --config \"" + ayarYolu_ + L"\"";
    STARTUPINFOW si{};
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(exe.c_str(), komut.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi)) {
        // Geri al: eski exe yerine donsun
        MoveFileExW(exe.c_str(), yeni.c_str(), MOVEFILE_REPLACE_EXISTING);
        MoveFileExW(eski.c_str(), exe.c_str(), MOVEFILE_REPLACE_EXISTING);
        vazgec(L"Güncelleme kurulamadı: yeni sürüm başlatılamadı.");
        return;
    }
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    Kapanirken();
    DestroyWindow(hwnd_);
}

// ============================== Tray, menu, ayarlar ============================

void Uygulama::TrayEkle() {
    NOTIFYICONDATAW nid{};
    nid.cbSize = sizeof(nid);
    nid.hWnd = hwnd_;
    nid.uID = 1;
    nid.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP | NIF_SHOWTIP;
    nid.uCallbackMessage = WM_UYGULAMA_TRAY;
    nid.hIcon = ikonKapali_;
    wcscpy_s(nid.szTip, L"FocusMode: kapalı");
    Shell_NotifyIconW(NIM_ADD, &nid);
    nid.uVersion = NOTIFYICON_VERSION_4;
    Shell_NotifyIconW(NIM_SETVERSION, &nid);
    TrayGuncelle();
}

void Uygulama::TrayGuncelle() {
    std::wstring ipucu;
    HICON ikon = ikonKapali_;
    if (!aktif_) {
        ipucu = L"FocusMode: kapalı";
    } else if (molada_) {
        ikon = ikonMola_;
        ipucu = (uzunMola_ ? L"Uzun molada: " : L"Molada: ") +
                util::SureMetni((int)((util::SimdiMs() - molaBaslangic_) / 60000));
    } else {
        ikon = ikonCalisma_;
        int net = Dakika(CalismaSuresiMs());
        ipucu = std::format(L"{}{}: {}\n{}", OkumaMi(ders_) ? L"Okuyorsun" : L"Çalışıyorsun",
                            ders_.empty() ? std::wstring() : L" (" + KisaAd(ders_) + L")", util::SureMetni(net),
                            BugunMetni(net));
    }
    NOTIFYICONDATAW nid{};
    nid.cbSize = sizeof(nid);
    nid.hWnd = hwnd_;
    nid.uID = 1;
    nid.uFlags = NIF_ICON | NIF_TIP | NIF_SHOWTIP;
    nid.hIcon = ikon;
    wcsncpy_s(nid.szTip, ipucu.c_str(), _TRUNCATE);
    Shell_NotifyIconW(NIM_MODIFY, &nid);
}

void Uygulama::MenuGoster() {
    HMENU m = CreatePopupMenu();
    AppendMenuW(m, MF_STRING, K_ISTATISTIK, L"İstatistikler");
    if (!yeniSurum_.empty())
        AppendMenuW(m, MF_STRING | (guncelleniyor_ ? MF_GRAYED : 0), K_GUNCELLE,
                    (guncelleniyor_ ? L"Güncelleniyor (" + yeniSurum_ + L")…" : L"Güncelle (" + yeniSurum_ + L")").c_str());
    AppendMenuW(m, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(m, MF_STRING, K_BASLAT,
                (aktif_ ? std::wstring(L"Çalışma masaüstüne dön") : std::wstring(L"Çalışmaya başla")).append(L"\t" + ayar_.baslatTusu).c_str());
    AppendMenuW(m, MF_STRING | (aktif_ ? 0 : MF_GRAYED), K_MOLA,
                (molada_ ? std::wstring(L"Moladan dön") : std::wstring(L"Mola ver")).append(L"\t" + ayar_.molaTusu).c_str());
    AppendMenuW(m, MF_STRING | (aktif_ ? 0 : MF_GRAYED), K_BITIR, (L"Çalışmayı bitir\t" + ayar_.bitirTusu).c_str());
    if (aktif_ && !DersListesi().empty())
        AppendMenuW(m, MF_STRING | (molada_ ? MF_GRAYED : 0), K_DERS,
                    (L"Dersi değiştir (" + (ders_.empty() ? std::wstring(L"etiketsiz") : KisaAd(ders_)) + L")…").c_str());
    AppendMenuW(m, MF_STRING, K_NOT, (L"Hızlı not\t" + ayar_.notTusu).c_str());
    AppendMenuW(m, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(m, MF_STRING, K_GUNLUK_AC, L"Günlük klasörünü aç");
    AppendMenuW(m, MF_STRING, K_AYAR_AC, L"Ayarlar…");
    AppendMenuW(m, MF_STRING, K_AYAR_YENILE, L"Ayarları yeniden yükle");
    AppendMenuW(m, MF_STRING | (OtomatikBaslatmaAcik() ? MF_CHECKED : 0), K_OTOMATIK, L"Windows açılınca başlat");
    AppendMenuW(m, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(m, MF_STRING, K_CIKIS, L"Çıkış");
    SetMenuDefaultItem(m, K_ISTATISTIK, FALSE);

    POINT p;
    GetCursorPos(&p);
    SetForegroundWindow(hwnd_);   // menunun disina tiklayinca kapanmasi icin gerekli
    TrackPopupMenu(m, TPM_RIGHTBUTTON | TPM_BOTTOMALIGN, p.x, p.y, 0, hwnd_, nullptr);
    PostMessageW(hwnd_, WM_NULL, 0, 0);
    DestroyMenu(m);
}

// Gunlukler bilgisayar basina ayri dosyada: klasoru acip bu bilgisayarin dosyasini sec
void Uygulama::GunlukKlasorunuAc() {
    std::wstring dosya = gunluk_.Dosya();
    if (!util::DosyaVar(dosya)) {
        auto liste = util::KardesDosyalar(ayar_.gunlukDosyasi.empty() ? util::ExeKlasoru() + L"\\calisma_gunlugu.csv"
                                                                     : util::OrtamGenislet(ayar_.gunlukDosyasi));
        if (!liste.empty()) dosya = liste.front();
    }
    if (util::DosyaVar(dosya))
        masaustu::Calistir(L"explorer.exe", L"/select,\"" + dosya + L"\"");
    else
        masaustu::Calistir(dosya.substr(0, dosya.find_last_of(L"\\/") + 1));
}

// Ayarlar sayfasindan: INI'yi yeniden yazip yukler; sorunlari dondurur
std::vector<std::wstring> Uygulama::AyarlariKaydet(const Ayarlar& yeni) {
    if (!AyarDosyasiniYaz(ayarYolu_, yeni)) return {L"Ayar dosyası yazılamadı: " + ayarYolu_};
    return AyarlariYukle(false, true);
}

std::vector<std::wstring> Uygulama::AyarlariYukle(bool ilk, bool sessiz) {
    std::vector<std::wstring> uyarilar;
    Ayarlar yeni;
    AyarDosyasiniOku(ayarYolu_, yeni, uyarilar);
    ayar_ = std::move(yeni);

    std::wstring dosya = ayar_.gunlukDosyasi.empty() ? util::ExeKlasoru() + L"\\calisma_gunlugu.csv"
                                                     : util::OrtamGenislet(ayar_.gunlukDosyasi);
    gunluk_.DosyaAyarla(dosya);
    // Notlar gunlugun yaninda durur (senkronize klasordeyse diger bilgisayarda da gorunur)
    notlar_.DosyaAyarla(dosya.substr(0, dosya.find_last_of(L"\\/") + 1) + L"calisma_notlari.txt");
    liste_.DosyaAyarla(dosya.substr(0, dosya.find_last_of(L"\\/") + 1));

    kitaplar_.KlasorAyarla(util::OrtamGenislet(ayar_.kitapKlasoru));
    // Acilista uyarma: senkronize surucu (Drive) henuz baglanmamis olabilir
    if (!ilk && !ayar_.kitapKlasoru.empty() && !kitaplar_.KlasorVar())
        uyarilar.push_back(L"Kitap klasörü bulunamadı: " + ayar_.kitapKlasoru);

    std::wstring kisayolUyari;
    KisayollariKaydet(kisayolUyari);
    if (!kisayolUyari.empty()) uyarilar.push_back(kisayolUyari);

    if (!uyarilar.empty()) {
        std::wstring m = L"Ayarlarda sorun var:";
        for (size_t i = 0; i < uyarilar.size() && i < 4; i++) m += L"\n• " + uyarilar[i];
        bildirim_.Goster(m, 10000);
    } else if (!ilk) {
        bildirim_.Goster(sessiz ? L"Ayarlar kaydedildi." : L"Ayarlar yeniden yüklendi.");
    }
    if (aktif_) TrayGuncelle();
    istatistik_.VeriYenile();
    guncelleme_.Etkin(ayar_.guncellemeKontrol);
    return uyarilar;
}

void Uygulama::KisayollariKaydet(std::wstring& uyari) {
    UnregisterHotKey(hwnd_, KISAYOL_BASLAT);
    UnregisterHotKey(hwnd_, KISAYOL_BITIR);
    UnregisterHotKey(hwnd_, KISAYOL_MOLA);
    UnregisterHotKey(hwnd_, KISAYOL_NOT);
    struct {
        int id;
        const std::wstring* tus;
    } liste[] = {{KISAYOL_BASLAT, &ayar_.baslatTusu},
                 {KISAYOL_BITIR, &ayar_.bitirTusu},
                 {KISAYOL_MOLA, &ayar_.molaTusu},
                 {KISAYOL_NOT, &ayar_.notTusu}};
    std::wstring sorunlu;
    for (auto& k : liste) {
        unsigned mod = 0, vk = 0;
        if (!KisayolCoz(*k.tus, mod, vk) || !RegisterHotKey(hwnd_, k.id, mod, vk))
            sorunlu += (sorunlu.empty() ? L"" : L", ") + *k.tus;
    }
    if (!sorunlu.empty()) uyari = L"Kısayol kullanılamıyor (başka bir program kullanıyor olabilir): " + sorunlu;
}

// Eski surumler "CalismaModu" adiyla kaydediyordu: ayni komutla yeni ada tasi
void Uygulama::EskiOtomatikBaslatmayiTasi() {
    HKEY k;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, RUN_ANAHTARI, 0, KEY_READ | KEY_SET_VALUE, &k) != ERROR_SUCCESS) return;
    DWORD tip = 0, boy = 0;
    if (RegQueryValueExW(k, ESKI_RUN_DEGERI, nullptr, &tip, nullptr, &boy) == ERROR_SUCCESS && tip == REG_SZ && boy > 0) {
        std::vector<BYTE> veri(boy);
        if (RegQueryValueExW(k, ESKI_RUN_DEGERI, nullptr, &tip, veri.data(), &boy) == ERROR_SUCCESS &&
            RegSetValueExW(k, RUN_DEGERI, 0, REG_SZ, veri.data(), boy) == ERROR_SUCCESS)
            RegDeleteValueW(k, ESKI_RUN_DEGERI);
    }
    RegCloseKey(k);
}

bool Uygulama::OtomatikBaslatmaAcik() const {
    HKEY k;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, RUN_ANAHTARI, 0, KEY_READ, &k) != ERROR_SUCCESS) return false;
    DWORD tip = 0, boy = 0;
    bool var = RegQueryValueExW(k, RUN_DEGERI, nullptr, &tip, nullptr, &boy) == ERROR_SUCCESS ||
               RegQueryValueExW(k, ESKI_RUN_DEGERI, nullptr, &tip, nullptr, &boy) == ERROR_SUCCESS;
    RegCloseKey(k);
    return var;
}

void Uygulama::OtomatikBaslatmaDegistir() {
    if (OtomatikBaslatmaAcik()) {
        RegDeleteKeyValueW(HKEY_CURRENT_USER, RUN_ANAHTARI, RUN_DEGERI);
        RegDeleteKeyValueW(HKEY_CURRENT_USER, RUN_ANAHTARI, ESKI_RUN_DEGERI);
        bildirim_.Goster(L"Windows açılınca artık başlamayacak.");
        return;
    }
    std::wstring komut = L"\"" + util::ExeYolu() + L"\"";
    if (ozelAyarYolu_) komut += L" --config \"" + ayarYolu_ + L"\"";
    RegSetKeyValueW(HKEY_CURRENT_USER, RUN_ANAHTARI, RUN_DEGERI, REG_SZ, komut.c_str(),
                    (DWORD)((komut.size() + 1) * sizeof(wchar_t)));
    bildirim_.Goster(L"Windows açılınca otomatik başlayacak.");
}
