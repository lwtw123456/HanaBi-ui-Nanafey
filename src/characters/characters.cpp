#include "characters/characters.h"
namespace hanabi {
const CharacterOpeningDef& CharacterOpening(){
    static const CharacterOpeningDef def=nanafey::OpeningInfo();
    return def;
}
}
