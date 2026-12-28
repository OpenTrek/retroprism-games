#pragma once
#include "visual/i18n.hpp"

// Texts of the development panel, in every language RetroPrism speaks.
namespace dw::texts {
enum Id {DevHeader,DevTitle,Federation,Dominion,Mission,Current,DevKeys,DevNote,Count};
inline constexpr retro::i18n::Entry<Id> dev[]={
    {DevHeader,15,430,{"RETROPRISM    /    DEVELOPMENT","RETROPRISM    /    DESARROLLO"}},
    {DevTitle,27,472,{"Go to a mission","Ir a una misión"}},
    {Federation,17,230,{"Federation","Federación"}},
    {Dominion,17,230,{"Dominion","Dominion"}},
    {Mission,16,150,{"Mission {}","Misión {}"}},
    {Current,13,66,{"current","actual"}},
    {DevKeys,14,472,{"↑ ↓ ← →  Select     Enter or click  Go     F4 / Esc  Close","↑ ↓ ← →  Elegir     Enter o clic  Ir     F4 / Esc  Cerrar"}},
    {DevNote,14,472,{"Empty fleet, 250000 credits and rank 5 captains.","Flota vacía, 250000 créditos y capitanes de rango 5."}}
};
static_assert(retro::i18n::complete(dev,Count),"Every text needs its own row, in enum order, in both languages");
}
