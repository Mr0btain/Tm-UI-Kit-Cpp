#pragma once

#include <chrono>
#include <functional>
#include <string>
#include <vector>

struct SDL_Window;
union SDL_Event;

namespace Rml {
class Context;
class Element;
class ElementDocument;
} // namespace Rml

namespace tmui {
class Theme;
}

/**
 * Drives the spike with real SDL events (mouse, keyboard, text input, IME composition, touch) and checks what
 * happened: hover and press tints, clicks, keyboard focus and its ring, typing, IME, touch scrolling and tapping, and
 * theme switching through clicks. Runs on every CI target; a person still has to try a real input method and touch
 * screen, but everything from SDL's events onward is covered here
 */
class SelfTest {
public:
    SelfTest(SDL_Window* window, Rml::Context* context, Rml::ElementDocument* document, const tmui::Theme& theme,
        std::string screenshotDir);
    ~SelfTest();

    /**
     * Call at the start of every frame, before handling events. Runs the next step when it's due and returns a
     * screenshot path for this frame, or empty
     */
    std::string beforeFrame();

    bool done() const { return next_ >= steps_.size() && !running_; }
    /** Prints the results; returns how many checks failed */
    int report() const;

private:
    struct Step {
        std::string name;
        std::function<void()> act;
        double waitSeconds;
        std::function<std::string()> check; // empty string = passed, otherwise what went wrong
        std::string screenshot;
    };

    void addSteps();
    void push(const SDL_Event& event);
    void mouseMove(Rml::Element* element);
    void mouseButton(bool down);
    void key(int sdlKey);
    void text(const char* utf8);
    void editing(const char* utf8, int cursor);
    void finger(int type, float x, float y);
    float pixelDensity() const;

    SDL_Window* window_;
    Rml::Context* context_;
    Rml::ElementDocument* document_;
    const tmui::Theme& theme_;
    std::string screenshotDir_;

    std::vector<Step> steps_;
    size_t next_ = 0;
    bool running_ = false;
    std::chrono::steady_clock::time_point stepStart_;
    std::vector<std::pair<std::string, std::string>> results_;

    struct ClickCounter;
    ClickCounter* clicks_ = nullptr;
    float scrollBefore_ = 0;
};
