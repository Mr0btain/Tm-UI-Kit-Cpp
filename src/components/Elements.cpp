#include "Elements.hpp"

namespace tmui::detail {

void registerButtons();
void registerFeedback();
void registerInputs();
void registerSelection();

void registerElements()
{
    registerButtons();
    registerFeedback();
    registerInputs();
    registerSelection();
}

} // namespace tmui::detail
