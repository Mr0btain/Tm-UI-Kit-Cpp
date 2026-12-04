#include "SelfTest.hpp"

#include <tmui/Theme.hpp>

#include <RmlUi/Core.h>

#include <SDL3/SDL.h>

#include <cmath>
#include <cstdio>

namespace {

// A missing element (a step before it failed) gives a point off the window, so the check fails instead of crashing
Rml::Vector2f centerOf(Rml::Element* element)
{
    if (!element)
        return {-100.f, -100.f};
    return element->GetAbsoluteOffset(Rml::BoxArea::Border) + element->GetBox().GetSize(Rml::BoxArea::Border) * 0.5f;
}

std::string fail(const char* format, double a = 0, double b = 0)
{
    char text[256];
    std::snprintf(text, sizeof(text), format, a, b);
    return text;
}

bool near(float value, float expected) { return std::fabs(value - expected) < 0.005f; }

} // namespace

struct SelfTest::ClickCounter : Rml::EventListener {
    int count = 0;
    void ProcessEvent(Rml::Event&) override { ++count; }
};

SelfTest::SelfTest(SDL_Window* window, Rml::Context* context, Rml::ElementDocument* document, const tmui::Theme& theme,
    std::string screenshotDir)
    : window_(window), context_(context), document_(document), theme_(theme), screenshotDir_(std::move(screenshotDir))
{
    clicks_ = new ClickCounter();
    document_->GetElementById("btn-save")->AddEventListener(Rml::EventId::Click, clicks_);
    addSteps();
}

SelfTest::~SelfTest()
{
    if (Rml::Element* save = document_->GetElementById("btn-save"))
        save->RemoveEventListener(Rml::EventId::Click, clicks_);
    delete clicks_;
}

float SelfTest::pixelDensity() const
{
    const float density = SDL_GetWindowPixelDensity(window_);
    return density > 0 ? density : 1.f;
}

void SelfTest::push(const SDL_Event& event)
{
    SDL_Event copy = event;
    SDL_PushEvent(&copy);
}

void SelfTest::mouseMove(Rml::Element* element)
{
    const Rml::Vector2f at = centerOf(element) / pixelDensity();
    SDL_Event event{};
    event.type = SDL_EVENT_MOUSE_MOTION;
    event.motion.windowID = SDL_GetWindowID(window_);
    event.motion.x = at.x;
    event.motion.y = at.y;
    push(event);
}

void SelfTest::mouseButton(bool down)
{
    SDL_Event event{};
    event.type = down ? SDL_EVENT_MOUSE_BUTTON_DOWN : SDL_EVENT_MOUSE_BUTTON_UP;
    event.button.windowID = SDL_GetWindowID(window_);
    event.button.button = SDL_BUTTON_LEFT;
    event.button.down = down;
    event.button.clicks = 1;
    push(event);
}

void SelfTest::key(int sdlKey)
{
    for (bool down : {true, false}) {
        SDL_Event event{};
        event.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
        event.key.windowID = SDL_GetWindowID(window_);
        event.key.key = SDL_Keycode(sdlKey);
        event.key.down = down;
        push(event);
    }
}

void SelfTest::text(const char* utf8)
{
    SDL_Event event{};
    event.type = SDL_EVENT_TEXT_INPUT;
    event.text.windowID = SDL_GetWindowID(window_);
    event.text.text = utf8; // string literals only, they outlive the event
    push(event);
}

void SelfTest::editing(const char* utf8, int cursor)
{
    SDL_Event event{};
    event.type = SDL_EVENT_TEXT_EDITING;
    event.edit.windowID = SDL_GetWindowID(window_);
    event.edit.text = utf8;
    event.edit.start = cursor;
    event.edit.length = 0;
    push(event);
}

void SelfTest::finger(int type, float x, float y)
{
    const Rml::Vector2i size = context_->GetDimensions();
    SDL_Event event{};
    event.type = SDL_EventType(type);
    event.tfinger.touchID = 1;
    event.tfinger.fingerID = 1;
    event.tfinger.windowID = SDL_GetWindowID(window_);
    event.tfinger.x = x / float(size.x);
    event.tfinger.y = y / float(size.y);
    event.tfinger.pressure = 1.f;
    push(event);
}

void SelfTest::addSteps()
{
    auto byId = [this](const char* id) { return document_->GetElementById(id); };
    auto save = [byId] { return byId("btn-save"); };
    auto tintOf = [](Rml::Element* element) { return element->GetChild(0)->GetComputedValues().opacity(); };
    auto input = [byId] { return byId("ime"); };
    auto inputValue = [input] { return input()->GetAttribute<Rml::String>("value", ""); };
    auto actionButton = [this](const char* action) {
        Rml::ElementList found;
        document_->QuerySelectorAll(found, std::string("[data-action=") + action + "]");
        return found.empty() ? nullptr : found.front();
    };

    steps_.push_back({"layout settles", [] {}, 0.3, [] { return std::string(); }, ""});

    steps_.push_back({"hover tints a button 6%",
        [=] {
            save()->ScrollIntoView(false);
        },
        0.2, [] { return std::string(); }, ""});

    steps_.push_back({"hover tints a button 6%", [=, this] { mouseMove(save()); }, 0.4,
        [=] {
            if (!save()->IsPseudoClassSet("hover"))
                return std::string("the button isn't :hover");
            const float tint = tintOf(save());
            return near(tint, 0.06f) ? std::string() : fail("tint opacity is %.3f, expected 0.06", tint);
        },
        "hover.png"});

    steps_.push_back({"pressing tints it 12%", [=, this] { mouseButton(true); }, 0.4,
        [=] {
            if (!save()->IsPseudoClassSet("active"))
                return std::string("the button isn't :active");
            const float tint = tintOf(save());
            return near(tint, 0.12f) ? std::string() : fail("tint opacity is %.3f, expected 0.12", tint);
        },
        "pressed.png"});

    steps_.push_back({"releasing clicks it once", [=, this] { mouseButton(false); }, 0.2,
        [this] { return clicks_->count == 1 ? std::string() : fail("%g clicks, expected 1", clicks_->count); }, ""});

    steps_.push_back({"clicking focuses without the ring", [] {}, 0.0,
        [=, this] {
            if (context_->GetFocusElement() != save())
                return std::string("the clicked button isn't focused");
            return save()->IsPseudoClassSet("focus-visible") ? std::string("the ring shows after a click") : std::string();
        },
        ""});

    steps_.push_back({"Tab moves focus and shows the accent ring",
        [=, this] {
            key(SDLK_TAB);
        },
        0.3,
        [=, this] {
            Rml::Element* focused = context_->GetFocusElement();
            if (!focused || focused == save() || focused == document_)
                return std::string("focus didn't move to the next control");
            if (!focused->IsPseudoClassSet("focus-visible"))
                return std::string("the focused control has no :focus-visible");
            const Rml::Property* shadow = focused->GetProperty("box-shadow");
            if (!shadow || shadow->ToString().find("inset") == std::string::npos)
                return std::string("the focus ring isn't drawn");
            const float width = focused->GetBox().GetSize(Rml::BoxArea::Border).x;
            focused->SetPseudoClass("focus-visible", false);
            focused->GetOwnerDocument()->UpdateDocument();
            const float without = focused->GetBox().GetSize(Rml::BoxArea::Border).x;
            focused->SetPseudoClass("focus-visible", true);
            return width == without ? std::string() : fail("the ring changes the width from %.0f to %.0f px", without, width);
        },
        "focus.png"});

    steps_.push_back({"clicking a text field and typing enters text",
        [=, this] {
            input()->ScrollIntoView(false);
        },
        0.2, [] { return std::string(); }, ""});

    steps_.push_back({"clicking a text field and typing enters text",
        [=, this] {
            mouseMove(input());
            mouseButton(true);
            mouseButton(false);
            text("Tm ");
        },
        0.3,
        [=] { return inputValue() == "Tm " ? std::string() : "the field has '" + inputValue() + "'"; }, ""});

    steps_.push_back({"IME composition shows in the field",
        [=, this] {
            editing("ni hao", 6);
        },
        0.3,
        [=] { return inputValue() == "Tm ni hao" ? std::string() : "the field has '" + inputValue() + "'"; },
        "ime-composing.png"});

    steps_.push_back({"IME commit replaces the composition",
        [=, this] {
            editing("", 0);
            text("\xe4\xbd\xa0\xe5\xa5\xbd"); // 你好
        },
        0.3,
        [=] {
            return inputValue() == "Tm \xe4\xbd\xa0\xe5\xa5\xbd" ? std::string() : "the field has '" + inputValue() + "'";
        },
        "ime-committed.png"});

    auto status = [byId] { return byId("overlay-status")->GetInnerRML(); };
    // The open overlay on top, or the spike's document when there's none
    auto top = [this] {
        for (int i = context_->GetNumDocuments() - 1; i >= 0; --i) {
            Rml::ElementDocument* d = context_->GetDocument(i);
            if (d->IsClassSet("tm-overlay") && d->IsVisible())
                return d;
        }
        return document_;
    };

    steps_.push_back({"a click opens the menu under its button",
        [=, this] {
            byId("btn-menu")->ScrollIntoView(false);
        },
        0.2, [] { return std::string(); }, ""});

    steps_.push_back({"a click opens the menu under its button",
        [=, this] {
            mouseMove(byId("btn-menu"));
            mouseButton(true);
            mouseButton(false);
        },
        0.3,
        [=, this] {
            Rml::ElementDocument* menu = top();
            if (!menu->IsClassSet("tm-menu-layer"))
                return std::string("no menu opened");
            Rml::Element* panel = menu->QuerySelector(".tm-menu");
            if (!panel)
                return std::string("the menu has no panel");
            const float panelTop = panel->GetAbsoluteOffset(Rml::BoxArea::Border).y;
            Rml::Element* anchor = byId("btn-menu");
            const float anchorBottom = anchor->GetAbsoluteOffset(Rml::BoxArea::Border).y + anchor->GetBox().GetSize(Rml::BoxArea::Border).y;
            const float anchorTop = anchor->GetAbsoluteOffset(Rml::BoxArea::Border).y;
            return panelTop >= anchorBottom || panelTop < anchorTop ? std::string() : std::string("the menu covers its button");
        },
        "menu-open.png"});

    steps_.push_back({"a click on an item picks it and closes the menu",
        [=, this] {
            mouseMove(top()->GetElementById("tm-menu-item-0"));
            mouseButton(true);
            mouseButton(false);
        },
        0.3,
        [=, this] {
            if (top()->IsClassSet("tm-menu-layer"))
                return std::string("the menu is still open");
            return status() == "Picked: Assign to bay 2" ? std::string() : "the status says '" + status() + "'";
        },
        ""});

    steps_.push_back({"keyboard: Enter opens the confirm dialog, Tab stays inside, Escape closes",
        [=, this] {
            byId("btn-confirm")->Focus(true);
            key(SDLK_RETURN);
        },
        0.3,
        [=, this] {
            Rml::ElementDocument* dialog = top();
            if (!dialog->IsClassSet("tm-dialog-layer"))
                return std::string("no dialog opened");
            return std::string();
        },
        "dialog-open.png"});

    steps_.push_back({"keyboard: Enter opens the confirm dialog, Tab stays inside, Escape closes",
        [=, this] {
            key(SDLK_TAB);
            key(SDLK_TAB);
            key(SDLK_TAB);
        },
        0.3,
        [=, this] {
            Rml::Element* focused = context_->GetFocusElement();
            if (!focused || focused->GetOwnerDocument() != top())
                return std::string("focus left the dialog");
            return focused->IsPseudoClassSet("focus-visible") ? std::string() : std::string("no focus ring in the dialog");
        },
        "dialog-focus.png"});

    steps_.push_back({"keyboard: Enter opens the confirm dialog, Tab stays inside, Escape closes",
        [=, this] { key(SDLK_ESCAPE); },
        0.3,
        [=, this] {
            if (top()->IsClassSet("tm-dialog-layer"))
                return std::string("Escape didn't close it");
            Rml::Element* focused = context_->GetFocusElement();
            if (focused != byId("btn-confirm"))
                return std::string("focus didn't go back to the button");
            return focused->IsPseudoClassSet("focus-visible") ? std::string() : std::string("the ring didn't come back");
        },
        ""});

    steps_.push_back({"touch: tap opens the form dialog, tap Rename confirms",
        [=, this] {
            const Rml::Vector2f at = centerOf(byId("btn-dialog"));
            finger(SDL_EVENT_FINGER_DOWN, at.x, at.y);
            finger(SDL_EVENT_FINGER_UP, at.x, at.y);
        },
        0.3,
        [=, this] {
            return top()->IsClassSet("tm-dialog-layer") ? std::string() : std::string("no dialog opened");
        },
        "dialog-form.png"});

    steps_.push_back({"touch: tap opens the form dialog, tap Rename confirms",
        [=, this] {
            Rml::Element* actions = top()->QuerySelector(".tm-dialog-actions");
            Rml::Element* rename = actions ? actions->GetChild(1) : nullptr;
            const Rml::Vector2f at = centerOf(rename);
            finger(SDL_EVENT_FINGER_DOWN, at.x, at.y);
            finger(SDL_EVENT_FINGER_UP, at.x, at.y);
        },
        0.3,
        [=, this] {
            if (top()->IsClassSet("tm-dialog-layer"))
                return std::string("the dialog is still open");
            return status() == "Renamed to Brake pads and rotors" ? std::string() : "the status says '" + status() + "'";
        },
        ""});

    steps_.push_back({"touch drag scrolls the list",
        [=, this] {
            Rml::Element* scroller = byId("scroller");
            scroller->SetScrollTop(0);
            scrollBefore_ = 0;
            const Rml::Vector2f start = centerOf(scroller) + Rml::Vector2f(0, scroller->GetClientHeight() * 0.25f);
            const float distance = scroller->GetClientHeight() * 0.4f;
            finger(SDL_EVENT_FINGER_DOWN, start.x, start.y);
            for (int i = 1; i <= 10; ++i)
                finger(SDL_EVENT_FINGER_MOTION, start.x, start.y - distance * float(i) / 10.f);
            finger(SDL_EVENT_FINGER_UP, start.x, start.y - distance);
        },
        0.6,
        [=, this] {
            const float scrolled = byId("scroller")->GetScrollTop() - scrollBefore_;
            return scrolled > 100.f ? std::string() : fail("scrolled %.0f px, expected over 100", scrolled);
        },
        "touch-scrolled.png"});

    steps_.push_back({"touch tap picks a palette",
        [=, this] {
            Rml::Element* copper = actionButton("palette:copper");
            const Rml::Vector2f at = centerOf(copper);
            finger(SDL_EVENT_FINGER_DOWN, at.x, at.y);
            finger(SDL_EVENT_FINGER_UP, at.x, at.y);
        },
        0.4,
        [this] { return theme_.palette().id == "copper" ? std::string() : "the palette is " + theme_.palette().id; }, ""});

    steps_.push_back({"mouse click switches to light mode and restyles the page",
        [=, this] {
            Rml::Element* light = actionButton("mode:light");
            mouseMove(light);
            mouseButton(true);
            mouseButton(false);
        },
        0.4,
        [this] {
            if (theme_.settings().dark)
                return std::string("still dark");
            const tmui::Color expected = tmui::Palettes::byId("copper").light.background;
            const Rml::Colourb actual = document_->GetComputedValues().background_color();
            return actual == Rml::Colourb(expected.r, expected.g, expected.b, expected.a)
                       ? std::string()
                       : std::string("the page background isn't Copper's light background");
        },
        "copper-light.png"});
}

std::string SelfTest::beforeFrame()
{
    const auto now = std::chrono::steady_clock::now();
    std::string screenshot;

    if (running_) {
        const Step& step = steps_[next_ - 1];
        if (std::chrono::duration<double>(now - stepStart_).count() < step.waitSeconds)
            return {};
        const std::string problem = step.check ? step.check() : std::string();
        // Steps named the same as the next one only set it up; report each name once, with its real check
        const bool setupOnly = next_ < steps_.size() && steps_[next_].name == step.name;
        if (!setupOnly)
            results_.emplace_back(step.name, problem);
        if (!step.screenshot.empty() && !screenshotDir_.empty())
            screenshot = screenshotDir_ + "/" + step.screenshot;
        running_ = false;
        return screenshot; // this frame draws the checked state; the next step starts next frame
    }

    if (next_ < steps_.size()) {
        steps_[next_].act();
        stepStart_ = now;
        running_ = true;
        ++next_;
    }
    return {};
}

int SelfTest::report() const
{
    int failures = 0;
    for (const auto& [name, problem] : results_) {
        if (problem.empty()) {
            std::printf("PASS  %s\n", name.c_str());
        } else {
            std::printf("FAIL  %s: %s\n", name.c_str(), problem.c_str());
            ++failures;
        }
    }
    std::printf("selftest: %zu checks, %d failed\n", results_.size(), failures);
    return failures;
}
