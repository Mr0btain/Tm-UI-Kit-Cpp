#include "Elements.hpp"

namespace tmui::detail {

void registerButtons();
void registerFeedback();

void registerElements()
{
    registerButtons();
    registerFeedback();
}

} // namespace tmui::detail
