// Phases 2 and 3: resources, the focus ring, actions, menus, dialogs and the components. Drives an RmlUi context directly
// with mouse, keyboard and touch input, so it needs no window or GPU

#include <tmui/Kit.hpp>
#include <tmui/Overlay.hpp>
#include <tmui/Resources.hpp>
#include <tmui/Theme.hpp>
#include <tmui/components/Button.hpp>
#include <tmui/components/Containers.hpp>
#include <tmui/components/Data.hpp>
#include <tmui/components/Files.hpp>
#include <tmui/Platform.hpp>
#include <tmui/components/Navigation.hpp>
#include <tmui/components/Dialog.hpp>
#include <tmui/components/Feedback.hpp>
#include <tmui/components/Inputs.hpp>
#include <tmui/components/Menu.hpp>
#include <tmui/components/Selection.hpp>
#include <tmui/components/Snackbar.hpp>
#include <tmui/components/Surface.hpp>

#include <RmlUi/Core.h>

#include <doctest/doctest.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <optional>
#include <tuple>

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
    void SetClipboardText(const Rml::String& text) override { clipboard = text; }
    void GetClipboardText(Rml::String& text) override { text = clipboard; }
    Rml::String clipboard;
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

// --- Phase 3a: buttons, badges, messages, surfaces ---

namespace {

/** Loads [body] as a second screen with the kit's stylesheets, over the button screen */
Rml::ElementDocument* screen(Kit& kit, const std::string& body)
{
    const std::string rml = R"(<rml><head>
        <link type="text/rcss" href="tm://rcss/tm-tokens.rcss"/>
        <link type="text/rcss" href="tm://rcss/tm-base.rcss"/>
        <link type="text/rcss" href="tm://rcss/tm-components.rcss"/>
    </head><body>)" + body + "</body></rml>";
    Rml::ElementDocument* document = kit.context->LoadDocumentFromMemory(rml, "tm://screen.rml");
    REQUIRE(document);
    document->Show();
    kit.update();
    return document;
}

int countClass(Rml::Element* element, const char* cls)
{
    int count = 0;
    for (int i = 0; i < element->GetNumChildren(); ++i)
        count += element->GetChild(i)->IsClassSet(cls) ? 1 : 0;
    return count;
}

Rml::String src(Rml::Element* element) { return element ? element->GetAttribute<Rml::String>("src", "") : ""; }

} // namespace

TEST_CASE("tm-button: trailing icon, and loading swaps the icon for a spinner and ignores clicks")
{
    Kit kit;
    Rml::ElementDocument* doc = screen(kit, R"(<tm-button id="b" icon="printer" trailing-icon="chevron-down">Print</tm-button>)");
    Rml::Element* b = doc->GetElementById("b");
    CHECK(countClass(b, "tm-tint") == 1);
    CHECK(src(b->GetChild(1)) == "tm://icons/printer.svg");
    CHECK(b->GetLastChild()->IsClassSet("tm-trailing"));
    CHECK(b->IsClassSet("tm-has-trailing"));

    int clicks = 0;
    tmui::Button button(b);
    button.onClick([&] { ++clicks; });
    button.setLoading(true);
    kit.update();
    CHECK(b->GetChild(1)->IsClassSet("tm-spinner"));
    CHECK(countClass(b, "tm-tint") == 1); // built again, not added to
    CHECK(countClass(b, "tm-icon") == 1); // just the trailing one
    kit.click(b);
    CHECK(clicks == 0);

    button.setLoading(false).setText("Print again");
    kit.update();
    CHECK(src(b->GetChild(1)) == "tm://icons/printer.svg");
    CHECK(b->GetInnerRML().find("Print again") != std::string::npos);
    kit.click(b);
    CHECK(clicks == 1);
}

TEST_CASE("tm-icon-button is square, ghost by default; ButtonRow puts a ghost cancel before confirm")
{
    Kit kit;
    Rml::ElementDocument* doc = screen(kit, R"(<div id="row"/>)");
    Rml::Element* row = doc->GetElementById("row");
    int clicks = 0;
    tmui::IconButton edit(row, "edit-2", "Edit");
    edit.onClick([&] { ++clicks; });
    kit.update();
    const Rml::Vector2f size = edit.element()->GetBox().GetSize(Rml::BoxArea::Border);
    CHECK(size.x == doctest::Approx(size.y));
    CHECK(size.y == doctest::Approx(40.f));
    CHECK(edit.element()->GetProperty("background-color")->Get<Rml::Colourb>().alpha == 0);
    kit.click(edit.element());
    CHECK(clicks == 1);

    int confirmed = 0, cancelled = 0;
    tmui::ButtonRow buttons(row, {.confirmText = "Delete ticket", .confirmVariant = tmui::Variant::Danger, .confirmEnabled = false},
        [&] { ++confirmed; }, [&] { ++cancelled; });
    kit.update();
    REQUIRE(buttons.row->GetNumChildren() == 2);
    CHECK(buttons.row->GetChild(0) == buttons.cancel.element());
    CHECK(buttons.cancel.element()->GetAttribute<Rml::String>("variant", "") == "ghost");
    CHECK(buttons.confirm.element()->GetAttribute<Rml::String>("variant", "") == "danger");
    kit.click(buttons.confirm.element());
    CHECK(confirmed == 0);
    buttons.confirm.setDisabled(false);
    kit.update();
    kit.click(buttons.confirm.element());
    kit.click(buttons.cancel.element());
    CHECK(confirmed == 1);
    CHECK(cancelled == 1);
}

TEST_CASE("tm-badge and tm-dot take their colors from the tone")
{
    Kit kit;
    Rml::ElementDocument* doc = screen(kit, R"(
        <tm-badge id="soft" tone="success">Done</tm-badge>
        <tm-badge id="solid" tone="success" solid="true">Done</tm-badge>
        <tm-badge id="plain" dot="false">Admin</tm-badge>
        <tm-dot id="dot" tone="danger"/>)");
    const tmui::Palette& palette = tmui::Theme().palette();
    auto colour = [](Rml::Element* e, const char* property) { return e->GetProperty(property)->Get<Rml::Colourb>(); };
    auto same = [](Rml::Colourb a, const tmui::Color& b) { return a.red == b.r && a.green == b.g && a.blue == b.b && a.alpha == b.a; };

    Rml::Element* soft = doc->GetElementById("soft");
    CHECK(countClass(soft, "tm-dot") == 1);
    CHECK(soft->GetBox().GetSize(Rml::BoxArea::Border).y == doctest::Approx(22.f));
    const tmui::Tone& success = palette.dark.success;
    CHECK(same(colour(soft, "background-color"), success.soft));
    CHECK(same(colour(soft, "color"), success.color));
    CHECK(same(colour(doc->GetElementById("solid"), "background-color"), success.color));
    CHECK(same(colour(doc->GetElementById("solid"), "color"), success.on));
    CHECK(countClass(doc->GetElementById("plain"), "tm-dot") == 0);
    CHECK(same(colour(doc->GetElementById("dot"), "background-color"), palette.dark.danger.color));

    tmui::Badge made(doc->GetElementById("plain")->GetParentNode(), "Overdue", {.tone = tmui::ToneName::Danger, .dot = false});
    made.setAttribute("dot", "true");
    kit.update();
    CHECK(countClass(made.element(), "tm-dot") == 1);
    CHECK(made.element()->GetInnerRML().find("Overdue") != std::string::npos);
}

TEST_CASE("tm-notice: the kind picks the icon; a title goes above the text")
{
    Kit kit;
    Rml::ElementDocument* doc = screen(kit, R"(<div id="box"/>)");
    tmui::Notice notice(doc->GetElementById("box"), "Check the address.", tmui::NoticeKind::Error, "Couldn't connect");
    kit.update();
    Rml::Element* n = notice.element();
    CHECK(src(n->GetChild(0)) == "tm://icons/alert-circle.svg");
    CHECK(n->GetChild(1)->IsClassSet("tm-notice-title"));
    CHECK(n->IsClassSet("tm-has-title"));

    notice.setKind(tmui::NoticeKind::Success).setTitle("").setText("Saved.");
    kit.update();
    CHECK(src(n->GetChild(0)) == "tm://icons/check-circle.svg");
    CHECK(countClass(n, "tm-notice-title") == 0);
    CHECK_FALSE(n->IsClassSet("tm-has-title"));
    CHECK(n->GetInnerRML().find("Saved.") != std::string::npos);
    CHECK(n->GetInnerRML().find("Check the address") == std::string::npos);
}

TEST_CASE("tm-empty-state: only its button runs the action")
{
    Kit kit;
    int actions = 0, handled = 0;
    tmui::onAction(kit.context, "add", [&](Rml::Element&) { ++actions; });
    Rml::ElementDocument* doc = screen(kit,
        R"(<tm-empty-state id="e" icon="inbox" title="Nothing here yet" message="New ones show up here." action-text="Add one" action="add"/>
           <div id="box"/>)");
    Rml::Element* e = doc->GetElementById("e");
    Rml::ElementList buttons;
    e->GetElementsByTagName(buttons, "tm-button");
    REQUIRE(buttons.size() == 1);
    Rml::ElementList titles;
    e->GetElementsByClassName(titles, "tm-empty-title");
    REQUIRE(titles.size() == 1);

    kit.click(titles[0]);
    CHECK(actions == 0);
    kit.click(buttons[0]);
    CHECK(actions == 1);

    tmui::EmptyState made(doc->GetElementById("box"), {.title = "No tickets", .actionText = "New ticket"}, [&] { ++handled; });
    kit.update();
    buttons.clear();
    made.element()->GetElementsByTagName(buttons, "tm-button");
    REQUIRE(buttons.size() == 1);
    kit.click(buttons[0]);
    CHECK(handled == 1);
}

TEST_CASE("tm-progress fills to its value, or runs without one; tm-loading has a spinner")
{
    Kit kit;
    Rml::ElementDocument* doc = screen(kit, R"(<div id="box" style="width: 200dp;"/>)");
    Rml::Element* box = doc->GetElementById("box");
    tmui::ProgressBar bar(box, 0.25f);
    kit.update();
    Rml::Element* fill = bar.element()->GetChild(0);
    CHECK(fill->GetBox().GetSize(Rml::BoxArea::Border).x == doctest::Approx(50.f));
    CHECK(bar.element()->GetBox().GetSize(Rml::BoxArea::Border).y == doctest::Approx(3.f));
    CHECK_FALSE(bar.element()->IsClassSet("tm-indeterminate"));
    bar.setProgress(std::nullopt);
    kit.update();
    CHECK(bar.element()->IsClassSet("tm-indeterminate"));
    CHECK(bar.element()->GetNumChildren() == 1);

    Rml::Element* loading = tmui::addLoading(box, "Loading");
    kit.update();
    Rml::ElementList spinners;
    loading->GetElementsByClassName(spinners, "tm-spinner");
    CHECK(spinners.size() == 1);
    CHECK(loading->GetInnerRML().find("Loading") != std::string::npos);
}

TEST_CASE("surfaces: levels, glass, dividers, and clickable surfaces")
{
    Kit kit;
    Rml::ElementDocument* doc = screen(kit, R"(<div id="box"/>)");
    Rml::Element* box = doc->GetElementById("box");
    int clicks = 0;
    Rml::Element* card = tmui::addSurface(box, {.level = tmui::SurfaceLevel::Raised, .onClick = [&] { ++clicks; }});
    card->SetProperty("height", "40dp");
    Rml::Element* well = tmui::addSurface(box, {.level = tmui::SurfaceLevel::Sunken, .border = false});
    Rml::Element* glass = tmui::addGlass(box);
    Rml::Element* line = tmui::addDivider(box);
    kit.update();
    CHECK(card->IsClassSet("tm-raised"));
    CHECK(card->IsClassSet("tm-clickable"));
    CHECK(card->GetChild(0)->IsClassSet("tm-tint"));
    CHECK(well->IsClassSet("tm-sunken"));
    CHECK(glass->GetChild(0)->IsClassSet("tm-noise"));
    CHECK(line->IsClassSet("tm-divider"));
    kit.click(card);
    CHECK(clicks == 1);
}

// --- Phase 3b: fields, search, choosing ---

TEST_CASE("passwordStrength: strong needs eight with upper, lower, number and symbol (PasswordStrengthTest)")
{
    using tmui::PasswordStrength;
    CHECK(tmui::passwordStrength("Bench#2026") == PasswordStrength::Strong);
    CHECK(tmui::passwordStrength("Bn#2026") == PasswordStrength::Weak);
    CHECK(tmui::passwordStrength("bench#2026") == PasswordStrength::Weak);
    CHECK(tmui::passwordStrength("BENCH#2026") == PasswordStrength::Weak);
    CHECK(tmui::passwordStrength("Bench#Shop") == PasswordStrength::Weak);
    CHECK(tmui::passwordStrength("Bench2026x") == PasswordStrength::Weak);
    CHECK(tmui::passwordStrength("") == PasswordStrength::Weak);
}

TEST_CASE("highlightMatch: every match is bold in its original case; no match or no query leaves it alone (HighlightMatchTest)")
{
    using Ranges = std::vector<std::pair<std::size_t, std::size_t>>;
    CHECK(tmui::findMatches("Dana Dane", "dan") == Ranges{{0, 3}, {5, 8}});
    CHECK(tmui::highlightMatch("Dana Dane", "dan") ==
          "<span class=\"tm-match\">Dan</span>a <span class=\"tm-match\">Dan</span>e");
    CHECK(tmui::findMatches("Dana", "zz").empty());
    CHECK(tmui::findMatches("Dana", " ").empty());
    CHECK(tmui::highlightMatch("Dana", "") == "Dana");
    CHECK(tmui::highlightMatch("Tom & Jerry", "jer") == "Tom &amp; <span class=\"tm-match\">Jer</span>ry");
}

TEST_CASE("tm-field: typing follows into value=, focus draws the border, errors replace the help")
{
    Kit kit;
    Rml::ElementDocument* doc = screen(kit, R"(<tm-field id="f" label="Email" supporting="Receipts go here" placeholder="you@example.com"/>)");
    tmui::TextField field(doc->GetElementById("f"));
    REQUIRE(field.input());
    std::vector<std::string> changes;
    std::string submitted;
    field.onChange([&](const std::string& value) { changes.push_back(value); });
    field.onSubmit([&](const std::string& value) { submitted = value; });

    CHECK(field.element()->GetBox().GetSize(Rml::BoxArea::Border).y > 40.f); // label + well + help
    Rml::ElementList wells;
    field.element()->GetElementsByClassName(wells, "tm-field-well");
    REQUIRE(wells.size() == 1);
    CHECK(wells[0]->GetBox().GetSize(Rml::BoxArea::Border).y == doctest::Approx(40.f));

    kit.click(wells[0]); // the padding, not the input: still puts the caret in
    CHECK(kit.focused() == field.input());
    CHECK(field.element()->IsClassSet("tm-focused"));
    kit.context->ProcessTextInput("dana");
    kit.update();
    CHECK(field.value() == "dana");
    CHECK_FALSE(changes.empty());
    CHECK(changes.back() == "dana");
    kit.key(Rml::Input::KI_RETURN);
    CHECK(submitted == "dana");

    field.setError("Not an email address");
    kit.update();
    CHECK(field.element()->IsClassSet("tm-error"));
    CHECK(field.element()->GetInnerRML().find("Not an email address") != std::string::npos);
    CHECK(field.element()->GetInnerRML().find("Receipts go here") == std::string::npos);
    field.setError("").setValue("set from code");
    kit.update();
    CHECK(field.input()->GetAttribute<Rml::String>("value", "") == "set from code");
    CHECK(field.input() == kit.focused()); // syncing attributes doesn't rebuild the input

    kit.clickAt({790.f, 590.f});
    CHECK_FALSE(field.element()->IsClassSet("tm-focused"));
    field.setDisabled(true);
    kit.update();
    CHECK(field.input()->HasAttribute("disabled"));
}

TEST_CASE("password field: the eye shows it, the meter follows the strength; search clears and shows loading")
{
    Kit kit;
    Rml::ElementDocument* doc = screen(kit, R"(<div id="box"/>)");
    Rml::Element* box = doc->GetElementById("box");
    tmui::PasswordField password(box, {.value = "bench", .showStrength = true});
    std::vector<bool> strengths;
    password.onStrengthChange([&](bool strong) { strengths.push_back(strong); });
    kit.update();
    REQUIRE(password.input());
    CHECK(password.input()->GetAttribute<Rml::String>("type", "") == "password");
    Rml::ElementList buttons;
    password.element()->GetElementsByTagName(buttons, "tm-icon-button");
    REQUIRE(buttons.size() == 1);
    kit.click(buttons[0]);
    CHECK(password.input()->GetAttribute<Rml::String>("type", "") == "text");
    CHECK(buttons[0]->GetAttribute<Rml::String>("icon", "") == "eye-off");
    CHECK(strengths == std::vector<bool>{false});

    Rml::ElementList meters;
    password.element()->GetElementsByClassName(meters, "tm-strength");
    REQUIRE(meters.size() == 1);
    CHECK_FALSE(meters[0]->IsClassSet("tm-strong"));
    CHECK(kit.focused() == password.input()); // the eye hands focus back to the field
    kit.key(Rml::Input::KI_END);
    kit.context->ProcessTextInput("#2026B");
    kit.update();
    CHECK(password.value() == "bench#2026B");
    CHECK(meters[0]->IsClassSet("tm-strong"));
    CHECK(strengths == std::vector<bool>{false, true});

    tmui::SearchField search(box, {.query = "dana"});
    std::string last = "unset";
    search.onChange([&](const std::string& value) { last = value; });
    kit.update();
    buttons.clear();
    search.element()->GetElementsByTagName(buttons, "tm-icon-button");
    REQUIRE(buttons.size() == 1);
    CHECK(buttons[0]->GetProperty("display")->Get<Rml::Style::Display>() != Rml::Style::Display::None);
    kit.click(buttons[0]);
    CHECK(search.value().empty());
    CHECK(last.empty());
    CHECK(buttons[0]->GetProperty("display")->Get<Rml::Style::Display>() == Rml::Style::Display::None);
    CHECK(kit.focused() == search.input());

    search.setLoading(true);
    search.setValue("busy");
    kit.update();
    Rml::ElementList spinners;
    search.element()->GetElementsByClassName(spinners, "tm-spinner");
    REQUIRE(spinners.size() == 1);
    CHECK(spinners[0]->GetProperty("display")->Get<Rml::Style::Display>() != Rml::Style::Display::None);
    CHECK(buttons[0]->GetProperty("display")->Get<Rml::Style::Display>() == Rml::Style::Display::None);
}

TEST_CASE("tm-dropdown: shows the pick or the placeholder, opens a menu as wide as itself, picks by keyboard")
{
    Kit kit;
    Rml::ElementDocument* doc = screen(kit, R"(
        <div style="width: 300dp;"><tm-dropdown id="d" label="State">
            <tm-option value="open" tone="accent">Open</tm-option>
            <tm-option value="done" tone="success">Done &amp; dusted</tm-option>
        </tm-dropdown></div>)");
    tmui::Dropdown dropdown(doc->GetElementById("d"));
    std::vector<std::string> picks;
    dropdown.onSelect([&](const std::string& value) { picks.push_back(value); });
    CHECK(dropdown.element()->GetInnerRML().find("Choose one") != std::string::npos);

    Rml::ElementList wells;
    dropdown.element()->GetElementsByClassName(wells, "tm-field-well");
    REQUIRE(wells.size() == 1);
    kit.click(wells[0]);
    CHECK(dropdown.element()->IsClassSet("tm-open"));
    Rml::ElementDocument* menu = kit.context->GetDocument(kit.context->GetNumDocuments() - 1);
    REQUIRE(menu != doc);
    Rml::ElementList panels;
    menu->GetElementsByClassName(panels, "tm-menu");
    REQUIRE(panels.size() == 1);
    CHECK(panels[0]->GetBox().GetSize(Rml::BoxArea::Border).x >= 299.f);
    CHECK(menu->GetInnerRML().find("Done &amp; dusted") != std::string::npos); // decoded, then escaped once

    kit.key(Rml::Input::KI_DOWN);
    kit.key(Rml::Input::KI_RETURN);
    kit.update();
    CHECK(picks == std::vector<std::string>{"done"});
    CHECK(dropdown.value() == "done");
    CHECK_FALSE(dropdown.element()->IsClassSet("tm-open"));
    CHECK(dropdown.element()->GetInnerRML().find("Done &amp; dusted") != std::string::npos);
    Rml::ElementList dots;
    wells[0]->GetElementsByTagName(dots, "tm-dot");
    REQUIRE(dots.size() == 1);
    CHECK(dots[0]->GetAttribute<Rml::String>("tone", "") == "success");

    dropdown.setDisabled(true);
    kit.update();
    kit.click(wells[0]);
    CHECK_FALSE(dropdown.element()->IsClassSet("tm-open"));
}

TEST_CASE("tm-segmented: picks by click, and turns into a dropdown when there's no room")
{
    Kit kit;
    Rml::ElementDocument* doc = screen(kit, R"(<div id="box" style="width: 500dp;"/>)");
    Rml::Element* box = doc->GetElementById("box");
    tmui::Segmented segmented(box, {{"queue", "Queue"}, {"ready", "Ready"}, {"all", "All"}}, "queue");
    std::vector<std::string> picks;
    segmented.onSelect([&](const std::string& value) { picks.push_back(value); });
    kit.update();
    kit.update();
    Rml::ElementList segments;
    segmented.element()->GetElementsByClassName(segments, "tm-segment");
    REQUIRE(segments.size() == 3);
    CHECK(segments[0]->IsClassSet("tm-selected"));
    CHECK_FALSE(segmented.element()->IsClassSet("tm-collapsed"));
    kit.click(segments[1]);
    CHECK(picks == std::vector<std::string>{"ready"});
    CHECK(segments[1]->IsClassSet("tm-selected"));
    CHECK_FALSE(segments[0]->IsClassSet("tm-selected"));

    box->SetProperty("width", "80dp");
    kit.update();
    kit.update();
    CHECK(segmented.element()->IsClassSet("tm-collapsed"));
    Rml::ElementList inner;
    segmented.element()->GetElementsByTagName(inner, "tm-dropdown");
    REQUIRE(inner.size() == 1);
    CHECK(inner[0]->GetAttribute<Rml::String>("value", "") == "ready");
    tmui::Dropdown(inner[0]).open();
    kit.update();
    kit.key(Rml::Input::KI_DOWN);
    kit.key(Rml::Input::KI_RETURN);
    CHECK(picks == std::vector<std::string>{"ready", "all"}); // once, from the segmented control
    CHECK(segmented.value() == "all");

    box->SetProperty("width", "500dp");
    kit.update();
    kit.update();
    CHECK_FALSE(segmented.element()->IsClassSet("tm-collapsed"));
}

TEST_CASE("toggles: switch, checkbox, chip flip; radios in a group pick one; disabled ones don't move")
{
    Kit kit;
    Rml::ElementDocument* doc = screen(kit, R"(
        <tm-switch id="s"/> <tm-checkbox id="c" checked="true">Charge tax</tm-checkbox> <tm-chip id="chip" icon="user">Mine</tm-chip>
        <tm-checkbox id="off" disabled="disabled">Disabled</tm-checkbox>
        <div id="radios"/>)");
    std::vector<bool> flips;
    tmui::Switch sw(doc->GetElementById("s"));
    sw.onChange([&](bool on) { flips.push_back(on); });
    kit.click(sw.element());
    CHECK(sw.checked());
    CHECK(sw.element()->IsClassSet("tm-checked"));
    CHECK(kit.focused() == sw.element()); // not the thumb that was under the pointer
    kit.key(Rml::Input::KI_SPACE); // focused by the click
    CHECK_FALSE(sw.checked());
    CHECK(flips == std::vector<bool>{true, false});

    tmui::Checkbox box(doc->GetElementById("c"));
    CHECK(box.element()->IsClassSet("tm-checked"));
    kit.click(box.element());
    CHECK_FALSE(box.checked());
    tmui::FilterChip chip(doc->GetElementById("chip"));
    CHECK(chip.element()->GetChild(1)->IsClassSet("tm-chip-icon"));
    kit.click(chip.element());
    CHECK(chip.checked());
    tmui::Checkbox off(doc->GetElementById("off"));
    kit.click(off.element());
    CHECK_FALSE(off.checked());

    Rml::Element* radios = doc->GetElementById("radios");
    tmui::Radio card(radios, "pay", "card", "Card", true);
    tmui::Radio cash(radios, "pay", "cash", "Cash");
    tmui::Radio other(radios, "elsewhere", "x", "Other group", true);
    std::vector<bool> cashChanges;
    cash.onChange([&](bool on) { cashChanges.push_back(on); });
    kit.update();
    kit.click(cash.element());
    CHECK(cash.checked());
    CHECK_FALSE(card.checked());
    CHECK(other.checked());
    kit.click(cash.element()); // already picked
    CHECK(cash.checked());
    CHECK(cashChanges == std::vector<bool>{true});
}


Rml::ElementList byClass(Rml::Element* element, const char* cls)
{
    Rml::ElementList found;
    element->GetElementsByClassName(found, cls);
    return found;
}

TEST_CASE("tm-panel: a title row with slot=\"actions\" buttons, kept through a rebuild; no title, no row")
{
    Kit kit;
    Rml::ElementDocument* doc = screen(kit, R"(
        <tm-panel id="p" title="Customer" subtitle="Since 2021" icon="user">
            <tm-icon-button slot="actions" icon="edit-2" label="Edit" id="edit"/>
            <p id="body">Dana</p>
        </tm-panel>
        <tm-panel id="plain"><p>Only content</p></tm-panel>)");
    tmui::Panel panel(doc->GetElementById("p"));
    Rml::Element* header = panel.element()->GetChild(0);
    REQUIRE(header->GetTagName() == "tm-pane-header");
    CHECK(doc->GetElementById("edit")->GetParentNode() == header);
    CHECK(byClass(header, "tm-pane-title").size() == 1);
    // Text, then the button, on the right
    CHECK(header->GetLastChild()->GetId() == "edit");

    int added = 0;
    panel.addIconAction("plus", "Add", [&] { ++added; });
    kit.update();
    CHECK(header->GetNumChildren() == 4); // icon, text, edit, add
    kit.click(header->GetLastChild());
    CHECK(added == 1);

    // A new icon builds the header again; the actions move with it
    panel.setAttribute("icon", "inbox");
    kit.update();
    Rml::Element* rebuilt = panel.element()->GetChild(0);
    CHECK(doc->GetElementById("edit")->GetParentNode() == rebuilt);
    // A new title changes the header in place
    panel.setTitle("Client");
    kit.update();
    REQUIRE(panel.element()->GetChild(0) == rebuilt);
    CHECK(rebuilt->GetAttribute<Rml::String>("title", "") == "Client");
    // No title, no header; a title again, a header again with the actions
    panel.setTitle("");
    kit.update();
    CHECK(panel.element()->GetChild(0)->GetTagName() != "tm-pane-header");
    panel.setTitle("Back again");
    kit.update();
    Rml::Element* again = panel.element()->GetChild(0);
    REQUIRE(again->GetTagName() == "tm-pane-header");
    CHECK(doc->GetElementById("edit")->GetParentNode() == again);

    Rml::Element* plain = doc->GetElementById("plain");
    CHECK(plain->GetNumChildren() == 1);
}

TEST_CASE("tm-page-header: back runs its action or onBack; slot=\"title\" replaces the title")
{
    Kit kit;
    Rml::ElementDocument* doc = screen(kit, R"(
        <tm-page-header id="h" title="Records" subtitle="All" back="go-back"><tm-button id="refresh">Refresh</tm-button></tm-page-header>
        <tm-page-header id="t" title="Ignored"><span slot="title" id="custom">Ticket 1042</span></tm-page-header>)");
    int backs = 0, handled = 0;
    tmui::onAction(kit.context, "go-back", [&](Rml::Element&) { ++backs; });
    Rml::Element* header = doc->GetElementById("h");
    Rml::ElementList buttons;
    header->GetElementsByClassName(buttons, "tm-page-back");
    REQUIRE(buttons.size() == 1);
    kit.click(buttons.front());
    CHECK(backs == 1);
    CHECK(header->GetLastChild()->GetId() == "refresh");

    tmui::PageHeader(header).onBack([&] { ++handled; });
    kit.click(buttons.front());
    CHECK(handled == 1);

    Rml::Element* custom = doc->GetElementById("custom");
    CHECK(custom->GetParentNode()->IsClassSet("tm-page-title"));
    CHECK(byClass(doc->GetElementById("t"), "tm-display").empty());
}

TEST_CASE("list rows: clickable ones select, switch rows flip by click and Space, disabled ones don't")
{
    Kit kit;
    Rml::ElementDocument* doc = screen(kit, R"(
        <tm-list-row id="plain" title="Plain" subtitle="Holds a control"><span id="trail">3 open</span></tm-list-row>
        <tm-switch-row id="sw" title="Remember login" icon="lock"/>
        <tm-switch-row id="off" title="Locked" disabled="disabled" checked="true"/>
        <div id="list"/>)");
    Rml::Element* plain = doc->GetElementById("plain");
    CHECK_FALSE(plain->IsClassSet("tm-clickable"));
    CHECK(plain->GetLastChild()->GetId() == "trail");
    CHECK(byClass(plain, "tm-list-subtitle").front()->GetInnerRML() == "Holds a control");

    tmui::ListRow row(doc->GetElementById("list"), {.title = "Dana", .icon = "user"});
    int clicks = 0;
    row.onClick([&] { ++clicks; });
    kit.update();
    CHECK(row.element()->IsClassSet("tm-clickable"));
    kit.click(row.element());
    CHECK(clicks == 1);
    row.setSelected(true);
    kit.update();
    CHECK(row.element()->IsClassSet("tm-selected"));

    tmui::SwitchRow sw(doc->GetElementById("sw"));
    std::vector<bool> changes;
    sw.onChange([&](bool on) { changes.push_back(on); });
    Rml::Element* inner = sw.element()->GetLastChild();
    REQUIRE(inner->GetTagName() == "tm-switch");
    kit.click(inner); // the switch only shows it: the row flips, once
    CHECK(sw.checked());
    CHECK(inner->IsClassSet("tm-checked"));
    CHECK(kit.focused() == sw.element());
    kit.key(Rml::Input::KI_SPACE);
    CHECK_FALSE(sw.checked());
    CHECK(changes == std::vector<bool>{true, false});

    tmui::SwitchRow off(doc->GetElementById("off"));
    kit.click(off.element());
    CHECK(off.checked());
}

TEST_CASE("tm-tabs: click picks, the open one is marked, badges show and change")
{
    Kit kit;
    Rml::ElementDocument* doc = screen(kit, R"(<div id="host"/>)");
    tmui::Tabs tabs(doc->GetElementById("host"), {{"people", "People"}, {.value = "items", .label = "Items", .badge = "12"}}, "people");
    std::vector<std::string> picks;
    tabs.onSelect([&](const std::string& value) { picks.push_back(value); });
    kit.update();
    Rml::ElementList all;
    tabs.element()->GetElementsByClassName(all, "tm-tab");
    REQUIRE(all.size() == 2);
    CHECK(all[0]->IsClassSet("tm-selected"));
    CHECK(byClass(all[1], "tm-tab-badge").front()->GetInnerRML() == "12");

    kit.click(all[1]);
    CHECK(tabs.value() == "items");
    CHECK(all[1]->IsClassSet("tm-selected"));
    CHECK_FALSE(all[0]->IsClassSet("tm-selected"));
    kit.click(all[1]); // already open
    CHECK(picks == std::vector<std::string>{"items"});

    tabs.setBadge("items", "");
    tabs.setBadge("people", "3");
    kit.update();
    all.clear();
    tabs.element()->GetElementsByClassName(all, "tm-tab");
    CHECK(byClass(all[0], "tm-tab-badge").size() == 1);
    CHECK(byClass(all[1], "tm-tab-badge").empty());
    CHECK(all[1]->IsClassSet("tm-selected"));
}

TEST_CASE("confirmDeleteText: one step, two steps, and the note on the last one (TmConfirmDeleteDialog)")
{
    const tmui::ConfirmDeleteOptions one{.itemName = "Ticket", .note = "Its customer is kept."};
    const tmui::ConfirmDeleteText single = tmui::confirmDeleteText(one, 0);
    CHECK(single.title == "Delete this ticket?");
    CHECK(single.message == "This can't be undone. Its customer is kept.");
    CHECK(single.confirmText == "Delete ticket");

    const tmui::ConfirmDeleteOptions two{.itemName = "Customer", .twoStep = true, .note = "Invoices are kept."};
    const tmui::ConfirmDeleteText first = tmui::confirmDeleteText(two, 0);
    CHECK(first.message == "This can't be undone.");
    CHECK(first.confirmText == "Continue");
    const tmui::ConfirmDeleteText second = tmui::confirmDeleteText(two, 1);
    CHECK(second.title == "Delete it for good?");
    CHECK(second.message == "Everything attached to this customer goes with it, and it can't be brought back. Invoices are kept.");
    CHECK(second.confirmText == "Delete customer");
}

TEST_CASE("confirmDelete asks twice when two step; editText checks the value; cancelling calls onCancel")
{
    Kit kit;
    int deleted = 0, cancelled = 0;
    tmui::Dialog dialog = tmui::confirmDelete(kit.context, {.itemName = "Record", .twoStep = true, .onCancel = [&] { ++cancelled; }},
        [&] { ++deleted; });
    kit.update();
    Rml::Element* confirm = dialog.actions()->GetChild(1);
    kit.click(confirm);
    CHECK(dialog.isOpen());
    CHECK(deleted == 0);
    CHECK(dialog.overlay().document()->GetElementById("tm-dialog-title")->GetInnerRML() == "Delete it for good?");
    kit.click(confirm);
    CHECK_FALSE(dialog.isOpen());
    CHECK(deleted == 1);
    CHECK(cancelled == 0);
    kit.update();

    dialog = tmui::confirmDelete(kit.context, {.itemName = "Record", .onCancel = [&] { ++cancelled; }}, [&] { ++deleted; });
    kit.update();
    kit.key(Rml::Input::KI_ESCAPE);
    CHECK(cancelled == 1);
    kit.update();

    std::vector<std::string> offered;
    dialog = tmui::editText(kit.context, {.label = "Name", .value = "Sample", .hint = "Shown on every page"},
        [&](const std::string& value) {
            offered.push_back(value);
            return value != "Sample!";
        });
    kit.update();
    kit.update();
    Rml::Element* field = dialog.content()->GetFirstChild();
    // The field has the focus, with the caret after the text
    REQUIRE(kit.focused());
    CHECK(kit.focused()->GetParentNode()->GetParentNode() == field);
    kit.context->ProcessTextInput("!");
    kit.key(Rml::Input::KI_RETURN);
    CHECK(offered == std::vector<std::string>{"Sample!"});
    CHECK(dialog.isOpen());
    CHECK(field->IsClassSet("tm-error"));
    kit.key(Rml::Input::KI_BACK);
    kit.click(dialog.actions()->GetChild(1)); // Save
    CHECK(offered.back() == "Sample");
    CHECK_FALSE(dialog.isOpen());
}

TEST_CASE("full screen dialog: keys go to onKey first; Escape, the X and a click around it close it")
{
    Kit kit;
    int dismissed = 0;
    std::vector<int> keys;
    auto open = [&] {
        auto dialog = tmui::FullScreenDialog::open(kit.context, {.onDismiss = [&] { ++dismissed; }, .onKey = [&](Rml::Event& event) {
            const int key = event.GetParameter<int>("key_identifier", 0);
            keys.push_back(key);
            return key == Rml::Input::KI_RIGHT;
        }});
        kit.update();
        return dialog;
    };
    tmui::FullScreenDialog dialog = open();
    REQUIRE(dialog.content());
    kit.key(Rml::Input::KI_RIGHT);
    CHECK(dialog.isOpen());
    kit.key(Rml::Input::KI_ESCAPE);
    CHECK_FALSE(dialog.isOpen());
    CHECK(keys == std::vector<int>{Rml::Input::KI_RIGHT, Rml::Input::KI_ESCAPE});
    CHECK(dismissed == 1);
    kit.update();

    dialog = open();
    Rml::ElementList close;
    dialog.overlay().document()->GetElementsByClassName(close, "tm-fullscreen-close");
    REQUIRE(close.size() == 1);
    kit.click(close.front());
    CHECK_FALSE(dialog.isOpen());
    CHECK(dismissed == 2);
    kit.update();

    dialog = open();
    kit.clickAt({20.f, 20.f}); // in the 80dp around the sheet
    CHECK_FALSE(dialog.isOpen());
    CHECK(dismissed == 3);
}

TEST_CASE("snackbars: one at a time from a queue, timed out or by their action, clicks pass around them")
{
    Kit kit;
    int undos = 0, timedOut = 0, firstClicks = 0;
    tmui::onClick(kit.byId("first"), [&] { ++firstClicks; });
    tmui::showSnackbar(kit.context, "Saved", {.onDismiss = [&] { ++timedOut; }});
    tmui::showSnackbar(kit.context, "Deleted", {.actionLabel = "Undo", .onAction = [&] { ++undos; }});
    kit.update();

    auto shown = [&]() -> Rml::Element* {
        for (int i = 0; i < kit.context->GetNumDocuments(); ++i) {
            Rml::ElementList bars;
            kit.context->GetDocument(i)->GetElementsByClassName(bars, "tm-snackbar");
            if (!bars.empty())
                return bars.size() == 1 ? bars.front() : nullptr;
        }
        return nullptr;
    };
    REQUIRE(shown());
    CHECK(byClass(shown(), "tm-snackbar-text").front()->GetInnerRML() == "Saved");
    CHECK(kit.focused() != shown()); // it doesn't take the focus

    // Clicks outside the snackbar reach the screen under its layer
    kit.click(kit.byId("first"));
    CHECK(firstClicks == 1);

    // Short is 4 seconds; each update is half a second
    for (int i = 0; i < 8; ++i)
        kit.update();
    CHECK(timedOut == 1);
    REQUIRE(shown());
    CHECK(byClass(shown(), "tm-snackbar-text").front()->GetInnerRML() == "Deleted");

    Rml::ElementList buttons;
    shown()->GetElementsByTagName(buttons, "tm-button");
    REQUIRE(buttons.size() == 1);
    kit.click(buttons.front());
    CHECK(undos == 1);
    kit.update();
    CHECK(shown() == nullptr);

    tmui::showSnackbar(kit.context, "One", {.duration = tmui::SnackbarDuration::Indefinite});
    tmui::showSnackbar(kit.context, "Two");
    kit.update();
    tmui::clearSnackbars(kit.context);
    kit.update();
    CHECK(shown() == nullptr);
}

TEST_CASE("lazy column: only rows on screen get elements; scrolling and growing move them; stick to end follows")
{
    Kit kit;
    Rml::ElementDocument* doc = screen(kit, R"(<div id="host" style="width: 300dp;"/>)");
    tmui::LazyColumn list(doc->GetElementById("host"), {.stickToEnd = true});
    list.element()->SetProperty("height", "200dp");
    std::vector<std::size_t> rendered;
    list.setRows(10000, 20.f, [&](Rml::Element* row, std::size_t i) {
        rendered.push_back(i);
        row->SetInnerRML("<p>Row " + std::to_string(i) + "</p>");
    });
    kit.update();
    kit.update();
    auto [first, last] = list.shownRows();
    CHECK(first == 0);
    CHECK(last >= 10); // 200dp of 20dp rows, plus a few below
    CHECK(last <= 20);
    CHECK(list.element()->GetNumChildren() == int(last - first) + 1); // and the spacer
    CHECK(list.rowAt(45.f) == 2u);

    list.scrollToIndex(5000);
    kit.update();
    kit.update();
    std::tie(first, last) = list.shownRows();
    CHECK(first <= 5000);
    CHECK(last > 5009);
    CHECK(last - first <= 20);

    // At the end, new rows are followed
    list.scrollToEnd();
    kit.update();
    kit.update();
    CHECK(list.shownRows().second == 10000);
    list.setCount(10010);
    kit.update();
    kit.update();
    CHECK(list.shownRows().second == 10010);
    // Not at the end, they aren't
    list.scrollToIndex(0);
    kit.update();
    kit.update();
    list.setCount(10020);
    kit.update();
    kit.update();
    CHECK(list.shownRows().first == 0);
}

TEST_CASE("table: fixed and shared columns, numbers on the right, clickable rows")
{
    Kit kit;
    Rml::ElementDocument* doc = screen(kit, R"(<div id="t" style="width: 600dp;"/>)");
    const std::vector<tmui::TableColumn> columns = {{.title = "Number", .width = 112.f}, {.title = "Name"}, {.title = "Size", .width = 88.f, .end = true}};
    Rml::Element* table = doc->GetElementById("t");
    Rml::Element* header = tmui::addTableHeader(table, columns);
    tmui::TableRow row(table, columns);
    row.setText(0, "0x8000", true).setText(1, "Sample").setText(2, "16", true);
    int clicks = 0;
    row.onClick([&] { ++clicks; });
    kit.update();
    CHECK(header->GetNumChildren() == 3);
    CHECK(row.cell(0)->GetBox().GetSize(Rml::BoxArea::Border).x == doctest::Approx(112.f));
    CHECK(row.cell(1)->GetBox().GetSize(Rml::BoxArea::Border).x > 300.f);
    CHECK(row.cell(2)->IsClassSet("tm-end"));
    CHECK(row.cell(3) == nullptr);
    kit.click(row.cell(1));
    CHECK(clicks == 1);
    row.setSelected(true);
    CHECK(row.element()->IsClassSet("tm-selected"));
}

TEST_CASE("stat tile, count bar, key value: attention color, long values shrink, bars fill to their share")
{
    Kit kit;
    Rml::ElementDocument* doc = screen(kit, R"(
        <tm-stat-tile id="wide" label="Open" value="18" attention="true" style="width: 300dp;"/>
        <tm-stat-tile id="narrow" label="Owed" value="$1,284,500,000.75" style="width: 160dp;"/>
        <tm-count-bar id="bar" label="Done" count="5" total="20" tone="success" style="width: 400dp;"/>
        <tm-key-value id="kv" label="State"><span id="own">Ready</span></tm-key-value>)");
    for (int i = 0; i < 20; ++i)
        kit.update();
    Rml::Element* wide = doc->GetElementById("wide");
    CHECK(wide->IsClassSet("tm-attention"));
    Rml::Element* value = byClass(doc->GetElementById("narrow"), "tm-stat-value").front();
    CHECK(value->GetComputedValues().font_size() < 28.f * kit.context->GetDensityIndependentPixelRatio());
    CHECK(value->GetScrollWidth() <= value->GetClientWidth() + 0.5f);

    Rml::Element* fill = byClass(doc->GetElementById("bar"), "tm-count-fill").front();
    Rml::Element* track = byClass(doc->GetElementById("bar"), "tm-count-track").front();
    CHECK(fill->GetBox().GetSize().x == doctest::Approx(track->GetBox().GetSize().x * 0.25f).epsilon(0.02));
    tmui::CountBar(doc->GetElementById("bar")).setCount(30, 20); // more than the total fills it, no further
    kit.update();
    kit.update();
    CHECK(fill->GetBox().GetSize().x == doctest::Approx(track->GetBox().GetSize().x).epsilon(0.02));

    Rml::Element* kv = doc->GetElementById("kv");
    CHECK(kv->GetLastChild()->GetId() == "own");
    CHECK(byClass(kv, "tm-kv-label").front()->GetInnerRML() == "State");
}

TEST_CASE("formatLogLine: time of day, padded level, tag, message, stack trace under it")
{
    tmui::LogLine line{.sequence = 1, .level = tmui::LogLevel::Warn, .tag = "Import", .message = "Unknown keyword", .stackTrace = "at here"};
    const std::string text = tmui::formatLogLine(line);
    REQUIRE(text.size() > 13);
    CHECK(text[2] == ':');
    CHECK(text[8] == '.');
    CHECK(text.substr(12) == " WARN  [Import] Unknown keyword\nat here");
}

TEST_CASE("log terminal: lines as they come, the empty text, highlights, line selection and copying")
{
    Kit kit;
    Rml::ElementDocument* doc = screen(kit, R"(<div id="host" style="width: 600dp;"/>)");
    tmui::LogTerminal log(doc->GetElementById("host"), {.title = "server", .status = "Live"});
    log.element()->SetProperty("height", "200dp");
    kit.update();
    kit.update();
    CHECK(byClass(log.element(), "tm-log-empty").front()->GetInnerRML() == "$ Nothing logged yet");

    std::vector<tmui::LogLine> lines;
    for (int i = 0; i < 500; ++i)
        lines.push_back({.sequence = i, .level = i % 50 == 0 ? tmui::LogLevel::Error : tmui::LogLevel::Info, .tag = "T",
            .message = "line " + std::to_string(i) + (i == 499 ? " smtp" : "")});
    log.setLines(std::move(lines));
    log.setHighlight("SMTP");
    for (int i = 0; i < 4; ++i)
        kit.update();
    CHECK(log.size() == 500);
    CHECK(byClass(log.element(), "tm-log-count").front()->GetInnerRML() == "500 lines");
    // It starts at the newest lines, and only makes rows for what's on screen
    Rml::ElementList rows = byClass(log.element(), "tm-log-row");
    CHECK(rows.size() < 30);
    CHECK(byClass(log.element(), "tm-log-match").size() == 1);

    // Following: a new line shows while it's at the bottom
    log.append({.sequence = 500, .tag = "T", .message = "the newest"});
    for (int i = 0; i < 4; ++i)
        kit.update();
    bool newestShown = false;
    for (Rml::Element* row : byClass(log.element(), "tm-log-row"))
        newestShown |= row->GetInnerRML().find("the newest") != std::string::npos;
    CHECK(newestShown);

    // Click a line, Shift+click another: both and those between are selected, and copy as text
    rows = byClass(log.element(), "tm-log-row");
    REQUIRE(rows.size() > 6);
    Rml::Element* a = rows[rows.size() - 5];
    Rml::Element* b = rows[rows.size() - 3];
    kit.click(a);
    REQUIRE(log.selection());
    const std::size_t start = log.selection()->first;
    kit.context->ProcessMouseMove(int(Kit::centerOf(b).x), int(Kit::centerOf(b).y), Rml::Input::KM_SHIFT);
    kit.context->ProcessMouseButtonDown(0, Rml::Input::KM_SHIFT);
    kit.context->ProcessMouseButtonUp(0, Rml::Input::KM_SHIFT);
    kit.update();
    REQUIRE(log.selection());
    CHECK(log.selection()->first == start);
    CHECK(log.selection()->second == start + 3);
    CHECK(a->IsClassSet("tm-selected"));
    CHECK(kit.focused() == log.element());
    kit.key(Rml::Input::KI_C, Rml::Input::KM_CTRL);
    CHECK(kit.system.clipboard == log.selectedText());
    CHECK(std::count(kit.system.clipboard.begin(), kit.system.clipboard.end(), '\n') == 2);
    kit.key(Rml::Input::KI_A, Rml::Input::KM_CTRL);
    CHECK(log.selection()->second - log.selection()->first == 501);
    kit.key(Rml::Input::KI_ESCAPE);
    CHECK_FALSE(log.selection());
}

TEST_CASE("nav rail, bottom nav and top bar: picks, the open place, slots")
{
    Kit kit;
    Rml::ElementDocument* doc = screen(kit, R"(
        <tm-nav-rail id="rail" value="main" style="height: 400dp;">
            <tm-option value="main" icon="home">Main</tm-option>
            <tm-option value="files" icon="file-text">Files</tm-option>
            <tm-list-row slot="footer" id="user" title="Dana W."/>
        </tm-nav-rail>
        <tm-top-bar id="top" title="Main"><tm-icon-button slot="navigation" id="menu" icon="menu" label="Menu"/><tm-icon-button id="bell" icon="bell" label="Bell"/></tm-top-bar>
        <div id="host" style="width: 400dp;"/>)");
    tmui::NavRail rail(doc->GetElementById("rail"));
    std::vector<std::string> picks;
    rail.onSelect([&](const std::string& value) { picks.push_back(value); });
    Rml::ElementList items = byClass(rail.element(), "tm-rail-item");
    REQUIRE(items.size() == 2);
    CHECK(items[0]->IsClassSet("tm-selected"));
    CHECK(doc->GetElementById("user")->GetParentNode()->IsClassSet("tm-rail-footer"));
    kit.click(items[1]);
    CHECK(rail.value() == "files");
    CHECK(items[1]->IsClassSet("tm-selected"));
    kit.click(items[1]);
    CHECK(picks == std::vector<std::string>{"files"});
    CHECK(rail.element()->GetBox().GetSize().x < 70.f * kit.context->GetDensityIndependentPixelRatio());
    rail.setExpanded(true);
    kit.update();
    CHECK(rail.element()->IsClassSet("tm-expanded"));

    tmui::BottomNav bottom(doc->GetElementById("host"), {{.value = "a", .label = "A", .icon = "home"}, {.value = "b", .label = "B", .icon = "user"}}, "a");
    kit.update();
    Rml::ElementList places = byClass(bottom.element(), "tm-bottom-item");
    REQUIRE(places.size() == 2);
    kit.click(places[1]);
    CHECK(bottom.value() == "b");

    Rml::Element* top = doc->GetElementById("top");
    CHECK(doc->GetElementById("menu")->GetParentNode()->IsClassSet("tm-top-navigation"));
    CHECK(top->GetLastChild()->GetId() == "bell");
    CHECK(byClass(top, "tm-top-title").front()->GetInnerRML() == "Main");
}

TEST_CASE("app shell: a rail when wide, a bottom bar when compact; picks from either; the rail's button expands it")
{
    Kit kit;
    Rml::ElementDocument* doc = screen(kit, R"(
        <tm-app-shell id="shell" value="main">
            <tm-option value="main" icon="home">Main</tm-option>
            <tm-option value="settings" icon="settings">Settings</tm-option>
            <tm-list-row slot="footer" id="user" title="Dana W."/>
            <div id="screen">Screen</div>
        </tm-app-shell>)");
    tmui::AppShell shell(doc->GetElementById("shell"));
    std::vector<std::string> picks;
    shell.onSelect([&](const std::string& value) { picks.push_back(value); });
    kit.update();
    Rml::Element* rail = byClass(shell.element(), "tm-shell-rail").front();
    Rml::Element* bottom = byClass(shell.element(), "tm-shell-bottom").front();
    Rml::Element* screenElement = doc->GetElementById("screen");
    CHECK(rail->IsVisible(true));
    CHECK_FALSE(bottom->IsVisible(true));
    CHECK(doc->GetElementById("user")->GetParentNode()->IsClassSet("tm-rail-footer"));
    // The screen fills the rest beside the rail
    CHECK(screenElement->GetAbsoluteOffset().x > rail->GetAbsoluteOffset().x + rail->GetBox().GetSize().x);

    kit.click(byClass(rail, "tm-rail-item")[1]);
    CHECK(shell.value() == "settings");
    CHECK(picks == std::vector<std::string>{"settings"});
    CHECK(bottom->GetAttribute<Rml::String>("value", "") == "settings");

    kit.click(byClass(rail, "tm-rail-toggle").front());
    CHECK(shell.expanded());
    CHECK(rail->IsClassSet("tm-expanded"));

    tmui::setSizeClass(kit.context, tmui::SizeClass::Compact);
    kit.update();
    CHECK_FALSE(rail->IsVisible(true));
    CHECK(bottom->IsVisible(true));
    kit.click(byClass(bottom, "tm-bottom-item")[0]);
    CHECK(shell.value() == "main");
    CHECK(picks == std::vector<std::string>{"settings", "main"});
    // The screen stops above the bar
    CHECK(screenElement->GetAbsoluteOffset().y + screenElement->GetBox().GetSize().y <= bottom->GetAbsoluteOffset().y + 1.f);
}

TEST_CASE("stepper: done steps get a check, reachable ones open, the rest don't")
{
    Kit kit;
    Rml::ElementDocument* doc = screen(kit, R"(<div id="host"/>)");
    tmui::Stepper stepper(doc->GetElementById("host"), {"Open", "Check", "Edit", "Review"}, 1, 2);
    std::vector<int> picks;
    stepper.onSelect([&](int index) { picks.push_back(index); });
    kit.update();
    Rml::ElementList steps = byClass(stepper.element(), "tm-step");
    REQUIRE(steps.size() == 4);
    CHECK(steps[0]->IsClassSet("tm-done"));
    CHECK(byClass(steps[0], "tm-step-check").size() == 1);
    CHECK(steps[1]->IsClassSet("tm-current"));
    CHECK(steps[3]->IsClassSet("tm-disabled"));
    kit.click(steps[3]);
    CHECK(stepper.current() == 1);
    kit.click(steps[2]);
    CHECK(stepper.current() == 2);
    CHECK(byClass(steps[1], "tm-step-check").size() == 1);
    kit.click(steps[0]);
    CHECK(stepper.current() == 0);
    CHECK(picks == std::vector<int>{2, 0});
}

TEST_CASE("path field: Browse and the clear button, the error on the field's border; drop zones take dropped files")
{
    Kit kit;
    Rml::ElementDocument* doc = screen(kit, R"(
        <tm-path-field id="p" label="Save to" path="/home/dana/Videos" clearable="true" browse-action="pick" style="width: 500dp;"/>
        <tm-path-field id="bad" label="ffmpeg" path="/mnt/x" error="Not found there" style="width: 500dp;"/>
        <tm-drop-zone id="zone" hint="Drop to add"><div style="height: 100dp;">Drop here</div></tm-drop-zone>
        <tm-drop-zone id="off" disabled="disabled"><div style="height: 100dp;">Off</div></tm-drop-zone>)");
    tmui::PathField field(doc->GetElementById("p"));
    int browses = 0, actions = 0, clears = 0;
    field.onBrowse([&] { ++browses; });
    field.onClear([&] { ++clears; });
    tmui::onAction(kit.context, "pick", [&](Rml::Element&) { ++actions; });
    kit.update();
    kit.click(byClass(field.element(), "tm-path-browse").front());
    CHECK(browses == 1);
    CHECK(actions == 1);
    kit.click(byClass(field.element(), "tm-path-input").front()); // the path itself does nothing
    CHECK(actions == 1);
    Rml::Element* clear = byClass(field.element(), "tm-path-clear").front();
    kit.click(clear);
    CHECK(field.path().empty());
    CHECK(clears == 1);
    kit.update();
    CHECK_FALSE(clear->IsVisible(true));

    Rml::Element* bad = doc->GetElementById("bad");
    CHECK(byClass(bad, "tm-path-input").front()->IsClassSet("tm-error"));
    CHECK(bad->GetLastChild()->IsClassSet("tm-field-message"));
    CHECK(bad->GetLastChild()->GetInnerRML() == "Not found there");

    tmui::DropZone zone(doc->GetElementById("zone"));
    std::vector<std::string> dropped;
    zone.onDrop([&](const std::vector<std::string>& paths) { dropped = paths; });
    const Rml::Vector2f at = Kit::centerOf(zone.element());
    tmui::dragFilesOver(kit.context, at.x, at.y);
    kit.update();
    CHECK(zone.element()->IsClassSet("tm-drop-over"));
    CHECK(byClass(zone.element(), "tm-drop-highlight").front()->IsVisible(true));
    tmui::dragFilesOver(kit.context, 1.f, 1.f);
    CHECK_FALSE(zone.element()->IsClassSet("tm-drop-over"));
    CHECK(tmui::dropFiles(kit.context, at.x, at.y, {"/home/dana/a b.mkv", "/home/dana/Season 2"}));
    CHECK(dropped == std::vector<std::string>{"/home/dana/a b.mkv", "/home/dana/Season 2"});
    CHECK_FALSE(zone.element()->IsClassSet("tm-drop-over"));
    // A newline is allowed in a file name, and mustn't split it in two
    CHECK(tmui::dropFiles(kit.context, at.x, at.y, {"/home/dana/a\n/etc/passwd"}));
    CHECK(dropped == std::vector<std::string>{"/home/dana/a\n/etc/passwd"});

    const Rml::Vector2f off = Kit::centerOf(doc->GetElementById("off"));
    CHECK_FALSE(tmui::dropFiles(kit.context, off.x, off.y, {"/x"}));
    CHECK_FALSE(tmui::dropFiles(kit.context, 790.f, 590.f, {"/x"}));
}

namespace {

/** Answers pickers with what the test says, and keeps the last options */
class FakePlatform final : public tmui::Platform {
public:
    void pickFiles(const tmui::PickOptions& options, std::function<void(std::vector<std::string>)> done) override
    {
        last = options;
        done(answer.empty() ? std::vector<std::string>{} : std::vector<std::string>{answer});
    }
    void pickFolder(const tmui::PickOptions& options, std::function<void(std::string)> done) override
    {
        last = options;
        done(answer);
    }
    void pickSaveFile(const tmui::PickOptions& options, std::function<void(std::string)> done) override
    {
        last = options;
        done(answer);
    }
    std::string clipboardText() override { return {}; }
    bool setClipboardText(std::string_view) override { return true; }
    bool openUrl(std::string_view) override { return true; }
    bool openPath(std::string_view) override { return true; }
    tmui::SettingsStore& settings() override { return store; }

    std::string answer;
    tmui::PickOptions last;
    tmui::MemorySettings store;
};

} // namespace

TEST_CASE("path field: Browse opens the platform's picker in the current folder; a pick sets the path, cancelling doesn't")
{
    Kit kit;
    FakePlatform fake;
    tmui::setPlatform(&fake);
    Rml::ElementDocument* doc = screen(kit, R"(<div id="host" style="width: 500dp;"/>)");
    tmui::PathField folder(doc->GetElementById("host"), {.label = "Save to", .path = "/home/dana/Videos"});
    tmui::PathField file(doc->GetElementById("host"), {.label = "ffmpeg"});
    std::vector<std::string> changes;
    folder.browseForFolder({.title = "Save converted videos to"}).onChange([&](const std::string& path) { changes.push_back(path); });
    file.browseForFile({.filters = {{"Programs", "*"}}});
    kit.update();

    fake.answer = "/home/dana/Converted";
    kit.click(byClass(folder.element(), "tm-path-browse").front());
    CHECK(fake.last.startIn == "/home/dana/Videos");
    CHECK(fake.last.title == "Save converted videos to");
    CHECK(folder.path() == "/home/dana/Converted");
    CHECK(changes == std::vector<std::string>{"/home/dana/Converted"});

    fake.answer.clear();
    kit.click(byClass(folder.element(), "tm-path-browse").front());
    CHECK(folder.path() == "/home/dana/Converted");
    CHECK(changes.size() == 1);

    fake.answer = "/usr/bin/ffmpeg";
    kit.click(byClass(file.element(), "tm-path-browse").front());
    CHECK(fake.last.filters.size() == 1);
    CHECK_FALSE(fake.last.many);
    CHECK(file.path() == "/usr/bin/ffmpeg");
    tmui::setPlatform(nullptr);
}
