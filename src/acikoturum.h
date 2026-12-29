#pragma once
#include <string>
#include <vector>

#include "gunluk.h"

// Acik oturumun yedegi. Oturum gunluge ancak bitince yazilir ve gizlenen masaustu simgeleri o zaman geri gelir;
// elektrik kesilir ya da uygulama coker ise ikisi de olmaz. Bu yuzden durum, ayar dosyasinin yanindaki
// "<ayar dosyasi>.oturum" dosyasinda tutulur ve sonraki acilista tamamlanir. Duzgun kapanista dosya silinir.
struct AcikOturum {
    bool simgelerGizli = false;          // FocusMode gizledi, geri acilacak
    std::vector<OturumKaydi> kayitlar;   // gunluge henuz yazilmamis oturumlar
    bool Bos() const { return !simgelerGizli && kayitlar.empty(); }
};

std::wstring AcikOturumMetni(const AcikOturum& a);
AcikOturum AcikOturumCoz(const std::wstring& metin);   // yarim kalmis ya da bozuk satirlar atlanir
