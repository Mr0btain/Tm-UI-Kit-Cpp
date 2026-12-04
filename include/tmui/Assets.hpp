#pragma once

#include <string>

namespace tmui {

/**
 * Where the kit's fonts, icons, textures and stylesheets are: fonts/, icons/, textures/ and rcss/ under it.
 * The source tree's assets folder for now; Phase 2 embeds them in the library
 */
const std::string& assetsDir();

} // namespace tmui
