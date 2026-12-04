// Phase 2: resources, the kit's focus ring, actions, tm-button, menus and dialogs. Drives an RmlUi context directly
// with mouse, keyboard and touch input, so it needs no window or GPU

#include <tmui/Kit.hpp>
#include <tmui/Overlay.hpp>
#include <tmui/Resources.hpp>
#include <tmui/Theme.hpp>
#include <tmui/components/Button.hpp>
#include <tmui/components/Dialog.hpp>
#include <tmui/components/Menu.hpp>

#include <RmlUi/Core.h>

#include <doctest/doctest.h>

#include <filesystem>
#include <fstream>

namespace {

class NullRenderer : public Rml::RenderInterface {
public:
    Rml::CompiledGeometryHandle CompileGeometry(Rml::Span<const Rml::Vertex>, Rml::Span<const int>) override { return 1; }
    void RenderGeometry(Rml::CompiledGeometryHandle, Rml::Vector2f, Rml::TextureHandle) override {}
    void ReleaseGeometry(Rml::CompiledGeometryHandle) override {}
    Rml::TextureHandle LoadTexture(Rml::Vector2i& dimensions, const Rml::String&) override
    {
        dimensions = {1, 1};
        return 1;
    }
    Rml::TextureHandle GenerateTexture(Rml::Span<const Rml::byte>, Rml::Vector2i) override { return 1; }
    void ReleaseTexture(Rml::TextureHandle) override {}
    void EnableScissorRegion(bool) override {}
    void SetScissorRegion(Rml::Rectanglei) override {}
};

class TestSystem : public Rml::SystemInterface {
public:
    double GetElapsedTime() override { return time; }
    void JoinPath(Rml::String& out, const Rml::String& document, const Rml::String& path) override
    {
        out = tmui::Resources::join(document, path);
    }
    double time = 0;
};

const char* const screenRml = R"(
<rml><head>
    <link type="text/rcss" href="tm://rcss/tm-tokens.rcss"/>
    <link type="text/rcss" href="tm://rcss/tm-base.rcss"/>
    <link type="text/rcss" href="tm://rcss/tm-components.rcss"/>
</head><body>
    <div class="tm-button-row" style="margin: 20dp;">
        <tm-button id="first" action="save">Save</tm-button>
        <tm-button id="second" variant="secondary" icon="check">Print</tm-button>
        <tm-button id="off" variant="secondary" disabled="disabled" action="save">Off</tm-button>
        <tm-button id="third" variant="ghost">Cancel</tm-button>
    </div>
</body></rml>)";

/** A 800x600 context running the kit, with a screen of buttons */
struct Kit {
    NullRenderer renderer;
    TestSystem system;
    Rml::Context* context = nullptr;
    Rml::ElementDocument* document = nullptr;

    Kit()
    {
        Rml::SetRenderInterface(&renderer);
        Rml::SetSystemInterface(&system);
        REQUIRE(tmui::initialise());
        context = Rml::CreateContext("kit-test", {800, 600});
        REQUIRE(context);
        tmui::Theme theme;
        theme.apply(context);
        document = context->LoadDocumentFromMemory(screenRml, "tm://test.rml");
        REQUIRE(document);
        document->Show();
        update();
    }
    ~Kit() { tmui::shutdown(); }

    Rml::Element* byId(const char* id) const { return document->GetElementById(id); }

    void update()
    {
        system.time += 0.5; // past any transition
        context->Update();
    }

    static Rml::Vector2f centerOf(Rml::Element* element)
    {
        return element->GetAbsoluteOffset(Rml::BoxArea::Border) + element->GetBox().GetSize(Rml::BoxArea::Border) * 0.5f;
    }

    void click(Rml::Element* element)
    {
        clickAt(centerOf(element));
    }

    void clickAt(Rml::Vector2f at)
    {
        context->ProcessMouseMove(int(at.x), int(at.y), 0);
        context->ProcessMouseButtonDown(0, 0);
        context->ProcessMouseButtonUp(0, 0);
        update();
    }

    void tap(Rml::Element* element)
    {
        const Rml::Vector2f at = centerOf(element);
        context->ProcessTouchStart(Rml::TouchList{Rml::Touch{7, at}}, 0);
        context->ProcessTouchEnd(Rml::TouchList{Rml::Touch{7, at}}, 0);
        update();
    }

    void key(Rml::Input::KeyIdentifier key, int modifiers = 0)
    {
        context->ProcessKeyDown(key, modifiers);
        context->ProcessKeyUp(key, modifiers);
        update();
    }

    Rml::Element* focused() const { return context->GetFocusElement(); }

    /** Documents that are open and not on their way out */
    int visibleDocuments() const
    {
        int count = 0;
        for (int i = 0; i < context->GetNumDocuments(); ++i)
            if (context->GetDocument(i)->IsVisible())
                ++count;
        return count;
    }
};

} // namespace

TEST_CASE("resources: the kit's files are built in as tm://, and paths join within a scheme")
{
    CHECK(tmui::Resources::exists("tm://rcss/tm-base.rcss"));
    CHECK(tmui::Resources::exists("tm://icons/check.svg"));
    CHECK(tmui::Resources::exists("tm://fonts/jbmono_reg.ttf"));
    CHECK(tmui::Resources::exists("tm://licenses/Barlow-OFL.txt"));
    CHECK_FALSE(tmui::Resources::exists("tm://rcss/nope.rcss"));
    CHECK_FALSE(tmui::Resources::exists("nope://anything"));

    const auto base = tmui::Resources::read("tm://rcss/tm-base.rcss");
    REQUIRE(base);
    CHECK(std::string_view(reinterpret_cast<const char*>(base->data), base->size).find(".tm-glass") != std::string_view::npos);

    CHECK(tmui::Resources::join("tm://rcss/tm-base.rcss", "../textures/noise.tga") == "tm://textures/noise.tga");
    CHECK(tmui::Resources::join("tm://rcss/tm-base.rcss", "tm-tokens.rcss") == "tm://rcss/tm-tokens.rcss");
    CHECK(tmui::Resources::join("/home/me/ui/screen.rml", "./img/../logo.svg") == "/home/me/ui/logo.svg");
    CHECK(tmui::Resources::join("C:/ui/screen.rml", "tm://icons/x.svg") == "tm://icons/x.svg");
    CHECK(tmui::Resources::join("ui/screen.rml", "/etc/x") == "/etc/x");
    CHECK(tmui::Resources::join("ui/screen.rml", "x.rcss") == "ui/x.rcss");

    // An app's own folder under its own scheme
    const auto dir = std::filesystem::temp_directory_path() / "tmui-resources-test";
    std::filesystem::create_directories(dir / "screens");
    std::ofstream(dir / "screens" / "home.rml") << "<rml/>";
    tmui::Resources::mount("app", dir.string());
    CHECK(tmui::Resources::exists("app://screens/home.rml"));
    const auto home = tmui::Resources::read("app://screens/home.rml");
    REQUIRE(home);
    CHECK(home->size == 6);
    tmui::Resources::unmount("app");
    CHECK_FALSE(tmui::Resources::exists("app://screens/home.rml"));
    std::filesystem::remove_all(dir);
}

TEST_CASE("the focus ring shows for keyboard focus only")
{
    Kit kit;
    Rml::Element* first = kit.byId("first");
    Rml::Element* second = kit.byId("second");

    // Clicking focuses, but doesn't show the ring
    kit.click(first);
    CHECK(kit.focused() == first);
    CHECK_FALSE(first->IsPseudoClassSet("focus-visible"));

    // Tab moves on and shows it, with the accent color inside the button
    kit.key(Rml::Input::KI_TAB);
    CHECK(kit.focused() == second);
    CHECK(second->IsPseudoClassSet("focus-visible"));
    CHECK_FALSE(first->IsPseudoClassSet("focus-visible"));
    CHECK(second->GetProperty("box-shadow")->ToString().find("inset") != std::string::npos);

    // Tab skips the disabled button
    kit.key(Rml::Input::KI_TAB);
    CHECK(kit.focused() == kit.byId("third"));

    // Clicking the focused button hides the ring again
    kit.click(kit.byId("third"));
    CHECK_FALSE(kit.byId("third")->IsPseudoClassSet("focus-visible"));
}

TEST_CASE("action= runs the app's handler, by click, tap and Enter; disabled buttons don't")
{
    Kit kit;
    int saves = 0;
    tmui::onAction(kit.context, "save", [&](Rml::Element& element) {
        CHECK(element.GetId() == "first");
        ++saves;
    });

    kit.click(kit.byId("first"));
    CHECK(saves == 1);
    kit.tap(kit.byId("first"));
    CHECK(saves == 2);
    kit.key(Rml::Input::KI_RETURN); // still focused from the tap
    CHECK(saves == 3);

    kit.click(kit.byId("off"));
    CHECK(saves == 3);
}

TEST_CASE("tm-button: markup and the C++ wrapper build the same element")
{
    Kit kit;
    Rml::Element* second = kit.byId("second");
    REQUIRE(second->GetNumChildren() >= 3);
    CHECK(second->GetChild(0)->IsClassSet("tm-tint"));
    CHECK(second->GetChild(1)->GetTagName() == "svg");
    CHECK(second->GetChild(1)->GetAttribute<Rml::String>("src", "") == "tm://icons/check.svg");
    CHECK(second->IsClassSet("tm-clickable"));

    int clicks = 0;
    tmui::Button made(kit.byId("first")->GetParentNode(), "Made in C++", {.variant = tmui::Variant::Danger, .icon = "x"});
    made.onClick([&] { ++clicks; });
    kit.update();
    REQUIRE(made.element());
    CHECK(made.element()->GetAttribute<Rml::String>("variant", "") == "danger");
    CHECK(made.element()->GetInnerRML().find("Made in C++") != std::string::npos);
    kit.click(made.element());
    CHECK(clicks == 1);

    made.setDisabled(true);
    kit.update();
    kit.click(made.element());
    CHECK(clicks == 1);

    made.setDisabled(false).setText("Renamed & <escaped>");
    kit.update();
    CHECK(made.element()->GetInnerRML().find("Made in C++") == std::string::npos);
    kit.click(made.element());
    CHECK(clicks == 2);
}

TEST_CASE("menu: opens under its anchor, keys move and pick, focus comes back")
{
    Kit kit;
    Rml::Element* anchor = kit.byId("second");
    std::string picked;
    int dismissed = 0;
    auto open = [&] {
        return tmui::openMenu(anchor,
            {{.text = "Rename", .onClick = [&] { picked = "rename"; }},
                {.text = "Archive", .onClick = [&] { picked = "archive"; }, .enabled = false},
                {.text = "Mark ready", .onClick = [&] { picked = "ready"; }, .selected = true},
                {.text = "Delete", .onClick = [&] { picked = "delete"; }, .destructive = true}},
            {.onDismiss = [&] { ++dismissed; }});
    };

    // Opened from the keyboard: the selected item has focus and the ring
    kit.click(kit.byId("first"));
    kit.key(Rml::Input::KI_TAB);
    REQUIRE(kit.focused() == anchor);
    tmui::Overlay menu = open();
    kit.update();
    REQUIRE(menu.isOpen());
    Rml::Element* panel = menu.panel();
    REQUIRE(panel);
    const float anchorBottom = anchor->GetAbsoluteOffset(Rml::BoxArea::Border).y + anchor->GetBox().GetSize(Rml::BoxArea::Border).y;
    CHECK(panel->GetAbsoluteOffset(Rml::BoxArea::Border).y == doctest::Approx(anchorBottom + 4.f).epsilon(0.01));
    CHECK(panel->GetBox().GetSize(Rml::BoxArea::Border).x >= 160.f);
    CHECK(kit.focused()->GetId() == "tm-menu-item-2");

    // Down wraps to the first, skipping the disabled one going up
    kit.key(Rml::Input::KI_DOWN);
    CHECK(kit.focused()->GetId() == "tm-menu-item-3");
    kit.key(Rml::Input::KI_DOWN);
    CHECK(kit.focused()->GetId() == "tm-menu-item-0");
    kit.key(Rml::Input::KI_DOWN);
    CHECK(kit.focused()->GetId() == "tm-menu-item-2");
    kit.key(Rml::Input::KI_UP);
    kit.key(Rml::Input::KI_UP);
    CHECK(kit.focused()->GetId() == "tm-menu-item-3");
    CHECK(kit.focused()->IsPseudoClassSet("focus-visible"));

    // Enter picks it, closes the menu and gives focus back with the ring
    kit.key(Rml::Input::KI_RETURN);
    CHECK(picked == "delete");
    CHECK_FALSE(menu.isOpen());
    kit.update();
    CHECK(kit.visibleDocuments() == 1);
    CHECK(kit.focused() == anchor);
    CHECK(anchor->IsPseudoClassSet("focus-visible"));
    CHECK(dismissed == 0);

    // Escape closes without picking
    picked.clear();
    menu = open();
    kit.update();
    kit.key(Rml::Input::KI_ESCAPE);
    CHECK_FALSE(menu.isOpen());
    CHECK(picked.empty());
    CHECK(dismissed == 1);

    // A press outside closes it, and doesn't reach the button underneath
    int firstClicks = 0;
    tmui::onClick(kit.byId("first"), [&] { ++firstClicks; });
    menu = open();
    kit.update();
    kit.click(kit.byId("first"));
    CHECK_FALSE(menu.isOpen());
    CHECK(firstClicks == 0);
    CHECK(dismissed == 2);
    kit.update();

    // Mouse: opened after a click, the focused item has no ring; clicking a disabled item does nothing, clicking an
    // item picks it
    menu = open();
    kit.update();
    CHECK(kit.focused()->GetId() == "tm-menu-item-2");
    CHECK_FALSE(kit.focused()->IsPseudoClassSet("focus-visible"));
    kit.click(menu.document()->GetElementById("tm-menu-item-1"));
    CHECK(menu.isOpen());
    kit.click(menu.document()->GetElementById("tm-menu-item-0"));
    CHECK(picked == "rename");
    CHECK_FALSE(menu.isOpen());
    kit.update();
    CHECK_FALSE(anchor->IsPseudoClassSet("focus-visible"));

    // Touch: tap to open (through a button) and tap an item
    tmui::onClick(anchor, [&] { open(); });
    kit.tap(anchor);
    REQUIRE(kit.visibleDocuments() == 2);
    Rml::ElementDocument* top = kit.context->GetDocument(kit.context->GetNumDocuments() - 1);
    kit.tap(top->GetElementById("tm-menu-item-2"));
    CHECK(picked == "ready");
    kit.update();
    CHECK(kit.visibleDocuments() == 1);
}

TEST_CASE("menu: opens above its anchor when there's no room below")
{
    Kit kit;
    Rml::Element* anchor = kit.byId("first");
    anchor->GetParentNode()->SetProperty("margin-top", "560px");
    kit.update();
    tmui::Overlay menu = tmui::openMenu(anchor, {{.text = "One"}, {.text = "Two"}, {.text = "Three"}});
    kit.update();
    REQUIRE(menu.panel());
    const float panelBottom = menu.panel()->GetAbsoluteOffset(Rml::BoxArea::Border).y + menu.panel()->GetBox().GetSize(Rml::BoxArea::Border).y;
    CHECK(panelBottom <= anchor->GetAbsoluteOffset(Rml::BoxArea::Border).y);
}

TEST_CASE("dialog: modal, themed, Tab stays inside, scrim and Escape close it")
{
    Kit kit;
    int firstClicks = 0, dismissed = 0, confirmed = 0;
    tmui::onClick(kit.byId("first"), [&] { ++firstClicks; });

    kit.click(kit.byId("third"));
    tmui::Dialog dialog = tmui::confirm(kit.context,
        {.title = "Delete ticket 1042?", .message = "This can't be undone.", .confirmText = "Delete", .destructive = true},
        [&] { ++confirmed; });
    kit.update();
    REQUIRE(dialog.isOpen());
    Rml::ElementDocument* layer = dialog.overlay().document();

    // The theme followed it: the overlay's body has the palette's colors and classes
    CHECK(layer->IsClassSet("tm-dark"));
    CHECK(layer->GetProperty("--tm-scrim") != nullptr);
    CHECK(layer->IsClassSet("tm-wide"));

    // Clicking what's underneath does nothing; the scrim is in the way
    Rml::Element* actions = dialog.actions();
    REQUIRE(actions->GetNumChildren() == 2);
    Rml::Element* cancel = actions->GetChild(0);
    Rml::Element* remove = actions->GetChild(1);
    CHECK(remove->GetAttribute<Rml::String>("variant", "") == "danger");

    // Tab goes cancel, delete, then back to cancel: focus stays in the dialog
    kit.key(Rml::Input::KI_TAB);
    CHECK(kit.focused() == cancel);
    kit.key(Rml::Input::KI_TAB);
    CHECK(kit.focused() == remove);
    kit.key(Rml::Input::KI_TAB);
    CHECK(kit.focused()->GetOwnerDocument() == layer);

    // Enter on Delete confirms and closes; focus returns to the button that had it
    while (kit.focused() != remove)
        kit.key(Rml::Input::KI_TAB);
    kit.key(Rml::Input::KI_RETURN);
    CHECK(confirmed == 1);
    CHECK_FALSE(dialog.isOpen());
    kit.update();
    CHECK(kit.focused() == kit.byId("third"));

    // A click on the scrim closes a dialog that allows it, and doesn't click the button under it
    dialog = tmui::Dialog::open(kit.context, {.title = "Notes", .onDismiss = [&] { ++dismissed; }});
    kit.update();
    kit.click(kit.byId("first"));
    CHECK_FALSE(dialog.isOpen());
    CHECK(firstClicks == 0);
    CHECK(dismissed == 1);
    kit.update();

    // ...and not one with dismissOnOutsideClick off; Escape still closes it
    dialog = tmui::Dialog::open(kit.context, {.title = "Rename", .dismissOnOutsideClick = false, .onDismiss = [&] { ++dismissed; }});
    kit.update();
    kit.clickAt({5.f, 5.f});
    CHECK(dialog.isOpen());
    kit.key(Rml::Input::KI_ESCAPE);
    CHECK_FALSE(dialog.isOpen());
    CHECK(dismissed == 2);
    kit.update();

    // Touch: tap Cancel
    dialog = tmui::confirm(kit.context, {.title = "Sure?"}, [&] { ++confirmed; });
    kit.update();
    kit.tap(dialog.actions()->GetChild(0));
    CHECK_FALSE(dialog.isOpen());
    CHECK(confirmed == 1);
}

TEST_CASE("size class: documents get tm-wide or tm-compact, later ones too")
{
    Kit kit;
    CHECK(kit.document->IsClassSet("tm-wide"));
    tmui::setSizeClass(kit.context, tmui::SizeClass::Compact);
    CHECK(kit.document->IsClassSet("tm-compact"));
    CHECK_FALSE(kit.document->IsClassSet("tm-wide"));
    tmui::Dialog dialog = tmui::Dialog::open(kit.context, {.title = "Later"});
    CHECK(dialog.overlay().document()->IsClassSet("tm-compact"));
}

TEST_CASE("escapeRml keeps text as written")
{
    CHECK(tmui::escapeRml("Tom & Jerry <3 \"quoted\"") == "Tom &amp; Jerry &lt;3 &quot;quoted&quot;");
}
