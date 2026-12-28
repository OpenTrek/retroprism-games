#include "dev-texts.hpp"
#include "visual/text-fit.hpp"

int main(){
    return retro::i18n::misfits(dw::texts::dev,[](dw::texts::Id){return "10";})!=0;
}
