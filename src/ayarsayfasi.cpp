// Istatistik penceresinin icindeki Ayarlar sayfasi: INI'yi elle acmadan duzenlemek icin.
#include <windows.h>
#include <commdlg.h>
#include <shobjidl.h>

#include <algorithm>
#include <format>
#include <regex>

#include "arayuz.h"
#include "imgui_stdlib.h"
#include "istatistik.h"
#include "kitaplar.h"

namespace {

// Kisayolda secilebilen tuslar (KisayolCoz'un tanidiklari)
const std::vector<std::string>& Tuslar() {
    static std::vector<std::string> liste = [] {
        std::vector<std::string> l;
        for (int i = 1; i <= 24; i++) l.push_back("F" + std::to_string(i));
        for (char c = 'A'; c <= 'Z'; c++) l.push_back(std::string(1, c));
        for (char c = '0'; c <= '9'; c++) l.push_back(std::string(1, c));
        for (const char* s : {"Pause", "ScrollLock", "Insert", "Home", "End"}) l.push_back(s);
        return l;
    }();
    return liste;
}

struct KisayolTaslak {
    bool ctrl = false, alt = false, shift = false, win = false;
    int tus = -1;   // Tuslar() icinde; -1: taninmadi
};

KisayolTaslak KisayolAyir(const std::wstring& metin) {
    KisayolTaslak k;
    for (auto& parca : util::Bol(metin, L'+')) {
        std::wstring p = util::Kucuk(util::Kirp(parca));
        if (p == L"win") k.win = true;
        else if (p == L"ctrl" || p == L"control") k.ctrl = true;
        else if (p == L"alt") k.alt = true;
        else if (p == L"shift") k.shift = true;
        else {
            const auto& t = Tuslar();
            for (size_t i = 0; i < t.size(); i++)
                if (util::Esit(util::Genislet(t[i]), p)) k.tus = (int)i;
        }
    }
    return k;
}

std::wstring KisayolMetni(const KisayolTaslak& k) {
    std::wstring s;
    if (k.ctrl) s += L"Ctrl+";
    if (k.alt) s += L"Alt+";
    if (k.shift) s += L"Shift+";
    if (k.win) s += L"Win+";
    if (k.tus >= 0) s += util::Genislet(Tuslar()[k.tus]);
    return s;
}

struct UygulamaTaslak {
    std::string ad, exe, yol, baslik;
};
struct SiteTaslak {
    std::string ad, baslik;
};

std::string VirgulleBirlestir(const std::vector<std::wstring>& l) {
    std::string s;
    for (auto& x : l) s += (s.empty() ? "" : ", ") + U8(x);
    return s;
}

std::vector<std::wstring> VirgulleAyir(const std::string& s) {
    std::vector<std::wstring> l;
    for (auto& p : util::Bol(util::Genislet(s), L','))
        if (!util::Kirp(p).empty()) l.push_back(util::Kirp(p));
    return l;
}

std::wstring Temiz(const std::string& s) { return util::Kirp(util::Genislet(s)); }

// Windows'un klasor secme penceresi; vazgecilirse bos
std::wstring KlasorSec(HWND sahip, const wchar_t* baslik, const std::wstring& mevcut) {
    std::wstring sonuc;
    IFileOpenDialog* p = nullptr;
    if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&p)))) return sonuc;
    DWORD secenek = 0;
    p->GetOptions(&secenek);
    p->SetOptions(secenek | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST | FOS_NOCHANGEDIR);
    p->SetTitle(baslik);
    IShellItem* oge = nullptr;
    if (!mevcut.empty() && SUCCEEDED(SHCreateItemFromParsingName(mevcut.c_str(), nullptr, IID_PPV_ARGS(&oge)))) {
        p->SetFolder(oge);
        oge->Release();
        oge = nullptr;
    }
    if (SUCCEEDED(p->Show(sahip)) && SUCCEEDED(p->GetResult(&oge))) {
        PWSTR yol = nullptr;
        if (SUCCEEDED(oge->GetDisplayName(SIGDN_FILESYSPATH, &yol))) {
            sonuc = yol;
            CoTaskMemFree(yol);
        }
        oge->Release();
    }
    p->Release();
    return sonuc;
}

const char* MASAUSTU_MODLARI[] = {"claude", "mevcut", "sabit"};
const char* MASAUSTU_ACIKLAMA[] = {"Claude'un olduğu masaüstü", "Bulunduğun masaüstü", "Sabit masaüstü"};

}  // namespace

// Duzenlenen ayarlarin ImGui'ye uygun kopyasi (metinler UTF-8)
struct AyarTaslagi {
    Ayarlar temel;   // sayfada olmayan alanlar aynen korunur
    KisayolTaslak tuslar[4];
    int masaustuModu = 0, calismaMasaustu = 2, evMasaustu = 1;
    bool claudeAc = true, tarayiciAc = true, ikonlariGizle = true, steamKapat = true;
    std::string claudeAppId, tarayiciExe, tarayiciUrl, steamExe;
    int pomodoro[8] = {};
    std::vector<std::string> dersler;
    std::string yeniDers;
    std::string kitapKlasoru, kitapDurumu;   // durum: klasorde bulunanlar (alan degisince yenilenir)
    bool kitapHata = false;
    std::string gunlukDosyasi;
    int tekrarSuresiSn = 60, izinDk = 10;
    std::string tarayicilar;
    std::vector<std::string> haric;
    std::vector<UygulamaTaslak> uygulamalar;
    std::vector<SiteTaslak> siteler;
    int acilacakKural = -1;   // yeni eklenen uygulama kurali acik gelsin
    bool otomatik = false;
    bool guncellemeKontrol = true;
    // Son kaydetmenin sonucu
    std::vector<std::string> sonuc;
    bool sonucHata = false;
};

namespace {

// Yazilan klasorde hangi kitaplar okunuyor: kaydetmeden once dogru klasor mu gorulsun
void KitaplariBak(AyarTaslagi& t) {
    t.kitapDurumu.clear();
    t.kitapHata = false;
    std::wstring klasor = util::OrtamGenislet(Temiz(t.kitapKlasoru));
    if (klasor.empty()) return;
    Kitaplar k;
    k.KlasorAyarla(klasor);
    if (!k.KlasorVar()) {
        t.kitapDurumu = "Klasör bulunamadı";
        t.kitapHata = true;
        return;
    }
    for (const std::wstring& ad : k.Okunanlar()) t.kitapDurumu += (t.kitapDurumu.empty() ? "Okunuyor: " : ", ") + U8(ad);
    if (t.kitapDurumu.empty()) {
        t.kitapDurumu = "Bu klasörde \"durum: okunuyor\" yazan not yok";
        t.kitapHata = true;
    }
}

int* PomodoroAlani(Ayarlar& a, int i) {
    int* alanlar[] = {&a.molaOneriDk, &a.molaOneriTekrarDk, &a.molaDk,       &a.molaHatirlatmaDk,
                      &a.uzunMolaHer, &a.uzunMolaDk,        &a.pomodoroMinDk, &a.hareketsizSoruDk};
    return alanlar[i];
}

const char* POMODORO_ETIKET[] = {"Mola önerisi (dk)",  "Öneriyi tekrarla (dk)", "Kısa mola (dk)",
                                 "Mola hatırlatma (dk)", "Uzun mola her",         "Uzun mola (dk)",
                                 "Pomodoro en az (dk)",  "Hareketsizlik sorusu (dk)"};
const char* POMODORO_IPUCU[] = {
    "Kesintisiz bu kadar çalışınca mola önerilir. 0: kapalı.",
    "Öneriye uymazsan kaç dakikada bir tekrarlansın.",
    "Kısa molanın süresi; dolunca hatırlatılır.",
    "Mola uzayınca kaç dakikada bir hatırlatılsın.",
    "Kaç pomodoroda bir uzun mola verilsin. 0: hiç.",
    "Uzun molanın süresi.",
    "Bir çalışma parçasının pomodoro sayılması için en az süre.",
    "Bu kadar dakika dokunmazsan dönüşte bu süre çalışma sayılsın mı diye sorulur. 0: sorma.",
};

const char* KISAYOL_ETIKET[] = {"Çalışmaya başla", "Çalışmayı bitir", "Mola", "Hızlı not"};

}  // namespace

// ============================================================== Taslak <-> Ayarlar

void IstatistikPenceresi::TaslakYukle() {
    auto t = std::make_shared<AyarTaslagi>();
    Ayarlar a = b_.ayarlar ? b_.ayarlar() : Ayarlar{};
    t->temel = a;
    const std::wstring* tuslar[] = {&a.baslatTusu, &a.bitirTusu, &a.molaTusu, &a.notTusu};
    for (int i = 0; i < 4; i++) t->tuslar[i] = KisayolAyir(*tuslar[i]);
    t->masaustuModu = 0;
    for (int i = 0; i < 3; i++)
        if (util::Esit(a.masaustuModu, util::Genislet(MASAUSTU_MODLARI[i]))) t->masaustuModu = i;
    t->calismaMasaustu = a.calismaMasaustu;
    t->evMasaustu = a.evMasaustu;
    t->claudeAc = a.claudeAc;
    t->tarayiciAc = a.tarayiciAc;
    t->ikonlariGizle = a.ikonlariGizle;
    t->steamKapat = a.steamKapat;
    t->claudeAppId = U8(a.claudeAppId);
    t->tarayiciExe = U8(a.tarayiciExe);
    t->tarayiciUrl = U8(a.tarayiciUrl);
    t->steamExe = U8(a.steamExe);
    for (int i = 0; i < 8; i++) t->pomodoro[i] = *PomodoroAlani(a, i);
    for (auto& d : a.dersler) t->dersler.push_back(U8(d));
    t->kitapKlasoru = U8(a.kitapKlasoru);
    KitaplariBak(*t);
    t->gunlukDosyasi = U8(a.gunlukDosyasi);
    t->tekrarSuresiSn = a.tekrarSuresiSn;
    t->izinDk = a.izinDk;
    t->tarayicilar = VirgulleBirlestir(a.tarayicilar);
    for (auto& y : a.haricYollar) t->haric.push_back(U8(y));
    for (auto& k : a.uygulamalar)
        t->uygulamalar.push_back({U8(k.ad), VirgulleBirlestir(k.exeler), U8(k.yol), U8(k.baslikDesen)});
    for (auto& k : a.siteler) t->siteler.push_back({U8(k.ad), U8(k.baslikDesen)});
    t->otomatik = b_.otomatikAcik ? b_.otomatikAcik() : false;
    t->guncellemeKontrol = a.guncellemeKontrol;
    taslak_ = t;
}

void IstatistikPenceresi::AyarlariKaydet() {
    AyarTaslagi& t = *taslak_;
    std::vector<std::string> hatalar;

    // Kontroller: kaydetmeden once
    std::wstring tusMetni[4];
    for (int i = 0; i < 4; i++) {
        tusMetni[i] = KisayolMetni(t.tuslar[i]);
        unsigned mod = 0, vk = 0;
        if (t.tuslar[i].tus < 0 || !KisayolCoz(tusMetni[i], mod, vk))
            hatalar.push_back(std::format("{}: bir tuş seç.", KISAYOL_ETIKET[i]));
        for (int j = 0; j < i; j++)
            if (t.tuslar[j].tus >= 0 && util::Esit(tusMetni[i], tusMetni[j]))
                hatalar.push_back(std::format("{} ve {} aynı kısayolu kullanıyor.", KISAYOL_ETIKET[j], KISAYOL_ETIKET[i]));
    }
    auto regexDene = [&](const std::string& desen, const std::string& kural) {
        try {
            std::wregex r(util::Genislet(desen), std::regex_constants::ECMAScript | std::regex_constants::icase);
        } catch (const std::regex_error&) {
            hatalar.push_back("Geçersiz başlık regex'i: " + kural);
        }
    };
    for (auto& k : t.uygulamalar) {
        if (Temiz(k.ad).empty()) hatalar.push_back("Adı boş bir uygulama kuralı var.");
        if (!Temiz(k.baslik).empty()) regexDene(k.baslik, k.ad);
    }
    for (auto& k : t.siteler) {
        if (Temiz(k.ad).empty()) hatalar.push_back("Adı boş bir site kuralı var.");
        if (Temiz(k.baslik).empty())
            hatalar.push_back("Site kuralının başlık deseni boş: " + k.ad);
        else
            regexDene(k.baslik, k.ad);
    }
    if (!hatalar.empty()) {
        t.sonuc = hatalar;
        t.sonucHata = true;
        return;
    }

    Ayarlar a = t.temel;
    a.baslatTusu = tusMetni[0];
    a.bitirTusu = tusMetni[1];
    a.molaTusu = tusMetni[2];
    a.notTusu = tusMetni[3];
    a.masaustuModu = util::Genislet(MASAUSTU_MODLARI[t.masaustuModu]);
    a.calismaMasaustu = std::max(1, t.calismaMasaustu);
    a.evMasaustu = std::max(1, t.evMasaustu);
    a.claudeAc = t.claudeAc;
    a.tarayiciAc = t.tarayiciAc;
    a.ikonlariGizle = t.ikonlariGizle;
    a.steamKapat = t.steamKapat;
    a.claudeAppId = Temiz(t.claudeAppId);
    a.tarayiciExe = Temiz(t.tarayiciExe);
    a.tarayiciUrl = Temiz(t.tarayiciUrl);
    a.steamExe = Temiz(t.steamExe);
    for (int i = 0; i < 8; i++) *PomodoroAlani(a, i) = std::max(0, t.pomodoro[i]);
    a.dersler.clear();
    for (auto& d : t.dersler)
        if (!Temiz(d).empty()) a.dersler.push_back(Temiz(d));
    a.kitapKlasoru = Temiz(t.kitapKlasoru);
    a.gunlukDosyasi = Temiz(t.gunlukDosyasi);
    a.guncellemeKontrol = t.guncellemeKontrol;
    a.tekrarSuresiSn = std::max(0, t.tekrarSuresiSn);
    a.izinDk = std::max(0, t.izinDk);
    a.tarayicilar = VirgulleAyir(t.tarayicilar);
    a.haricYollar.clear();
    for (auto& y : t.haric)
        if (!Temiz(y).empty()) a.haricYollar.push_back(Temiz(y));
    a.uygulamalar.clear();
    for (auto& k : t.uygulamalar) {
        UygulamaKurali u;
        u.ad = Temiz(k.ad);
        u.exeler = VirgulleAyir(k.exe);
        u.yol = Temiz(k.yol);
        u.baslikDesen = Temiz(k.baslik);
        a.uygulamalar.push_back(std::move(u));
    }
    a.siteler.clear();
    for (auto& k : t.siteler) {
        SiteKurali s;
        s.ad = Temiz(k.ad);
        s.baslikDesen = Temiz(k.baslik);
        a.siteler.push_back(std::move(s));
    }

    std::vector<std::wstring> uyarilar = b_.ayarlariKaydet ? b_.ayarlariKaydet(a) : std::vector<std::wstring>{};
    bool otomatik = t.otomatik;
    if (b_.otomatikAcik && b_.otomatikAyarla && b_.otomatikAcik() != otomatik) b_.otomatikAyarla(otomatik);

    // Kaydedilen hali (dosyadan yeniden okunmus) goster
    TaslakYukle();
    AyarTaslagi& yeni = *taslak_;
    yeni.sonucHata = !uyarilar.empty();
    if (uyarilar.empty())
        yeni.sonuc.push_back("Kaydedildi.");
    else
        for (auto& u : uyarilar) yeni.sonuc.push_back(U8(u));
}

void IstatistikPenceresi::AyarlariAc() {
    Ac();
    if (!hwnd_) return;
    TaslakYukle();
    ayarSayfasi_ = true;
}

// ============================================================== Sayfa

void IstatistikPenceresi::AyarSayfasi() {
    if (!taslak_) TaslakYukle();
    AyarTaslagi& t = *taslak_;
    const Tema& T = gTema;
    const float o = olcek_;
    float genislik = ImGui::GetContentRegionAvail().x;

    // Baslik ve INI baglantisi
    ImGui::PushFont(orta_);
    Yazi("Ayarlar");
    ImGui::PopFont();
    {
        const char* bag = "INI dosyasını aç";
        float w = ImGui::CalcTextSize(bag).x;
        ImVec2 bmin = ImGui::GetItemRectMin(), bsize = ImGui::GetItemRectSize();
        ImGui::SameLine(ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x - w);
        ImGui::SetCursorScreenPos(ImVec2(ImGui::GetCursorScreenPos().x, bmin.y + (bsize.y - ImGui::GetTextLineHeight()) / 2));
        ImGui::PushStyleColor(ImGuiCol_TextLink, T.vurgu);
        if (ImGui::TextLink(bag) && b_.iniAc) b_.iniAc();
        ImGui::PopStyleColor();
        ImGui::SetCursorScreenPos(ImVec2(bmin.x, bmin.y + bsize.y + ImGui::GetStyle().ItemSpacing.y));
    }

    float altH = ImGui::GetFrameHeight() + ImGui::GetStyle().ItemSpacing.y;
    if (!t.sonuc.empty())
        altH += ImGui::GetTextLineHeightWithSpacing() * (float)std::min<size_t>(t.sonuc.size(), 4) + 2 * o +
                ImGui::GetStyle().ItemSpacing.y;
    ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0, 0, 0, 0));
    ImGui::BeginChild("##ayarKaydir", ImVec2(0, std::max(100 * o, ImGui::GetContentRegionAvail().y - altH)),
                      ImGuiChildFlags_None);
    ImGui::PopStyleColor();
    // Formda daha sik yerlesim
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(8 * o, 4 * o));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemInnerSpacing, ImVec2(5 * o, 4 * o));
    float w = ImGui::GetContentRegionAvail().x - 2 * o;
    float etiketW = std::min(190 * o, w * 0.42f);

    auto bolumBasla = [&](const char* id, const char* baslik, const char* aciklama) {
        KartBasla(id, w);
        ImGui::PushFont(baslik_);
        Yazi(baslik);
        ImGui::PopFont();
        if (aciklama) {
            ImGui::PushFont(etiket_);
            ImGui::PushTextWrapPos(0.0f);
            RenkliYazi(T.soluk, aciklama);
            ImGui::PopTextWrapPos();
            ImGui::PopFont();
        }
        ImGui::Dummy(ImVec2(0, 2 * o));
    };
    // Soldaki etiket, sagda genisligi doldurulacak alan
    auto etiket = [&](const char* yazi, const char* ipucu = nullptr) {
        float x0 = ImGui::GetCursorPosX();
        ImGui::AlignTextToFramePadding();
        Yazi(yazi);
        if (ipucu && ImGui::IsItemHovered()) ImGui::SetTooltip("%s", ipucu);
        ImGui::SameLine(x0 + etiketW);
        ImGui::SetNextItemWidth(-FLT_MIN);
    };
    auto ipucuSatiri = [&](const std::string& s, const ImVec4& renk) {
        ImGui::PushFont(etiket_);
        ImGui::PushTextWrapPos(0.0f);
        RenkliYazi(renk, s);
        ImGui::PopTextWrapPos();
        ImGui::PopFont();
    };
    auto sayiAlani = [&](const char* id, int& deger, int en = 0) {
        ImGui::SetNextItemWidth(130 * o);
        if (ImGui::InputInt(id, &deger, 1, 5)) deger = std::max(en, deger);
    };
    // Kucuk simge dugmesi (yukari/asagi/sil)
    auto simge = [&](const char* yazi, bool etkin, const char* ipucu) {
        ImGui::BeginDisabled(!etkin);
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(7 * o, ImGui::GetStyle().FramePadding.y));
        bool b = ImGui::Button(yazi);
        ImGui::PopStyleVar();
        ImGui::EndDisabled();
        if (ipucu && ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) ImGui::SetTooltip("%s", ipucu);
        return b;
    };
    float simgeW = ImGui::CalcTextSize("×").x + 14 * o;

    // ---------------- Kisayollar
    bolumBasla("##bKisayol", "Kısayollar", "Tuşu listeden seç; değiştiricileri işaretle.");
    for (int i = 0; i < 4; i++) {
        ImGui::PushID(i);
        KisayolTaslak& k = t.tuslar[i];
        float x0 = ImGui::GetCursorPosX();
        ImGui::AlignTextToFramePadding();
        Yazi(KISAYOL_ETIKET[i]);
        ImGui::SameLine(x0 + std::min(etiketW, 150 * o));
        ImGui::Checkbox("Ctrl", &k.ctrl);
        ImGui::SameLine();
        ImGui::Checkbox("Alt", &k.alt);
        ImGui::SameLine();
        ImGui::Checkbox("Shift", &k.shift);
        ImGui::SameLine();
        ImGui::Checkbox("Win", &k.win);
        ImGui::SameLine();
        ImGui::SetNextItemWidth(-FLT_MIN);
        const char* onizleme = k.tus >= 0 ? Tuslar()[k.tus].c_str() : "?";
        if (ImGui::BeginCombo("##tus", onizleme, ImGuiComboFlags_HeightLarge)) {
            for (int j = 0; j < (int)Tuslar().size(); j++) {
                bool secili = j == k.tus;
                if (ImGui::Selectable(Tuslar()[j].c_str(), secili)) k.tus = j;
                if (secili) ImGui::SetItemDefaultFocus();
            }
            ImGui::EndCombo();
        }
        if (k.win && k.tus >= 0 && Tuslar()[k.tus] == "F11")
            ipucuSatiri("Win+F11 Windows'ta Xbox modunu açıyor; başka bir tuş seç.", T.turuncu);
        else if (!k.ctrl && !k.alt && !k.shift && !k.win)
            ipucuSatiri("Değiştirici yok: bu tuş her yerde yakalanır.", T.turuncu);
        ImGui::PopID();
    }
    KartBitir();

    // ---------------- Dersler
    bolumBasla("##bDersler", "Dersler",
               "Çalışmaya başlarken seçilir; ilk 9 tanesi rakamla seçilebilir. Yeniden adlandırmak eski "
               "kayıtları değiştirmez.");
    {
        int tasi = -1, yon = 0, sil = -1;
        for (int i = 0; i < (int)t.dersler.size(); i++) {
            ImGui::PushID(i);
            float x0 = ImGui::GetCursorPosX();
            ImGui::AlignTextToFramePadding();
            RenkliYazi(T.silik, i < 9 ? std::to_string(i + 1) : std::string(" "));
            ImGui::SameLine(x0 + 20 * o);
            ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - 3 * (simgeW + ImGui::GetStyle().ItemSpacing.x));
            ImGui::InputText("##ad", &t.dersler[i]);
            ImGui::SameLine();
            if (simge("↑", i > 0, "Yukarı taşı")) tasi = i, yon = -1;
            ImGui::SameLine();
            if (simge("↓", i + 1 < (int)t.dersler.size(), "Aşağı taşı")) tasi = i, yon = 1;
            ImGui::SameLine();
            if (simge("×", true, "Sil")) sil = i;
            ImGui::PopID();
        }
        if (tasi >= 0) std::swap(t.dersler[tasi], t.dersler[tasi + yon]);
        if (sil >= 0) t.dersler.erase(t.dersler.begin() + sil);
        bool ekle = false;
        ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - ImGui::CalcTextSize("Ekle").x -
                                ImGui::GetStyle().FramePadding.x * 2 - ImGui::GetStyle().ItemSpacing.x);
        if (ImGui::InputTextWithHint("##yeniDers", "Yeni ders adı", &t.yeniDers, ImGuiInputTextFlags_EnterReturnsTrue))
            ekle = true;
        ImGui::SameLine();
        if (SadeDugme("Ekle")) ekle = true;
        if (ekle && !Temiz(t.yeniDers).empty()) {
            t.dersler.push_back(U8(Temiz(t.yeniDers)));
            t.yeniDers.clear();
        }
    }
    KartBitir();

    // ---------------- Kitaplar
    bolumBasla("##bKitaplar", "Kitaplar",
               "Kitap notlarının (.md) durduğu klasörü seçersen, başında \"durum: okunuyor\" yazan kitaplar çalışmaya "
               "başlarken derslerin altında çıkar. Notlara dokunulmaz. Okuma süresi çalışmadan ayrı sayılır.");
    {
        float gozatW = ImGui::CalcTextSize("Gözat…").x + ImGui::GetStyle().FramePadding.x * 2;
        float x0 = ImGui::GetCursorPosX();
        ImGui::AlignTextToFramePadding();
        Yazi("Kitap klasörü");
        ImGui::SameLine(x0 + etiketW);
        ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - gozatW - ImGui::GetStyle().ItemSpacing.x);
        ImGui::InputTextWithHint("##kitapKlasoru", "kapalı", &t.kitapKlasoru);
        if (ImGui::IsItemDeactivatedAfterEdit()) KitaplariBak(t);
        ImGui::SameLine();
        if (SadeDugme("Gözat…##kitap")) {
            std::wstring yeni = KlasorSec(hwnd_, L"Kitap notlarının klasörü", util::OrtamGenislet(Temiz(t.kitapKlasoru)));
            if (!yeni.empty()) {
                t.kitapKlasoru = U8(yeni);
                KitaplariBak(t);
            }
        }
        if (!t.kitapDurumu.empty()) ipucuSatiri(t.kitapDurumu.c_str(), t.kitapHata ? T.turuncu : T.yesil);
    }
    KartBitir();

    // ---------------- Pomodoro
    bolumBasla("##bPomodoro", "Pomodoro", "Etiketin üstüne gelince açıklaması görünür. 0 yazarsan o özellik kapanır.");
    for (int i = 0; i < 8; i++) {
        ImGui::PushID(i);
        float x0 = ImGui::GetCursorPosX();
        ImGui::AlignTextToFramePadding();
        Yazi(POMODORO_ETIKET[i]);
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", POMODORO_IPUCU[i]);
        ImGui::SameLine(x0 + etiketW);
        sayiAlani("##p", t.pomodoro[i], 0);
        ImGui::PopID();
    }
    KartBitir();

    // ---------------- Masaustu
    bolumBasla("##bMasaustu", "Masaüstü", "Çalışma başlayınca hangi sanal masaüstüne geçilsin.");
    etiket("Mod");
    if (ImGui::BeginCombo("##mod", MASAUSTU_ACIKLAMA[t.masaustuModu])) {
        for (int i = 0; i < 3; i++)
            if (ImGui::Selectable(MASAUSTU_ACIKLAMA[i], i == t.masaustuModu)) t.masaustuModu = i;
        ImGui::EndCombo();
    }
    if (t.masaustuModu == 2) {
        float x0 = ImGui::GetCursorPosX();
        ImGui::AlignTextToFramePadding();
        Yazi("Çalışma masaüstü");
        ImGui::SameLine(x0 + etiketW);
        sayiAlani("##calisma", t.calismaMasaustu, 1);
        x0 = ImGui::GetCursorPosX();
        ImGui::AlignTextToFramePadding();
        Yazi("Bitince dönülecek");
        ImGui::SameLine(x0 + etiketW);
        sayiAlani("##ev", t.evMasaustu, 1);
    }
    KartBitir();

    // ---------------- Uygulamalar
    bolumBasla("##bUygulama", "Çalışma başlarken", nullptr);
    ImGui::Checkbox("Claude'u aç", &t.claudeAc);
    if (t.claudeAc) {
        etiket("Claude AppID");
        ImGui::InputText("##appid", &t.claudeAppId);
    }
    ImGui::Checkbox("Tarayıcı penceresi aç", &t.tarayiciAc);
    if (t.tarayiciAc) {
        etiket("Tarayıcı exe");
        ImGui::InputText("##tarayiciExe", &t.tarayiciExe);
        etiket("Açılacak adres");
        ImGui::InputTextWithHint("##url", "boş: yeni sekme", &t.tarayiciUrl);
    }
    ImGui::Checkbox("Masaüstü ikonlarını gizle", &t.ikonlariGizle);
    ImGui::Checkbox("Steam'i kapat", &t.steamKapat);
    if (t.steamKapat) {
        etiket("Steam exe");
        ImGui::InputText("##steamExe", &t.steamExe);
    }
    KartBitir();

    // ---------------- Engelleme
    bolumBasla("##bEngelleme", "Engelleme",
               "Çalışırken eşleşen pencere küçültülür. Uyarıdan sonra kısa sürede tekrar açarsan bir süre izin "
               "verilir.");
    {
        float x0 = ImGui::GetCursorPosX();
        ImGui::AlignTextToFramePadding();
        Yazi("Tekrar açma süresi (sn)");
        ImGui::SameLine(x0 + etiketW);
        sayiAlani("##tekrar", t.tekrarSuresiSn, 0);
        x0 = ImGui::GetCursorPosX();
        ImGui::AlignTextToFramePadding();
        Yazi("İzin süresi (dk)");
        ImGui::SameLine(x0 + etiketW);
        sayiAlani("##izin", t.izinDk, 0);
    }
    etiket("Tarayıcılar", "Site kuralları bu exe'lerin pencere başlığına uygulanır (virgülle).");
    ImGui::InputText("##tarayicilar", &t.tarayicilar);

    // Haric yollar
    ImGui::Dummy(ImVec2(0, 4 * o));
    ImGui::PushFont(baslik_);
    Yazi("Hariç tutulan yollar");
    ImGui::PopFont();
    ipucuSatiri("Exe yolunda bu parça geçen programlar hiç engellenmez.", T.soluk);
    {
        int sil = -1;
        for (int i = 0; i < (int)t.haric.size(); i++) {
            ImGui::PushID(1000 + i);
            ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - simgeW - ImGui::GetStyle().ItemSpacing.x);
            ImGui::InputText("##yol", &t.haric[i]);
            ImGui::SameLine();
            if (simge("×", true, "Sil")) sil = i;
            ImGui::PopID();
        }
        if (sil >= 0) t.haric.erase(t.haric.begin() + sil);
        if (SadeDugme("+ Yol ekle")) t.haric.emplace_back();
    }

    // Uygulama kurallari
    ImGui::Dummy(ImVec2(0, 4 * o));
    ImGui::PushFont(baslik_);
    Yazi("Uygulama kuralları");
    ImGui::PopFont();
    ipucuSatiri("Exe adları (virgülle), exe yolunda geçen parça ve pencere başlığı regex'i. Doldurulan "
                "koşulların hepsi tutarsa engellenir.",
                T.soluk);
    {
        int sil = -1;
        for (int i = 0; i < (int)t.uygulamalar.size(); i++) {
            UygulamaTaslak& k = t.uygulamalar[i];
            ImGui::PushID(2000 + i);
            std::string baslik = (k.ad.empty() ? std::string("(adsız)") : k.ad) + "###kural";
            if (i == t.acilacakKural) {
                ImGui::SetNextItemOpen(true);
                t.acilacakKural = -1;
            }
            bool acik = ImGui::TreeNodeEx(baslik.c_str(), ImGuiTreeNodeFlags_SpanAvailWidth);
            ImGui::SameLine(ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x - simgeW);
            if (simge("×", true, "Kuralı sil")) sil = i;
            if (acik) {
                etiket("Ad");
                ImGui::InputText("##ad", &k.ad);
                etiket("Exe adları");
                ImGui::InputTextWithHint("##exe", "örn. steam.exe, game.exe", &k.exe);
                etiket("Yolda geçen");
                ImGui::InputTextWithHint("##yol", "örn. \\steamapps\\common\\", &k.yol);
                etiket("Başlık regex'i");
                ImGui::InputText("##baslik", &k.baslik);
                ImGui::TreePop();
            }
            ImGui::PopID();
        }
        if (sil >= 0) t.uygulamalar.erase(t.uygulamalar.begin() + sil);
        if (SadeDugme("+ Uygulama kuralı ekle")) {
            t.uygulamalar.push_back({"Yeni kural", "", "", ""});
            t.acilacakKural = (int)t.uygulamalar.size() - 1;
        }
    }

    // Site kurallari
    ImGui::Dummy(ImVec2(0, 4 * o));
    ImGui::PushFont(baslik_);
    Yazi("Site kuralları");
    ImGui::PopFont();
    ipucuSatiri("Tarayıcı sekme başlığında aranan regex (büyük/küçük harf duyarsız). Başlığında \"Claude\" "
                "geçen sekmeler hiç engellenmez.",
                T.soluk);
    {
        int sil = -1;
        float adW = std::min(150 * o, w * 0.3f);
        for (int i = 0; i < (int)t.siteler.size(); i++) {
            SiteTaslak& k = t.siteler[i];
            ImGui::PushID(3000 + i);
            ImGui::SetNextItemWidth(adW);
            ImGui::InputTextWithHint("##ad", "ad", &k.ad);
            ImGui::SameLine();
            ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - simgeW - ImGui::GetStyle().ItemSpacing.x);
            ImGui::InputTextWithHint("##baslik", "başlık regex'i, örn. \\breddit\\b", &k.baslik);
            ImGui::SameLine();
            if (simge("×", true, "Sil")) sil = i;
            ImGui::PopID();
        }
        if (sil >= 0) t.siteler.erase(t.siteler.begin() + sil);
        if (SadeDugme("+ Site kuralı ekle")) t.siteler.push_back({"", ""});
    }
    KartBitir();

    // ---------------- Gunluk ve baslangic
    bolumBasla("##bGunluk", "Genel",
               "Günlük dosyası boşsa exe'nin yanındaki calisma_gunlugu.csv kullanılır. Senkronize bir klasör "
               "verirsen birden fazla bilgisayarda aynı günlük kullanılır: her bilgisayar yanına kendi dosyasını "
               "yazar (calisma_gunlugu.<bilgisayar>.csv), istatistikler hepsini birlikte okur.");
    {
        float gozatW = ImGui::CalcTextSize("Gözat…").x + ImGui::GetStyle().FramePadding.x * 2;
        float x0 = ImGui::GetCursorPosX();
        ImGui::AlignTextToFramePadding();
        Yazi("Günlük dosyası");
        ImGui::SameLine(x0 + etiketW);
        ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - gozatW - ImGui::GetStyle().ItemSpacing.x);
        ImGui::InputTextWithHint("##gunluk", "exe'nin yanında", &t.gunlukDosyasi);
        ImGui::SameLine();
        if (SadeDugme("Gözat…")) {
            wchar_t dosya[MAX_PATH] = {};
            std::wstring mevcut = util::OrtamGenislet(Temiz(t.gunlukDosyasi));
            wcsncpy_s(dosya, mevcut.empty() ? L"calisma_gunlugu.csv" : mevcut.c_str(), _TRUNCATE);
            OPENFILENAMEW ofn{};
            ofn.lStructSize = sizeof(ofn);
            ofn.hwndOwner = hwnd_;
            ofn.lpstrFilter = L"CSV dosyası (*.csv)\0*.csv\0Tüm dosyalar\0*.*\0";
            ofn.lpstrFile = dosya;
            ofn.nMaxFile = MAX_PATH;
            ofn.lpstrDefExt = L"csv";
            ofn.lpstrTitle = L"Çalışma günlüğü";
            ofn.Flags = OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR | OFN_HIDEREADONLY;
            if (GetSaveFileNameW(&ofn)) t.gunlukDosyasi = U8(dosya);
        }
    }
    ImGui::Checkbox("Windows açılınca başlat", &t.otomatik);
    ImGui::Checkbox("Yeni sürümleri denetle", &t.guncellemeKontrol);
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("Günde bir GitHub'a bakılır; yeni sürüm varsa tray menüsünde \"Güncelle\" çıkar.");
    KartBitir();

    ImGui::PopStyleVar(2);
    ImGui::EndChild();

    // Son kaydetmenin sonucu
    if (!t.sonuc.empty()) {
        ImGui::Dummy(ImVec2(0, 2 * o));
        for (size_t i = 0; i < t.sonuc.size() && i < 4; i++)
            RenkliYazi(t.sonucHata ? T.turuncu : T.yesil, (t.sonucHata ? "• " : "") + t.sonuc[i]);
    }
    (void)genislik;
}

void IstatistikPenceresi::AyarAltSatir() {
    const Tema& T = gTema;
    ImGui::PushStyleColor(ImGuiCol_Button, T.vurgu);
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, Karistir(T.vurgu, ImVec4(1, 1, 1, 1), 0.12f));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, Karistir(T.vurgu, ImVec4(0, 0, 0, 1), 0.12f));
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1, 1, 1, 1));
    bool kaydet = ImGui::Button("Kaydet");
    ImGui::PopStyleColor(4);
    ImGui::SameLine();
    bool geri = SadeDugme("Vazgeç");
    if (kaydet && taslak_) AyarlariKaydet();
    if (geri) {
        ayarSayfasi_ = false;
        taslak_.reset();
        VeriYenile();
    }
}
