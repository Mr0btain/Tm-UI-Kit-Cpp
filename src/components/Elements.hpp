#pragma once

// The kit's custom RmlUi elements. Internal

#include <string>
#include <string_view>

namespace tmui::detail {

/** Registers tm-button and the other kit elements with RmlUi's factory. tmui::initialise calls it */
void registerElements();

/** The src for an icon attribute: a kit icon name becomes tm://icons/<name>.svg, anything else stays as it is */
std::string iconSource(std::string_view icon);

} // namespace tmui::detail
