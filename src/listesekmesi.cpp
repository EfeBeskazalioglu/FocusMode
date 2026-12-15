// "Liste" sekmesi: bugunun maddeleri (isaretleme) ve listeyi duzenleme
#include <algorithm>
#include <format>
#include <set>

#include "arayuz.h"
#include "imgui_stdlib.h"
#include "istatistik.h"
#include "liste.h"

namespace {

const char* AYLAR[] = {"Ocak", "Şubat", "Mart",  "Nisan",  "Mayıs",  "Haziran",
                       "Temmuz", "Ağustos", "Eylül", "Ekim", "Kasım", "Aralık"};
const char* GUNLER[] = {"Pazar", "Pazartesi", "Salı", "Çarşamba", "Perşembe", "Cuma", "Cumartesi"};
const char* TURLER[] = {"Her gün", "Belirli günler", "Haftada bir", "Tek sefer"};

}  // namespace

struct ListeTaslagi {
    struct Satir {
        std::wstring id;
        std::string metin;
        int tur = 0;   // MaddeTuru
        int gunler = 0;
        std::wstring ders;
    };
    std::vector<Satir> satirlar;
    std::string hata;
    bool yeniEklendi = false;
    bool listeAcikti = false;
};

// Bugun / bu hafta calisilan dersler (gunluk + acik oturum): derse bagli maddeler bunlarla isaretlenir
static void CalisilanDersler(const std::vector<Kayit>& kayitlar, const CanliDurum& c, std::set<std::wstring>& bugun,
                             std::set<std::wstring>& hafta) {
    std::wstring b = util::TarihMetni(util::YerelSimdi()), pzt = util::BuHaftaninPazartesisi();
    for (const Kayit& k : kayitlar) {
        if (k.ders.empty() || k.dk <= 0 || k.tarih < pzt || k.tarih > b) continue;
        hafta.insert(k.ders);
        if (k.tarih == b) bugun.insert(k.ders);
    }
    if (c.aktif && !c.ders.empty() && c.calismaDk > 0) {
        bugun.insert(c.ders);
        hafta.insert(c.ders);
    }
}

void IstatistikPenceresi::ListeDuzenleAc() {
    if (!b_.liste) return;
    Liste& L = b_.liste();
    L.Yukle();
    std::set<std::wstring> bos;
    std::wstring bugun = util::TarihMetni(util::YerelSimdi()), pzt = util::BuHaftaninPazartesisi();
    auto t = std::make_shared<ListeTaslagi>();
    for (const Madde& m : L.Maddeler()) {
        // Onceki gunlerde tamamlanan tek seferlikler duzenlemede gorunmez; kaydedince dosyadan da kalkar
        if (m.tur == MaddeTuru::Tek) {
            MaddeDurumu d = L.Durum(m, bugun, pzt, bos, bos);
            if (d.yapildi && d.tarih < bugun) continue;
        }
        t->satirlar.push_back({m.id, U8(m.metin), (int)m.tur, m.gunler, m.ders});
    }
    listeTaslak_ = t;
}

void IstatistikPenceresi::ListeSekmesi() {
    const Tema& T = gTema;
    const float o = olcek_;
    float genislik = ImGui::GetContentRegionAvail().x;
    float altH = ImGui::GetFrameHeight() + ImGui::GetStyle().ItemSpacing.y;
    float kartH = std::max(150 * o, ImGui::GetContentRegionAvail().y - altH);

    KartBasla("##liste", genislik, kartH);
    if (!b_.liste) {
        KartBitir();
        return;
    }
    if (listeTaslak_) {
        ListeDuzenle();
        KartBitir();
        return;
    }
    Liste& L = b_.liste();

    SYSTEMTIME simdi = util::YerelSimdi();
    std::wstring bugun = util::TarihMetni(simdi), pzt = util::BuHaftaninPazartesisi();
    std::set<std::wstring> bugunDers, haftaDers;
    CalisilanDersler(kayitlar_, b_.canli ? b_.canli() : CanliDurum{}, bugunDers, haftaDers);

    // ---------------- Baslik: tarih + Duzenle
    {
        ImVec2 p = ImGui::GetCursorPos();
        ImGui::PushFont(baslik_);
        ImGui::AlignTextToFramePadding();
        Yazi(std::format("{} {} · {}", simdi.wDay, AYLAR[(simdi.wMonth + 11) % 12], GUNLER[simdi.wDayOfWeek % 7]));
        ImGui::PopFont();
        const char* yazi = "Düzenle";
        float w = ImGui::CalcTextSize(yazi).x + ImGui::GetStyle().FramePadding.x * 2;
        ImGui::SetCursorPos(ImVec2(p.x + ImGui::GetContentRegionAvail().x - w, p.y));
        if (SadeDugme(yazi)) ListeDuzenleAc();
    }
    if (!listeHata_.empty()) {
        ImGui::PushTextWrapPos(0.0f);
        RenkliYazi(T.turuncu, listeHata_);
        ImGui::PopTextWrapPos();
    }

    ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0, 0, 0, 0));
    ImGui::BeginChild("##maddeler", ImVec2(0, 0), ImGuiChildFlags_None);

    struct Gosterilen {
        const Madde* m;
        MaddeDurumu d;
    };
    std::vector<Gosterilen> gunluk, haftalik, tek;
    bool rutinVar = false;
    for (const Madde& m : L.Maddeler()) {
        if (m.tur != MaddeTuru::Tek) rutinVar = true;
        if (!Liste::BugunGorunur(m, simdi)) continue;
        MaddeDurumu d = L.Durum(m, bugun, pzt, bugunDers, haftaDers);
        if (m.tur == MaddeTuru::Tek) {
            if (d.yapildi && d.tarih < bugun) continue;   // onceki gunlerde bitenler
            tek.push_back({&m, d});
        } else if (m.tur == MaddeTuru::Haftalik) {
            haftalik.push_back({&m, d});
        } else {
            gunluk.push_back({&m, d});
        }
    }
    // Yapilanlar alta
    for (auto* v : {&gunluk, &haftalik, &tek})
        std::stable_sort(v->begin(), v->end(),
                         [](const Gosterilen& a, const Gosterilen& b) { return !a.d.Tamam() && b.d.Tamam(); });

    std::wstring isaretlenecek;
    bool yeniDurum = false;
    auto satir = [&](const Gosterilen& g) {
        const Madde& m = *g.m;
        const MaddeDurumu& d = g.d;
        bool tamam = d.Tamam();
        ImGui::PushID(U8(m.id).c_str());
        float w = ImGui::GetContentRegionAvail().x;
        float h = ImGui::GetFrameHeight() + 4 * o;
        ImVec2 p = ImGui::GetCursorScreenPos();
        bool tik = ImGui::InvisibleButton("##m", ImVec2(w, h));
        bool hover = ImGui::IsItemHovered();
        ImDrawList* dl = ImGui::GetWindowDrawList();
        if (hover) dl->AddRectFilled(p, ImVec2(p.x + w, p.y + h), Renk(Karistir(T.kart, T.vurgu, 0.08f)), 6 * o);

        float r = 7.5f * o;
        ImVec2 c(p.x + 8 * o + r, p.y + h / 2);
        if (tamam) {
            dl->AddCircleFilled(c, r, Renk(d.yapildi ? T.yesil : Karistir(T.yesil, T.kart, 0.35f)));
            ImVec2 tik3[] = {ImVec2(c.x - r * 0.45f, c.y + r * 0.02f), ImVec2(c.x - r * 0.1f, c.y + r * 0.36f),
                             ImVec2(c.x + r * 0.47f, c.y - r * 0.33f)};
            dl->AddPolyline(tik3, 3, IM_COL32(255, 255, 255, 255), 0, 1.8f * o);
        } else {
            dl->AddCircle(c, r, Renk(hover ? T.vurgu : T.silik), 0, 1.5f * o);
        }

        // Sagda: yapildigi saat ya da "derste calistin"
        std::string sag;
        if (d.yapildi) sag = U8(d.saat);
        else if (d.otomatik) sag = U8(m.ders) + (m.tur == MaddeTuru::Haftalik ? " · bu hafta" : " · çalıştın");
        float sagW = 0;
        if (!sag.empty()) {
            ImVec2 ts = etiket_->CalcTextSizeA(etiket_->FontSize, FLT_MAX, 0.0f, sag.c_str());
            sagW = ts.x + 12 * o;
            dl->AddText(etiket_, etiket_->FontSize, ImVec2(p.x + w - ts.x - 8 * o, p.y + (h - ts.y) / 2),
                        Renk(d.otomatik && !d.yapildi ? T.yesil : T.silik), sag.c_str());
        }

        float x = c.x + r + 10 * o;
        float maxX = p.x + w - sagW - 8 * o;
        std::string metin = U8(m.metin);
        ImFont* f = ImGui::GetFont();
        float fs = ImGui::GetFontSize();
        ImVec2 ts = f->CalcTextSizeA(fs, FLT_MAX, 0.0f, metin.c_str());
        float y = p.y + (h - ts.y) / 2;
        ImVec4 clip(x, p.y, maxX, p.y + h);
        dl->AddText(f, fs, ImVec2(x, y), Renk(tamam ? T.soluk : T.yazi), metin.c_str(), nullptr, 0.0f, &clip);
        float metinSon = std::min(x + ts.x, maxX);
        if (tamam) dl->AddLine(ImVec2(x, y + ts.y * 0.55f), ImVec2(metinSon, y + ts.y * 0.55f), Renk(T.soluk), 1.2f * o);
        // Derse bagliysa (ve henuz isaretlenmediyse) yaninda ders adi
        if (!m.ders.empty() && !tamam) {
            std::string ek = "· " + U8(m.ders);
            ImVec2 es = etiket_->CalcTextSizeA(etiket_->FontSize, FLT_MAX, 0.0f, ek.c_str());
            if (metinSon + 8 * o + es.x <= maxX)
                dl->AddText(etiket_, etiket_->FontSize, ImVec2(metinSon + 8 * o, p.y + (h - es.y) / 2), Renk(T.silik),
                            ek.c_str());
        }

        if (hover) {
            if (d.otomatik && !d.yapildi)
                ImGui::SetTooltip("%s", (std::string(m.tur == MaddeTuru::Haftalik ? "Bu hafta " : "Bugün ") +
                                         U8(m.ders) + " çalıştığın için işaretli")
                                            .c_str());
            else if (!m.ders.empty() && !tamam)
                ImGui::SetTooltip("%s", (U8(m.ders) + " çalışınca kendiliğinden işaretlenir").c_str());
        }
        if (tik && !(d.otomatik && !d.yapildi)) {
            isaretlenecek = m.id;
            yeniDurum = !d.yapildi;
        }
        ImGui::PopID();
    };
    auto bolum = [&](const char* ad, const std::vector<Gosterilen>& v) {
        ImGui::Dummy(ImVec2(0, 4 * o));
        ImGui::PushFont(etiket_);
        RenkliYazi(T.soluk, ad);
        ImGui::PopFont();
        for (const Gosterilen& g : v) satir(g);
    };

    if (!rutinVar) {
        ImGui::Dummy(ImVec2(0, 4 * o));
        ImGui::PushTextWrapPos(0.0f);
        RenkliYazi(T.soluk, "Her gün ya da düzenli yaptığın şeyleri (su içmek, kitap okumak, spor…) "
                            "Düzenle'den ekleyebilirsin. Her sabah liste temiz başlar.");
        ImGui::PopTextWrapPos();
    } else {
        if (!gunluk.empty()) bolum("BUGÜN", gunluk);
        if (!haftalik.empty()) bolum("BU HAFTA", haftalik);
        if (gunluk.empty() && haftalik.empty()) {
            ImGui::Dummy(ImVec2(0, 4 * o));
            RenkliYazi(T.soluk, "Bugün için düzenli bir madde yok.");
        }
    }

    bolum("YAPILACAKLAR", tek);
    {
        ImGui::Dummy(ImVec2(0, 2 * o));
        ImGui::SetNextItemWidth(-FLT_MIN);
        if (ImGui::InputTextWithHint("##yeniYapilacak", "Yeni yapılacak ekle (Enter)", &yeniYapilacak_,
                                     ImGuiInputTextFlags_EnterReturnsTrue)) {
            Madde m;
            m.tur = MaddeTuru::Tek;
            m.metin = util::Genislet(yeniYapilacak_);
            std::wstring hata;
            if (!util::Kirp(m.metin).empty()) {
                if (L.Ekle(m, hata)) {
                    yeniYapilacak_.clear();
                    listeHata_.clear();
                } else {
                    listeHata_ = U8(hata);
                }
            }
            ImGui::SetKeyboardFocusHere(-1);   // art arda yazilabilsin
        }
    }
    ImGui::EndChild();
    ImGui::PopStyleColor();

    if (!isaretlenecek.empty()) {
        if (L.Isaretle(isaretlenecek, yeniDurum)) listeHata_.clear();
        else listeHata_ = "İşaret kaydedilemedi. Günlük klasörüne yazılabiliyor mu?";
    }
    KartBitir();
}

void IstatistikPenceresi::ListeDuzenle() {
    const Tema& T = gTema;
    const float o = olcek_;
    auto tut = listeTaslak_;
    ListeTaslagi& t = *tut;

    ImGui::PushFont(baslik_);
    Yazi("Listeyi düzenle");
    ImGui::PopFont();
    ImGui::PushFont(etiket_);
    ImGui::PushTextWrapPos(0.0f);
    RenkliYazi(T.soluk, "Derse bağlanan madde, o gün (haftalıkta o hafta) o derste çalışınca kendiliğinden işaretlenir. "
                        "Tek seferlikler yapıldığı günden sonra listeden kalkar.");
    ImGui::PopTextWrapPos();
    ImGui::PopFont();
    ImGui::Dummy(ImVec2(0, 2 * o));

    // Ders onerileri: ayarlardaki dersler, sonra gunlukte gecenler (en son kullanilan once)
    std::vector<std::wstring> dersSecenek = dersler_;
    auto oneriEkle = [&](const std::wstring& d) {
        if (!d.empty() && std::find(dersSecenek.begin(), dersSecenek.end(), d) == dersSecenek.end())
            dersSecenek.push_back(d);
    };
    for (auto& s : t.satirlar) oneriEkle(s.ders);
    for (auto it = kayitlar_.rbegin(); it != kayitlar_.rend(); ++it) oneriEkle(it->ders);

    float altH = ImGui::GetFrameHeightWithSpacing() * 2 + 8 * o;
    if (!t.hata.empty()) altH += ImGui::GetTextLineHeightWithSpacing() * 2;
    ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0, 0, 0, 0));
    ImGui::BeginChild("##duzenListe", ImVec2(0, std::max(80 * o, ImGui::GetContentRegionAvail().y - altH)));

    bool listeAcik = false;
    int sil = -1, yukari = -1, asagi = -1;
    float btnW = ImGui::GetFrameHeight();
    float turW = 130 * o;
    float ara = ImGui::GetStyle().ItemSpacing.x;
    if (t.satirlar.empty()) RenkliYazi(T.soluk, "Liste boş. Aşağıdan madde ekle.");
    for (int i = 0; i < (int)t.satirlar.size(); i++) {
        auto& s = t.satirlar[i];
        ImGui::PushID(i);
        if (i > 0) {
            ImGui::Dummy(ImVec2(0, 2 * o));
            ImGui::Separator();
            ImGui::Dummy(ImVec2(0, 2 * o));
        }
        // Satir 1: madde, tur, sirala, sil
        ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - turW - btnW * 3 - ara * 4);
        ImGui::InputTextWithHint("##metin", "Madde (örn. Su iç)", &s.metin);
        ImGui::SameLine();
        ImGui::SetNextItemWidth(turW);
        if (ImGui::BeginCombo("##tur", TURLER[s.tur])) {
            listeAcik = true;
            for (int k = 0; k < 4; k++)
                if (ImGui::Selectable(TURLER[k], s.tur == k)) s.tur = k;
            ImGui::EndCombo();
        }
        ImGui::SameLine();
        ImGui::BeginDisabled(i == 0);
        if (ImGui::ArrowButton("##yukari", ImGuiDir_Up)) yukari = i;
        ImGui::EndDisabled();
        ImGui::SameLine();
        ImGui::BeginDisabled(i == (int)t.satirlar.size() - 1);
        if (ImGui::ArrowButton("##asagi", ImGuiDir_Down)) asagi = i;
        ImGui::EndDisabled();
        ImGui::SameLine();
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0, 0, 0, 0));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, Karistir(T.kart, T.domates, 0.18f));
        ImGui::PushStyleColor(ImGuiCol_Text, T.silik);
        if (ImGui::Button("×", ImVec2(btnW, 0))) sil = i;
        ImGui::PopStyleColor(3);
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Maddeyi sil");

        // Satir 2: gunler ve ders
        MaddeTuru tur = (MaddeTuru)s.tur;
        bool ikinci = false;
        if (tur == MaddeTuru::Gunler) {
            for (int g : {1, 2, 3, 4, 5, 6, 0}) {
                if (ikinci) ImGui::SameLine(0, 4 * o);
                ikinci = true;
                ImGui::PushID(g);
                std::string adS = U8(util::GunKisaAdi(g));
                bool secili = s.gunler & (1 << g);
                if (secili ? DoluDugme(adS.c_str(), T.vurgu) : SadeDugme(adS.c_str())) s.gunler ^= 1 << g;
                ImGui::PopID();
            }
        }
        if (tur != MaddeTuru::Tek) {
            if (ikinci) ImGui::SameLine(0, 14 * o);
            ImGui::AlignTextToFramePadding();
            RenkliYazi(T.soluk, "Ders:");
            ImGui::SameLine();
            ImGui::SetNextItemWidth(std::min(200 * o, ImGui::GetContentRegionAvail().x));
            std::string onizleme = s.ders.empty() ? "Bağlı değil" : U8(s.ders);
            if (ImGui::BeginCombo("##ders", onizleme.c_str())) {
                listeAcik = true;
                if (ImGui::Selectable("Bağlı değil", s.ders.empty())) s.ders.clear();
                for (size_t j = 0; j < dersSecenek.size(); j++) {
                    ImGui::PushID((int)j);
                    if (ImGui::Selectable(U8(dersSecenek[j]).c_str(), s.ders == dersSecenek[j])) s.ders = dersSecenek[j];
                    ImGui::PopID();
                }
                ImGui::EndCombo();
            }
            if (ImGui::IsItemHovered() && !listeAcik)
                ImGui::SetTooltip("İsteğe bağlı: bu derste çalışınca madde kendiliğinden işaretlenir");
        }
        ImGui::PopID();
    }
    if (t.yeniEklendi) {
        ImGui::SetScrollHereY(1.0f);
        t.yeniEklendi = false;
    }
    ImGui::EndChild();
    ImGui::PopStyleColor();

    if (sil >= 0) t.satirlar.erase(t.satirlar.begin() + sil);
    if (yukari > 0) std::swap(t.satirlar[yukari], t.satirlar[yukari - 1]);
    if (asagi >= 0 && asagi + 1 < (int)t.satirlar.size()) std::swap(t.satirlar[asagi], t.satirlar[asagi + 1]);

    if (SadeDugme("+ Madde ekle")) {
        t.satirlar.push_back({});
        t.yeniEklendi = true;
    }
    if (!t.hata.empty()) {
        ImGui::PushTextWrapPos(0.0f);
        RenkliYazi(T.turuncu, t.hata);
        ImGui::PopTextWrapPos();
    }
    ImGui::Dummy(ImVec2(0, 2 * o));
    bool kaydet = DoluDugme("Kaydet", T.vurgu);
    ImGui::SameLine();
    bool ustte = !t.listeAcikti && !listeAcik;
    t.listeAcikti = listeAcik;
    bool vazgec = SadeDugme("Vazgeç") || (ustte && ImGui::IsKeyPressed(ImGuiKey_Escape) && !ImGui::IsAnyItemActive());

    if (kaydet && b_.liste) {
        t.hata.clear();
        std::vector<Madde> yeni, idler;   // idler: cakisma kontrolu icin mevcut + yeni uretilen
        for (auto& s : t.satirlar)
            if (!s.id.empty()) idler.push_back(Madde{s.id});
        for (auto& s : t.satirlar) {
            Madde m;
            m.metin = util::Kirp(util::Genislet(s.metin));
            if (m.metin.empty()) continue;
            m.tur = (MaddeTuru)s.tur;
            m.gunler = m.tur == MaddeTuru::Gunler ? s.gunler : 0;
            m.ders = m.tur == MaddeTuru::Tek ? L"" : util::Kirp(s.ders);
            if (m.tur == MaddeTuru::Gunler && m.gunler == 0) {
                t.hata = "\"" + U8(m.metin) + "\" için en az bir gün seç.";
                break;
            }
            if (s.id.empty()) {
                m.id = Liste::YeniId(idler);
                idler.push_back(Madde{m.id});
            } else {
                m.id = s.id;
            }
            yeni.push_back(m);
        }
        if (t.hata.empty()) {
            std::wstring hata;
            if (b_.liste().Kaydet(yeni, hata)) {
                listeTaslak_.reset();
                listeHata_.clear();
            } else {
                ListeDuzenleAc();   // guncel haliyle yeniden kur
                listeTaslak_->hata = U8(hata);
            }
        }
    } else if (vazgec) {
        listeTaslak_.reset();
    }
}
