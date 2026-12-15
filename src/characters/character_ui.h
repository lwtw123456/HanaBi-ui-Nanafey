#pragma once
#include "ui/ui_ctx.h"
namespace hanabi {
enum class CharacterUiPart { Chrome,WindowControl,Nav,Sidebar };
struct CharacterUiArgs {
    Rc box;
    float hover=0;
    int index=0;
};
}
