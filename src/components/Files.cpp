#include "tmui/components/Files.hpp"

#include "KitElement.hpp"
#include "tmui/Kit.hpp"

#include <RmlUi/Core.h>

#include <unordered_map>

namespace tmui {

namespace detail {

namespace {

void setText(Rml::Element* element, std::string_view text)
{
    if (!element)
        return;
    element->SetInnerRML(escapeRml(text));
    if (text.empty())
        element->SetProperty("display", "none");
    else
        element->RemoveProperty("display");
}

/** The element or the nearest parent with [cls], up to [stop] */
Rml::Element* closest(Rml::Element* element, const char* cls, const Rml::Element* stop)
{
    for (Rml::Element* e = element; e && e != stop; e = e->GetParentNode())
        if (e->IsClassSet(cls))
            return e;
    return nullptr;
}

/**
 * <tm-path-field label placeholder supporting error path browse-text clearable browse-action clear-action disabled>:
 * the label, a read only field with the path (and an × to clear it), Browse, then the help or error
 */
class ElementPathField final : public KitElement {
public:
    explicit ElementPathField(const Rml::String& tag) : KitElement(tag)
    {
        // The actions are on the buttons, so clicking the path runs neither
        SetClass("tm-action-forwarded", true);
        listen(this, Rml::EventId::Click, [this](Rml::Event& event) {
            if (closest(event.GetTargetElement(), "tm-path-clear", this) && !flag(this, "disabled")) {
                SetAttribute("path", Rml::String());
                DispatchEvent(Rml::EventId::Change, {{"value", Rml::Variant(Rml::String())}});
            }
        });
    }

protected:
    Names watched() const override
    {
        static constexpr const char* names[] = {"clearable"};
        return names;
    }

    void build() override
    {
        label_ = generated("p", "tm-field-label");
        Rml::Element* row = generated("div", "tm-path-row");
        Rml::Element* holder = addElement(row, "div", "tm-path-holder");
        field_ = addElement(holder, "tm-field", "tm-path-input");
        field_->SetAttribute("readonly", Rml::String("readonly"));
        clear_ = nullptr;
        if (flag(this, "clearable")) {
            clear_ = addElement(holder, "tm-icon-button", "tm-path-clear");
            clear_->SetAttribute("icon", Rml::String("x"));
            clear_->SetAttribute("size", Rml::String("small"));
            clear_->SetAttribute("label", Rml::String("Clear"));
            field_->SetClass("tm-has-clear", true);
        }
        browse_ = addElement(row, "tm-button", "tm-path-browse");
        browse_->SetAttribute("variant", Rml::String("secondary"));
        browseText_ = addText(browse_, "Browse");
        message_ = generated("p", "tm-field-message");
    }

    void sync() override
    {
        const std::string error = attribute(this, "error");
        const bool disabled = flag(this, "disabled");
        const std::string path = attribute(this, "path");
        SetClass("tm-error", !error.empty());
        setText(label_, attribute(this, "label"));
        field_->SetAttribute("value", path);
        field_->SetAttribute("placeholder", attribute(this, "placeholder"));
        // Turns the border red; the message itself is below
        if (error.empty())
            field_->RemoveAttribute("error");
        else
            field_->SetAttribute("error", Rml::String(" "));
        setFlag(field_, "disabled", disabled);
        if (clear_) {
            clear_->SetProperty("display", path.empty() || disabled ? "none" : "inline-block");
            copyAction("clear-action", clear_);
        }
        setFlag(browse_, "disabled", disabled);
        copyAction("browse-action", browse_);
        if (auto* text = rmlui_dynamic_cast<Rml::ElementText*>(browseText_))
            text->SetText(attribute(this, "browse-text", "Browse"));
        setText(message_, error.empty() ? attribute(this, "supporting") : error);
    }

private:
    void copyAction(const char* name, Rml::Element* button)
    {
        const std::string action = attribute(this, name);
        if (action.empty())
            button->RemoveAttribute("action");
        else
            button->SetAttribute("action", action);
    }

    Rml::Element* label_ = nullptr;
    Rml::Element* field_ = nullptr;
    Rml::Element* clear_ = nullptr;
    Rml::Element* browse_ = nullptr;
    Rml::Element* browseText_ = nullptr;
    Rml::Element* message_ = nullptr;
};

/** <tm-drop-zone hint disabled>: its content, and over it the highlight while files are dragged over */
class ElementDropZone final : public KitElement {
public:
    explicit ElementDropZone(const Rml::String& tag) : KitElement(tag) { SetClass("tm-drop-target", true); }

protected:
    Names watched() const override { return {}; }

    void build() override
    {
        Rml::Element* highlight = generated("div", "tm-drop-highlight", true);
        hint_ = addElement(highlight, "p", "tm-drop-hint");
    }

    void sync() override
    {
        if (hint_)
            hint_->SetInnerRML(escapeRml(attribute(this, "hint", "Drop to add")));
    }

private:
    Rml::Element* hint_ = nullptr;
};

Rml::EventId dropEvent()
{
    static const Rml::EventId id = Rml::RegisterEventType("tmdrop", false, true, Rml::DefaultActionPhase::None);
    return id;
}

/** The drop zone highlighted in each context */
std::unordered_map<const Rml::Context*, Rml::ObserverPtr<Rml::Element>>& hovered()
{
    static std::unordered_map<const Rml::Context*, Rml::ObserverPtr<Rml::Element>> zones;
    return zones;
}

Rml::Element* zoneAt(Rml::Context* context, float x, float y)
{
    Rml::Element* zone = closest(context->GetElementAtPoint({x, y}), "tm-drop-target", nullptr);
    return zone && !isDisabled(zone) ? zone : nullptr;
}

void highlight(Rml::Context* context, Rml::Element* zone)
{
    Rml::ObserverPtr<Rml::Element>& current = hovered()[context];
    if (current.get() == zone)
        return;
    if (Rml::Element* old = current.get())
        old->SetClass("tm-drop-over", false);
    current = zone ? zone->GetObserverPtr() : Rml::ObserverPtr<Rml::Element>();
    if (zone)
        zone->SetClass("tm-drop-over", true);
}

} // namespace

void registerFiles()
{
    static Rml::ElementInstancerGeneric<ElementPathField> pathField;
    static Rml::ElementInstancerGeneric<ElementDropZone> dropZone;
    Rml::Factory::RegisterElementInstancer("tm-path-field", &pathField);
    Rml::Factory::RegisterElementInstancer("tm-drop-zone", &dropZone);
}

} // namespace detail

// --- PathField ---

PathField::PathField(Rml::Element* parent, const PathFieldOptions& options) : Component(create(parent, "tm-path-field"))
{
    if (!element_)
        return;
    auto set = [this](const char* name, const std::string& value) {
        if (!value.empty())
            setAttribute(name, value);
    };
    set("label", options.label);
    set("placeholder", options.placeholder);
    set("supporting", options.supportingText);
    set("error", options.error);
    set("path", options.path);
    set("browse-text", options.browseText);
    if (options.clearable)
        setAttribute("clearable", "true");
    setDisabled(options.disabled);
}

std::string PathField::path() const
{
    return element_ ? detail::attribute(element_, "path") : std::string();
}

PathField& PathField::setPath(std::string_view path)
{
    setAttribute("path", path);
    return *this;
}

PathField& PathField::setError(std::string_view error)
{
    setAttribute("error", error);
    return *this;
}

PathField& PathField::setDisabled(bool disabled)
{
    if (element_)
        detail::setFlag(element_, "disabled", disabled);
    return *this;
}

PathField& PathField::onBrowse(std::function<void()> handler)
{
    if (!element_ || !handler)
        return *this;
    listen(element_, Rml::EventId::Click, [element = element_, handler = std::move(handler)](Rml::Event& event) {
        if (Rml::Element* browse = detail::closest(event.GetTargetElement(), "tm-path-browse", element); browse && !isDisabled(browse))
            handler();
    });
    return *this;
}

PathField& PathField::onClear(std::function<void()> handler)
{
    if (!element_ || !handler)
        return *this;
    listen(element_, Rml::EventId::Change, [element = element_, handler = std::move(handler)](Rml::Event& event) {
        if (event.GetTargetElement() == element && event.GetParameter<Rml::String>("value", "x").empty())
            handler();
    });
    return *this;
}

// --- DropZone ---

DropZone::DropZone(Rml::Element* parent, std::string_view hint) : Component(create(parent, "tm-drop-zone"))
{
    setAttribute("hint", hint);
}

DropZone& DropZone::setDisabled(bool disabled)
{
    if (element_)
        detail::setFlag(element_, "disabled", disabled);
    return *this;
}

DropZone& DropZone::onDrop(std::function<void(const std::vector<std::string>& paths)> handler)
{
    if (!element_ || !handler)
        return *this;
    listen(element_, detail::dropEvent(), [element = element_, handler = std::move(handler)](Rml::Event& event) {
        if (event.GetTargetElement() != element)
            return; // an inner drop zone's
        std::vector<std::string> paths;
        const Rml::String joined = event.GetParameter<Rml::String>("paths", "");
        std::size_t from = 0;
        while (from <= joined.size()) {
            const std::size_t end = std::min(joined.find('\n', from), joined.size());
            if (end > from)
                paths.push_back(joined.substr(from, end - from));
            from = end + 1;
        }
        if (!paths.empty())
            handler(paths);
    });
    return *this;
}

void dragFilesOver(Rml::Context* context, float x, float y)
{
    if (context)
        detail::highlight(context, detail::zoneAt(context, x, y));
}

void dragFilesEnd(Rml::Context* context)
{
    if (context)
        detail::highlight(context, nullptr);
}

bool dropFiles(Rml::Context* context, float x, float y, const std::vector<std::string>& paths)
{
    if (!context)
        return false;
    detail::highlight(context, nullptr);
    Rml::Element* zone = detail::zoneAt(context, x, y);
    if (!zone || paths.empty())
        return false;
    std::string joined;
    for (const std::string& path : paths) {
        if (!joined.empty())
            joined += '\n';
        joined += path;
    }
    zone->DispatchEvent(detail::dropEvent(), {{"paths", Rml::Variant(joined)}, {"count", Rml::Variant(int(paths.size()))}});
    return true;
}

} // namespace tmui
