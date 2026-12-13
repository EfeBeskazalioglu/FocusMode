#pragma once
// Istatistik penceresi ve ayarlar sayfasinin paylastigi Dear ImGui yardimcilari
#include <string>

#include "imgui.h"
#include "util.h"

struct Tema {
    bool koyu = false;
    ImVec4 arka, kart, kenar, yazi, soluk, silik, vurgu, yesil, turuncu, domates, cubukArka;
};
extern Tema gTema;   // Windows'un acik/koyu temasina gore (istatistik.cpp)

inline ImVec4 Karistir(const ImVec4& a, const ImVec4& b, float t) {
    return ImVec4(a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t, a.w + (b.w - a.w) * t);
}

inline ImU32 Renk(const ImVec4& v, float alfa = -1.0f) {
    ImVec4 c = v;
    if (alfa >= 0.0f) c.w = alfa;
    return ImGui::ColorConvertFloat4ToU32(c);
}

inline std::string U8(const std::wstring& w) { return util::Daralt(w); }

inline void Yazi(const std::string& s) { ImGui::TextUnformatted(s.c_str()); }

inline void RenkliYazi(const ImVec4& renk, const std::string& s) { ImGui::TextColored(renk, "%s", s.c_str()); }
