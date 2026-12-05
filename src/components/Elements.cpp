#include "Elements.hpp"

namespace tmui::detail {

void registerButtons();
void registerContainers();
void registerData();
void registerNavigation();
void registerFeedback();
void registerFiles();
void registerInputs();
void registerSelection();
void registerSnackbars();

void registerElements()
{
    registerButtons();
    registerContainers();
    registerData();
    registerNavigation();
    registerFeedback();
    registerFiles();
    registerInputs();
    registerSelection();
    registerSnackbars();
}

} // namespace tmui::detail
