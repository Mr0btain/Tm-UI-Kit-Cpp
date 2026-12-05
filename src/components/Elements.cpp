#include "Elements.hpp"

namespace tmui::detail {

void registerButtons();
void registerContainers();
void registerFeedback();
void registerInputs();
void registerSelection();
void registerSnackbars();

void registerElements()
{
    registerButtons();
    registerContainers();
    registerFeedback();
    registerInputs();
    registerSelection();
    registerSnackbars();
}

} // namespace tmui::detail
