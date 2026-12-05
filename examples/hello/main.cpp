// The smallest app on the kit: a window with one screen, a field and a button that shows a snackbar
#include <tmui/tmui.hpp>

#include <SDL3/SDL_main.h>

TMUI_DECLARE_RESOURCES(hello)

int main(int, char**)
{
    tmui::Resources::mount("app", TMUI_RESOURCES(hello));
    auto app = tmui::App::create({.window = {.title = "Hello", .width = 480, .height = 360}, .appName = "Tm Hello"});
    if (!app)
        return 1;
    Rml::ElementDocument* screen = app->loadDocument("app://home.rml");
    if (!screen)
        return 1;

    tmui::TextField name(screen->GetElementById("name"));
    app->onAction("greet", [&](Rml::Element&) {
        const std::string who = name.value().empty() ? "there" : name.value();
        tmui::showSnackbar(app->context(), "Hello, " + who);
    });
    return app->run();
}
