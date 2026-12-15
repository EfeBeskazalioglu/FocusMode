// "Gunu duzenle" penceresi: bir gunun oturumlarini duzeltme, silme ve elle ekleme
// (bitirmeyi unutup acik kalan oturum, bilgisayarsiz calisilan saat vb.)
#include <algorithm>
#include <cmath>
#include <format>

#include "arayuz.h"
#include "imgui_stdlib.h"
#include "istatistik.h"

namespace {

constexpr float PI_ = 3.14159265f;

const char* AYLAR[] = {"Ocak", "Şubat", "Mart",  "Nisan",  "Mayıs",  "Haziran",
                       "Temmuz", "Ağustos", "Eylül", "Ekim", "Kasım", "Aralık"};
const char* GUNLER[] = {"Pazar", "Pazartesi", "Salı", "Çarşamba", "Perşembe", "Cuma", "Cumartesi"};

// Yazilan saat -> gun icindeki dakika; anlasilmazsa -1.
// "9" ve "09" -> 09:00, "930" -> 09:30, "1415" -> 14:15, "9:30" / "9.30" / "9,30" -> 09:30, "9:" -> 09:00
int SaatDakika(const std::string& yazi) {
    std::string s;
    for (char c : yazi)
        if (c != ' ') s += c;
    std::string saat, dakika;
    size_t ayrac = s.find_first_of(":.,");
    if (ayrac != std::string::npos) {
        saat = s.substr(0, ayrac);
        dakika = s.substr(ayrac + 1);
        if (dakika.empty()) dakika = "0";
        else if (dakika.size() != 2) return -1;   // "9:5" 9:05 mi 9:50 mi belli degil
    } else if (s.size() <= 2) {
        saat = s;
        dakika = "0";
    } else if (s.size() <= 4) {
        saat = s.substr(0, s.size() - 2);
        dakika = s.substr(s.size() - 2);
    } else {
        return -1;
    }
    if (saat.empty() || saat.size() > 2) return -1;
    for (char c : saat + dakika)
        if (c < '0' || c > '9') return -1;
    int sa = std::stoi(saat), dk = std::stoi(dakika);
    if (sa > 23 || dk > 59) return -1;
    return sa * 60 + dk;
}

std::wstring DakikaSaat(int dk) {
    dk = ((dk % 1440) + 1440) % 1440;
    return std::format(L"{:02}:{:02}", dk / 60, dk % 60);
}

}  // namespace

struct GunTaslagi {
    struct Satir {
        Kayit asil;        // yeni satirda bos
        bool yeni = false, silindi = false;
        std::string bas;   // HH:mm
        int dk = 0, pomo = 0;
        std::wstring ders;
    };
    std::wstring tarih;
    std::vector<Satir> satirlar;
    std::string hata;
    bool kayitHatasi = false;   // dosyaya yazilamadi / dosya degismis: yeniden yukleme onerilir
    bool listeAcikti = false;   // onceki karede ders listesi acikti (Esc onu kapatir, duzenleyiciyi degil)

    bool Degisti(const Satir& s) const {
        return s.yeni || s.silindi || s.bas != util::Daralt(s.asil.baslangic) || s.dk != s.asil.dk ||
               s.pomo != s.asil.pomo || s.ders != s.asil.ders;
    }
    bool Kirli() const {
        for (auto& s : satirlar)
            if (Degisti(s) && !(s.yeni && s.silindi)) return true;
        return false;
    }
};

void IstatistikPenceresi::GunDuzenleAc(const std::wstring& tarih, bool ac) {
    auto t = std::make_shared<GunTaslagi>();
    t->tarih = tarih;
    for (const Kayit& k : kayitlar_) {
        if (k.tarih != tarih) continue;
        GunTaslagi::Satir s;
        s.asil = k;
        s.bas = U8(k.baslangic);
        s.dk = k.dk;
        s.pomo = k.pomo;
        s.ders = k.ders;
        t->satirlar.push_back(std::move(s));
    }
    gun_ = t;
    if (ac) gunAcilacak_ = true;
}

void IstatistikPenceresi::GunDuzenle() {
    const char* ID = "Günü düzenle###gunDuzenle";
    if (gunAcilacak_) {
        ImGui::OpenPopup(ID);
        gunAcilacak_ = false;
    }
    if (!gun_) return;
    const Tema& T = gTema;
    const float o = olcek_;
    ImGuiIO& io = ImGui::GetIO();
    ImGui::SetNextWindowSize(ImVec2(std::min(io.DisplaySize.x - 40 * o, 560 * o), 0), ImGuiCond_Always);
    // Ustten sabit: satir eklenince pencere yerinden oynamasin
    ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x / 2, 70 * o), ImGuiCond_Always, ImVec2(0.5f, 0.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(18 * o, 16 * o));
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(8 * o, 4 * o));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 10 * o);
    ImGui::PushStyleColor(ImGuiCol_PopupBg, T.kart);
    ImGui::PushStyleColor(ImGuiCol_ModalWindowDimBg, ImVec4(0, 0, 0, T.koyu ? 0.55f : 0.30f));
    bool acik = ImGui::BeginPopupModal(ID, nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoMove |
                                                        ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoSavedSettings);
    ImGui::PopStyleColor(2);
    ImGui::PopStyleVar(3);
    if (!acik) {
        gun_.reset();
        return;
    }
    auto tut = gun_;   // tarih degisince gun_ yenilenir; bu karede eskisi yasasin
    GunTaslagi& g = *tut;
    SYSTEMTIME simdi = util::YerelSimdi();
    std::wstring bugun = util::TarihMetni(simdi);
    bool kapat = false;

    // ---------------- Baslik: < tarih >
    {
        SYSTEMTIME st{};
        util::TarihCoz(g.tarih, st);
        bool kirli = g.Kirli();
        ImGui::BeginDisabled(kirli);
        if (ImGui::ArrowButton("##onceki", ImGuiDir_Left)) GunDuzenleAc(util::TarihMetni(util::GunEkle(st, -1)), false);
        ImGui::EndDisabled();
        if (kirli && ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
            ImGui::SetTooltip("Önce kaydet ya da vazgeç");
        ImGui::SameLine();
        ImGui::BeginDisabled(kirli || g.tarih >= bugun);
        if (ImGui::ArrowButton("##sonraki", ImGuiDir_Right)) GunDuzenleAc(util::TarihMetni(util::GunEkle(st, 1)), false);
        ImGui::EndDisabled();
        ImGui::SameLine();
        ImGui::PushFont(baslik_);
        ImGui::AlignTextToFramePadding();
        std::string baslik = std::format("{} {} {} · {}", st.wDay, AYLAR[(st.wMonth + 11) % 12], st.wYear,
                                         GUNLER[st.wDayOfWeek % 7]);
        if (g.tarih == bugun) baslik += " (bugün)";
        Yazi(baslik);
        ImGui::PopFont();
    }
    auto tutT = gun_;   // GunDuzenleAc yeni taslak kurmus olabilir; bu kare boyunca yasasin
    GunTaslagi& t = *tutT;
    ImGui::Dummy(ImVec2(0, 2 * o));

    // ---------------- Oturumlar
    // Oneriler: ayarlardaki dersler, sonra gunlukte gecen digerleri (en son kullanilan once)
    std::vector<std::wstring> dersSecenek = dersler_;
    auto oneriEkle = [&](const std::wstring& d) {
        if (!d.empty() && std::find(dersSecenek.begin(), dersSecenek.end(), d) == dersSecenek.end())
            dersSecenek.push_back(d);
    };
    for (auto& s : t.satirlar) oneriEkle(s.asil.ders);
    for (auto it = kayitlar_.rbegin(); it != kayitlar_.rend(); ++it) oneriEkle(it->ders);

    bool listeAcik = false;
    ImGuiTableFlags tf = ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_SizingStretchProp;
    if (t.satirlar.empty()) {
        RenkliYazi(T.soluk, "Bu günde kayıtlı oturum yok.");
    } else {
        // Cok oturumlu gunlerde liste kaydirilir, pencere ekrandan tasmaz
        ImGui::SetNextWindowSizeConstraints(ImVec2(0, 0), ImVec2(FLT_MAX, std::max(120 * o, io.DisplaySize.y - 330 * o)));
        ImGui::BeginChild("##liste", ImVec2(0, 0), ImGuiChildFlags_AutoResizeY);
        if (ImGui::BeginTable("##oturumlar", 5, tf)) {
        ImGui::TableSetupColumn("Başlangıç", 0, 0.9f);
        ImGui::TableSetupColumn("Süre (dk)", 0, 1.0f);
        ImGui::TableSetupColumn("Pomodoro", 0, 0.9f);
        ImGui::TableSetupColumn("Ders", 0, 2.2f);
        ImGui::TableSetupColumn("##sil", ImGuiTableColumnFlags_WidthFixed, ImGui::GetFrameHeight());
        ImGui::PushFont(etiket_);
        ImGui::TableNextRow(ImGuiTableRowFlags_Headers);
        const char* basliklar[] = {"BAŞLANGIÇ", "SÜRE (DK)", "POMODORO", "DERS", ""};
        for (int i = 0; i < 5; i++) {
            ImGui::TableSetColumnIndex(i);
            RenkliYazi(T.silik, basliklar[i]);
        }
        ImGui::PopFont();
        for (int i = 0; i < (int)t.satirlar.size(); i++) {
            auto& s = t.satirlar[i];
            if (s.yeni && s.silindi) continue;
            ImGui::PushID(i);
            ImGui::TableNextRow();
            ImGui::BeginDisabled(s.silindi);
            ImGui::TableSetColumnIndex(0);
            ImGui::SetNextItemWidth(-FLT_MIN);
            ImGui::InputTextWithHint("##bas", "SS:DD", &s.bas, ImGuiInputTextFlags_CharsNoBlank);
            // Alandan cikinca anlasilan saati duzgun yaz: "9" -> "09:00"
            if (ImGui::IsItemDeactivatedAfterEdit()) {
                int v = SaatDakika(s.bas);
                if (v >= 0) s.bas = util::Daralt(DakikaSaat(v));
            }
            if (ImGui::IsItemHovered() && !ImGui::IsItemActive()) ImGui::SetTooltip("Örn. 9, 930, 14:15");
            ImGui::TableSetColumnIndex(1);
            ImGui::SetNextItemWidth(-FLT_MIN);
            if (ImGui::InputInt("##dk", &s.dk, 0, 0)) s.dk = std::clamp(s.dk, 0, 1440);
            ImGui::TableSetColumnIndex(2);
            ImGui::SetNextItemWidth(-FLT_MIN);
            if (ImGui::InputInt("##pomo", &s.pomo, 0, 0)) s.pomo = std::clamp(s.pomo, 0, 99);
            ImGui::TableSetColumnIndex(3);
            // Ders: istedigini yaz (bos = etiketsiz) ya da oktan sec
            {
                float okW = ImGui::GetFrameHeight();
                ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - okW);
                std::string ders = U8(s.ders);
                if (ImGui::InputTextWithHint("##ders", "Etiketsiz", &ders)) s.ders = util::Genislet(ders);
                ImVec2 alanMin = ImGui::GetItemRectMin();
                float alanW = ImGui::GetItemRectSize().x;
                ImGui::SameLine(0, 0);
                ImGui::SetNextWindowPos(ImVec2(alanMin.x, ImGui::GetItemRectMax().y));
                ImGui::SetNextWindowSizeConstraints(ImVec2(alanW + okW, 0), ImVec2(FLT_MAX, 300 * o));
                if (ImGui::BeginCombo("##dersListe", nullptr, ImGuiComboFlags_NoPreview)) {
                    listeAcik = true;
                    if (ImGui::Selectable("Etiketsiz", s.ders.empty())) s.ders.clear();
                    for (size_t j = 0; j < dersSecenek.size(); j++) {
                        ImGui::PushID((int)j);
                        if (ImGui::Selectable(U8(dersSecenek[j]).c_str(), s.ders == dersSecenek[j]))
                            s.ders = dersSecenek[j];
                        ImGui::PopID();
                    }
                    ImGui::EndCombo();
                }
            }
            ImGui::EndDisabled();
            ImGui::TableSetColumnIndex(4);
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0, 0, 0, 0));
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, Karistir(T.kart, s.silindi ? T.vurgu : T.domates, 0.18f));
            ImGui::PushStyleColor(ImGuiCol_Text, s.silindi ? T.vurgu : T.silik);
            if (ImGui::Button(s.silindi ? "##geri" : "×", ImVec2(ImGui::GetFrameHeight(), 0))) s.silindi = !s.silindi;
            ImGui::PopStyleColor(3);
            if (s.silindi) {   // geri al oku (fontta yok, elle ciz)
                ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
                ImVec2 m((a.x + b.x) / 2, (a.y + b.y) / 2);
                float yc = (b.y - a.y) * 0.24f;
                ImDrawList* dl = ImGui::GetWindowDrawList();
                ImU32 rk = Renk(T.vurgu);
                dl->PathArcTo(m, yc, PI_ * 1.15f, PI_ * 2.75f, 14);
                dl->PathStroke(rk, 0, 1.6f * o);
                ImVec2 uc(m.x + yc * cosf(PI_ * 1.15f), m.y + yc * sinf(PI_ * 1.15f));
                float k = yc * 0.65f;
                dl->AddTriangleFilled(ImVec2(uc.x - k, uc.y - k * 0.2f), ImVec2(uc.x + k * 0.5f, uc.y - k * 0.2f),
                                      ImVec2(uc.x - k * 0.25f, uc.y + k * 0.9f), rk);
            }
            if (ImGui::IsItemHovered()) ImGui::SetTooltip(s.silindi ? "Silmekten vazgeç" : "Oturumu sil");
            ImGui::PopID();
        }
        ImGui::EndTable();
        }
        if (yeniEklendi_) {
            ImGui::SetScrollHereY(1.0f);
            yeniEklendi_ = false;
        }
        ImGui::EndChild();
    }

    CanliDurum c = b_.canli ? b_.canli() : CanliDurum{};
    if (c.aktif && t.tarih == bugun) {
        ImGui::PushFont(etiket_);
        RenkliYazi(T.yesil, std::format("Açık oturum: {} · bitince burada görünür.", U8(util::SureMetni(c.calismaDk))));
        ImGui::PopFont();
    }

    if (SadeDugme("+ Oturum ekle")) {
        GunTaslagi::Satir s;
        s.yeni = true;
        s.dk = 60;
        for (auto it = kayitlar_.rbegin(); it != kayitlar_.rend(); ++it)   // son calisilan ders
            if (!it->ders.empty()) {
                s.ders = it->ders;
                break;
            }
        t.satirlar.push_back(s);
        yeniEklendi_ = true;
    }
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Bilgisayarsız çalıştığın bir süreyi ekle");

    // Gunun toplami (silinenler haric)
    int toplam = 0, toplamPomo = 0;
    for (auto& s : t.satirlar)
        if (!s.silindi) {
            toplam += s.dk;
            toplamPomo += s.pomo;
        }
    ImGui::SameLine();
    {
        std::string s = std::format("Toplam {} · {} pomodoro", U8(util::SureMetni(toplam)), toplamPomo);
        float w = ImGui::CalcTextSize(s.c_str()).x;
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x - w);
        ImGui::AlignTextToFramePadding();
        RenkliYazi(T.soluk, s);
    }

    bool yenidenYukle = false;
    if (!t.hata.empty()) {
        ImGui::PushTextWrapPos(0.0f);
        RenkliYazi(T.turuncu, t.hata);
        ImGui::PopTextWrapPos();
        if (t.kayitHatasi && SadeDugme("Yeniden yükle")) yenidenYukle = true;
        if (t.kayitHatasi && ImGui::IsItemHovered()) ImGui::SetTooltip("Günlüğü yeniden oku (bu penceredeki değişiklikler gider)");
    }
    ImGui::Dummy(ImVec2(0, 4 * o));

    // ---------------- Kaydet / Vazgec
    ImGui::PushStyleColor(ImGuiCol_Button, T.vurgu);
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, Karistir(T.vurgu, ImVec4(1, 1, 1, 1), 0.12f));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, Karistir(T.vurgu, ImVec4(0, 0, 0, 1), 0.12f));
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1, 1, 1, 1));
    bool kaydet = ImGui::Button("Kaydet");
    ImGui::PopStyleColor(4);
    ImGui::SameLine();
    // Esc: acik bir ders listesi varsa ImGui once onu kapatir; ayni basista duzenleyici kapanmasin
    bool ustte = !t.listeAcikti && !listeAcik;
    t.listeAcikti = listeAcik;
    if (SadeDugme("Vazgeç") || (ustte && ImGui::IsKeyPressed(ImGuiKey_Escape) && !ImGui::IsAnyItemActive()))
        kapat = true;

    if (kaydet) {
        std::vector<Kayit> silinen;
        std::vector<std::pair<Kayit, Kayit>> degisen;
        std::vector<OturumKaydi> eklenen;
        t.hata.clear();
        t.kayitHatasi = false;
        for (auto& s : t.satirlar) {
            s.ders = util::Kirp(s.ders);
            if (!t.Degisti(s) || (s.yeni && s.silindi)) continue;
            if (s.silindi) {
                silinen.push_back(s.asil);
                continue;
            }
            int bas = SaatDakika(s.bas);
            if (bas < 0) {
                t.hata = "Başlangıç saati anlaşılamadı: \"" + s.bas + "\". Örn. 9, 930 ya da 14:15 yaz.";
                break;
            }
            if (s.yeni) {
                OturumKaydi k;
                k.tarih = t.tarih;
                k.baslangic = DakikaSaat(bas);
                k.bitis = DakikaSaat(bas + s.dk);
                k.dk = s.dk;
                k.pomodoro = s.pomo;
                k.ders = s.ders;
                eklenen.push_back(k);
            } else {
                Kayit yeni = s.asil;
                yeni.baslangic = DakikaSaat(bas);
                // Baslangic ya da sure degistiyse bitis de ona gore (araya giren mola dahil)
                if (s.bas != U8(s.asil.baslangic) || s.dk != s.asil.dk) yeni.bitis = DakikaSaat(bas + s.dk + s.asil.mola);
                yeni.dk = s.dk;
                yeni.pomo = s.pomo;
                yeni.ders = s.ders;
                degisen.push_back({s.asil, yeni});
            }
        }
        if (t.hata.empty() && (silinen.size() + degisen.size() + eklenen.size()) == 0) {
            kapat = true;
        } else if (t.hata.empty()) {
            std::wstring hata;
            if (b_.kayitDuzenle && b_.kayitDuzenle(silinen, degisen, eklenen, hata)) {
                VeriYenile();
                kapat = true;
            } else {
                t.hata = U8(hata.empty() ? L"Kaydedilemedi." : hata);
                t.kayitHatasi = true;
            }
        }
    }

    if (yenidenYukle) {
        VeriYenile();
        GunDuzenleAc(t.tarih, false);
    }
    if (kapat) {
        ImGui::CloseCurrentPopup();
        gun_.reset();
    }
    ImGui::EndPopup();
}
