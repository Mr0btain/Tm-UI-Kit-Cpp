#include "tmui/Assets.hpp"

namespace tmui {

const std::string& assetsDir()
{
    static const std::string dir = TMUI_ASSETS_DIR;
    return dir;
}

} // namespace tmui
