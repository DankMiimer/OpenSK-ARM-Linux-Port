// A converted texture (osk/texture.h: header and data) as ETC2 instead of DXT. name: the game's, for the maps of skin.
#pragma once
#include <osk/types.h>

#include <string>
#include <vector>

void osk_etc2(std::vector<u8> &texture, const std::string &name);
