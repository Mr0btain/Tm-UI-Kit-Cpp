#include "tmui/components/Data.hpp"

#include "KitElement.hpp"
#include "tmui/Kit.hpp"

#include <RmlUi/Core.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <map>

namespace tmui {

namespace detail {

namespace {

float dpRatio(const Rml::Element* element)
{
    const Rml::Context* context = element->GetContext();
    return context ? context->GetDensityIndependentPixelRatio() : 1.f;
}

std::string dp(float value)
{
    char text[32];
    std::snprintf(text, sizeof(text), "%.2fdp", double(value));
    return text;
}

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

} // namespace

/**
 * <tm-lazy-column>: a scroll container holding a spacer as tall as all the rows, and elements only for the rows on
 * screen (plus a few either side), each placed at its row's offset
 */
class ElementLazyColumn final : public Rml::Element {
public:
    RMLUI_RTTI_DeclareWithParent(ElementLazyColumn, Rml::Element)
    using Rml::Element::Element;

    void setRows(std::size_t count, LazyColumn::Height height, LazyColumn::Render render)
    {
        height_ = std::move(height);
        render_ = std::move(render);
        count_ = count;
        measure();
        refresh();
    }

    void setCount(std::size_t count)
    {
        const bool follow = stick_ && atEnd();
        count_ = count;
        measure();
        refresh();
        if (follow)
            scrollToEnd();
    }

    void setStick(bool stick) { stick_ = stick; }

    void refresh()
    {
        for (auto& [index, row] : rows_)
            RemoveChild(row);
        rows_.clear();
        dirty_ = true;
        requestUpdate();
    }

    /** Fills the rows on screen again, keeping their elements (classes set by the caller survive) */
    void forEachShown(const std::function<void(Rml::Element*, std::size_t)>& action) const
    {
        for (const auto& [index, row] : rows_)
            action(row, index);
    }

    void scrollToIndex(std::size_t index)
    {
        pendingOffset_ = index < count_ ? offsets_[index] : offsets_.back();
        requestUpdate();
        DirtyLayout();
    }

    void scrollToEnd()
    {
        pendingOffset_ = -1.f;
        requestUpdate();
        DirtyLayout();
    }

    bool atEnd() { return GetScrollTop() + GetClientHeight() >= GetScrollHeight() - 2.f; }

    std::size_t count() const { return count_; }

    std::pair<std::size_t, std::size_t> shown() const
    {
        if (rows_.empty())
            return {0, 0};
        return {rows_.begin()->first, rows_.rbegin()->first + 1};
    }

    /** The row at [y] dp from the top of the content */
    std::optional<std::size_t> rowAt(float y) const
    {
        if (count_ == 0 || y < 0 || y >= offsets_.back())
            return std::nullopt;
        const auto it = std::upper_bound(offsets_.begin(), offsets_.end(), y);
        return std::size_t(it - offsets_.begin()) - 1;
    }

protected:
    void OnUpdate() override
    {
        Rml::Element::OnUpdate();
        const float ratio = dpRatio(this);
        const float top = GetScrollTop() / ratio;
        const float height = GetClientHeight() / ratio;
        if (dirty_ || top != lastTop_ || height != lastHeight_)
            place(top, height);
    }

    void OnLayout() override
    {
        Rml::Element::OnLayout();
        if (pendingOffset_) {
            const float offset = *pendingOffset_;
            pendingOffset_.reset();
            SetScrollTop(offset < 0 ? GetScrollHeight() : offset * dpRatio(this));
            dirty_ = true;
            requestUpdate();
        } else if (GetClientHeight() / dpRatio(this) != lastHeight_) {
            dirty_ = true;
            requestUpdate();
        }
    }

private:
    void requestUpdate()
    {
        if (Rml::Context* context = GetContext())
            context->RequestNextUpdate(0);
    }

    void measure()
    {
        offsets_.assign(count_ + 1, 0.f);
        for (std::size_t i = 0; i < count_; ++i)
            offsets_[i + 1] = offsets_[i] + (height_ ? std::max(0.f, height_(i)) : 0.f);
        if (!spacer_)
            spacer_ = addElement(this, "div", "tm-lazy-spacer");
        spacer_->SetProperty("height", dp(offsets_.back()));
    }

    void place(float top, float height)
    {
        if (height <= 0.f || !render_) {
            dirty_ = true;
            return;
        }
        dirty_ = false;
        lastTop_ = top;
        lastHeight_ = height;
        constexpr std::size_t extra = 4;
        std::size_t first = 0, last = 0;
        if (count_ > 0) {
            first = rowAt(std::max(0.f, top)).value_or(count_ - 1);
            last = rowAt(top + height).value_or(count_ - 1) + 1;
            first = first > extra ? first - extra : 0;
            last = std::min(count_, last + extra);
        }
        for (auto it = rows_.begin(); it != rows_.end();) {
            if (it->first < first || it->first >= last) {
                RemoveChild(it->second);
                it = rows_.erase(it);
            } else {
                ++it;
            }
        }
        for (std::size_t i = first; i < last; ++i) {
            if (rows_.count(i))
                continue;
            Rml::Element* row = addElement(this, "div", "tm-lazy-row");
            row->SetProperty("top", dp(offsets_[i]));
            row->SetProperty("height", dp(offsets_[i + 1] - offsets_[i]));
            rows_[i] = row;
            render_(row, i);
        }
    }

    LazyColumn::Height height_;
    LazyColumn::Render render_;
    std::size_t count_ = 0;
    std::vector<float> offsets_{0.f};
    std::map<std::size_t, Rml::Element*> rows_;
    Rml::Element* spacer_ = nullptr;
    std::optional<float> pendingOffset_;
    bool stick_ = false;
    bool dirty_ = true;
    float lastTop_ = -1.f;
    float lastHeight_ = -1.f;
};

RMLUI_RTTI_Define(ElementLazyColumn)

ElementLazyColumn* asLazy(Rml::Element* element)
{
    return element ? rmlui_dynamic_cast<ElementLazyColumn*>(element) : nullptr;
}

namespace {

/** <tm-stat-tile label value icon caption attention>: label row, a big number that shrinks to fit, a caption */
class ElementStatTile final : public KitElement {
public:
    using KitElement::KitElement;

protected:
    Names watched() const override
    {
        static constexpr const char* names[] = {"icon"};
        return names;
    }

    void build() override
    {
        generated("div", "tm-tint");
        Rml::Element* head = generated("div", "tm-stat-head");
        if (const std::string icon = attribute(this, "icon"); !icon.empty())
            addIcon(head, icon, "tm-icon tm-stat-icon");
        label_ = addElement(head, "p", "tm-stat-label");
        value_ = generated("p", "tm-stat-value");
        caption_ = generated("p", "tm-stat-caption");
    }

    void sync() override
    {
        setText(label_, attribute(this, "label"));
        const std::string value = attribute(this, "value");
        if (value != shownValue_) {
            shownValue_ = value;
            setText(value_, value);
            fit(true);
        }
        setText(caption_, attribute(this, "caption"));
        SetClass("tm-attention", flag(this, "attention"));
        SetClass("tm-clickable", flag(this, "clickable") || GetAttribute("action"));
    }

    void OnLayout() override
    {
        KitElement::OnLayout();
        const float width = GetBox().GetSize(Rml::BoxArea::Content).x;
        if (value_ && width != lastWidth_) {
            lastWidth_ = width;
            fit(true);
        }
    }

    void OnUpdate() override
    {
        KitElement::OnUpdate();
        // Shrinks long amounts to fit narrow tiles instead of cutting them off, in 2dp steps down to 14dp. Each
        // step is checked against the layout after the last one, a frame later
        if (value_ && lastWidth_ >= 0.f && value_->GetScrollWidth() > value_->GetClientWidth() + 0.5f && size_ > 14) {
            size_ -= 2;
            value_->SetProperty("font-size", std::to_string(size_) + "dp");
            value_->SetProperty("line-height", std::to_string(size_ + 6) + "dp");
            if (Rml::Context* context = GetContext())
                context->RequestNextUpdate(0);
        }
    }

private:
    void fit(bool reset)
    {
        if (!reset || !value_)
            return;
        size_ = 28;
        value_->RemoveProperty("font-size");
        value_->RemoveProperty("line-height");
        if (Rml::Context* context = GetContext())
            context->RequestNextUpdate(0);
    }

    Rml::Element* label_ = nullptr;
    Rml::Element* value_ = nullptr;
    Rml::Element* caption_ = nullptr;
    std::string shownValue_;
    float lastWidth_ = -1.f;
    int size_ = 28;
};

/** <tm-count-bar label count total tone>: the label, a bar filled count/total, the count */
class ElementCountBar final : public KitElement {
public:
    using KitElement::KitElement;

protected:
    Names watched() const override { return {}; }

    void build() override
    {
        label_ = generated("p", "tm-count-label");
        fill_ = addElement(generated("div", "tm-count-track"), "div", "tm-count-fill");
        count_ = generated("p", "tm-count-value");
    }

    void sync() override
    {
        setText(label_, attribute(this, "label"));
        const double count = std::strtod(attribute(this, "count", "0").c_str(), nullptr);
        const double total = std::strtod(attribute(this, "total", "0").c_str(), nullptr);
        const double fraction = total > 0 ? std::clamp(count / total, 0.0, 1.0) : 0.0;
        char width[32];
        std::snprintf(width, sizeof(width), "%.3f%%", fraction * 100.0);
        fill_->SetProperty("width", width);
        setText(count_, attribute(this, "count", "0"));
    }

private:
    Rml::Element* label_ = nullptr;
    Rml::Element* fill_ = nullptr;
    Rml::Element* count_ = nullptr;
};

/** <tm-key-value label value numeric>: label on the left, value (or the element's own children) on the right */
class ElementKeyValue final : public KitElement {
public:
    using KitElement::KitElement;

protected:
    Names watched() const override { return {}; }

    void build() override
    {
        label_ = generated("p", "tm-kv-label");
        value_ = generated("p", "tm-kv-value");
    }

    void sync() override
    {
        setText(label_, attribute(this, "label"));
        setText(value_, attribute(this, "value"));
        value_->SetClass("tm-numeric", flag(this, "numeric"));
    }

private:
    Rml::Element* label_ = nullptr;
    Rml::Element* value_ = nullptr;
};

constexpr float logLineHeight = 18.f;
/** The rows' margin-top in tm-components.rcss (.tm-log-body .tm-lazy-row) */
constexpr float logTopGap = 8.f;

int lineCount(const LogLine& line)
{
    int lines = 1 + int(std::count(line.message.begin(), line.message.end(), '\n'));
    if (!line.stackTrace.empty())
        lines += 1 + int(std::count(line.stackTrace.begin(), line.stackTrace.end(), '\n'));
    return lines;
}

std::string timeOfDay(std::chrono::system_clock::time_point time)
{
    const auto since = time.time_since_epoch();
    const std::time_t seconds = std::time_t(std::chrono::duration_cast<std::chrono::seconds>(since).count());
    const int millis = int(std::chrono::duration_cast<std::chrono::milliseconds>(since).count() % 1000);
    std::tm local{};
#if defined(_WIN32)
    localtime_s(&local, &seconds);
#else
    localtime_r(&seconds, &local);
#endif
    char text[16];
    std::snprintf(text, sizeof(text), "%02d:%02d:%02d.%03d", local.tm_hour, local.tm_min, local.tm_sec, millis < 0 ? 0 : millis);
    return text;
}

std::string paddedLevel(LogLevel level)
{
    std::string text = toString(level);
    text.resize(5, ' ');
    return text;
}

const char* levelClass(LogLevel level)
{
    switch (level) {
    case LogLevel::Error: return "tm-log-error";
    case LogLevel::Warn: return "tm-log-warn";
    case LogLevel::Debug: return "tm-log-debug";
    default: return "tm-log-info";
    }
}

/** [text] as RML with each case-insensitive match of [query] marked (ASCII case folding, like findMatches) */
std::string marked(std::string_view text, std::string_view query)
{
    if (query.empty())
        return escapeRml(text);
    auto lower = [](char c) { return char(c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c); };
    std::string rml;
    std::size_t from = 0;
    for (std::size_t i = 0; i + query.size() <= text.size();) {
        bool match = true;
        for (std::size_t j = 0; j < query.size() && match; ++j)
            match = lower(text[i + j]) == lower(query[j]);
        if (match) {
            rml += escapeRml(text.substr(from, i - from));
            rml += "<span class=\"tm-log-match\">" + escapeRml(text.substr(i, query.size())) + "</span>";
            i += query.size();
            from = i;
        } else {
            ++i;
        }
    }
    return rml + escapeRml(text.substr(from));
}

/** <tm-log-terminal title status live highlight empty-text>: the bar, then a lazy column of the lines */
class ElementLogTerminal final : public KitElement {
public:
    RMLUI_RTTI_DeclareWithParent(ElementLogTerminal, KitElement)

    explicit ElementLogTerminal(const Rml::String& tag) : KitElement(tag)
    {
        listen(this, Rml::EventId::Keydown, [this](Rml::Event& event) { key(event); });
    }

    std::vector<LogLine> lines;

    void linesChanged(bool appendedOnly)
    {
        if (!appendedOnly)
            selection_.reset();
        if (ElementLazyColumn* body = asLazy(body_)) {
            body->setCount(lines.size());
            updateEmpty();
        }
        updateCount();
    }

    std::optional<std::pair<std::size_t, std::size_t>> selection() const
    {
        if (!selection_ || lines.empty())
            return std::nullopt;
        const auto [a, b] = *selection_;
        const std::size_t last = std::min(std::max(a, b), lines.size() - 1);
        return std::pair{std::min(a, b), last + 1};
    }

    std::string selectedText() const
    {
        const auto range = selection();
        if (!range)
            return {};
        std::string text;
        for (std::size_t i = range->first; i < range->second; ++i) {
            if (!text.empty())
                text += '\n';
            text += formatLogLine(lines[i]);
        }
        return text;
    }

    bool copy() const
    {
        const std::string text = selectedText();
        Rml::SystemInterface* system = Rml::GetSystemInterface();
        if (text.empty() || !system)
            return false;
        system->SetClipboardText(text);
        return true;
    }

protected:
    Names watched() const override { return {}; }

    void build() override
    {
        Rml::Element* bar = generated("div", "tm-log-bar");
        for (const char* tone : {"danger", "warning", "success"}) {
            Rml::Element* dot = addElement(bar, "span", "tm-log-light");
            dot->SetAttribute("tone", Rml::String(tone));
        }
        title_ = addElement(bar, "span", "tm-log-title");
        statusDot_ = addElement(bar, "span", "tm-log-status-dot");
        status_ = addElement(bar, "span", "tm-log-status");
        count_ = addElement(bar, "span", "tm-log-count");

        Rml::Element* frame = generated("div", "tm-log-frame");
        empty_ = addElement(frame, "p", "tm-log-empty");
        body_ = addElement(frame, "tm-lazy-column", "tm-log-body");
        if (ElementLazyColumn* body = asLazy(body_)) {
            body->setStick(true);
            body->setRows(
                lines.size(), [this](std::size_t i) { return i < lines.size() ? logLineHeight * float(lineCount(lines[i])) : 0.f; },
                [this](Rml::Element* row, std::size_t i) { render(row, i); });
            body->scrollToEnd();
        }
        listen(body_, Rml::EventId::Mousedown, [this](Rml::Event& event) { press(event); });
        listen(body_, Rml::EventId::Drag, [this](Rml::Event& event) { drag(event); });
    }

    void sync() override
    {
        setText(title_, attribute(this, "title", "log"));
        const std::string status = attribute(this, "status");
        setText(status_, status);
        statusDot_->SetProperty("display", status.empty() ? "none" : "inline-block");
        SetClass("tm-live", attribute(this, "live", "true") != "false");
        const std::string highlight = attribute(this, "highlight");
        if (highlight != highlight_) {
            highlight_ = highlight;
            if (ElementLazyColumn* body = asLazy(body_))
                body->refresh();
        }
        updateEmpty();
        updateCount();
    }

private:
    void updateEmpty()
    {
        if (!empty_)
            return;
        setText(empty_, lines.empty() ? "$ " + attribute(this, "empty-text", "Nothing logged yet") : std::string());
        body_->SetProperty("display", lines.empty() ? "none" : "block");
    }

    void updateCount()
    {
        if (count_)
            setText(count_, std::to_string(lines.size()) + (lines.size() == 1 ? " line" : " lines"));
    }

    void render(Rml::Element* row, std::size_t i)
    {
        if (i >= lines.size())
            return;
        const LogLine& line = lines[i];
        // The spaces go inside the spans: RmlUi drops whitespace between tags
        std::string rml = "<span class=\"tm-log-time\">" + timeOfDay(line.time) + " </span><span class=\"tm-log-level " +
                          levelClass(line.level) + "\">" + paddedLevel(line.level) + " </span><span class=\"tm-log-tag\">[" +
                          escapeRml(line.tag) + "] </span><span class=\"tm-log-message " + levelClass(line.level) + "\">" +
                          marked(line.message, highlight_) + "</span>";
        if (!line.stackTrace.empty())
            rml += "<span class=\"tm-log-stack\">\n" + escapeRml(line.stackTrace) + "</span>";
        row->SetInnerRML(rml);
        row->SetClass("tm-log-row", true);
        row->SetClass("tm-selected", isSelected(i));
    }

    bool isSelected(std::size_t i) const
    {
        const auto range = selection();
        return range && i >= range->first && i < range->second;
    }

    void showSelection()
    {
        if (ElementLazyColumn* body = asLazy(body_))
            body->forEachShown([this](Rml::Element* row, std::size_t i) { row->SetClass("tm-selected", isSelected(i)); });
    }

    /** The line under the pointer, from the event's mouse_y */
    std::optional<std::size_t> lineAt(Rml::Event& event) const
    {
        ElementLazyColumn* body = asLazy(body_);
        if (!body)
            return std::nullopt;
        const float ratio = dpRatio(this);
        const float y = event.GetParameter<float>("mouse_y", 0.f) - body->GetAbsoluteOffset(Rml::BoxArea::Padding).y +
                        body->GetScrollTop();
        return body->rowAt(y / ratio - logTopGap);
    }

    void press(Rml::Event& event)
    {
        if (event.GetParameter<int>("button", 0) != 0)
            return;
        const std::optional<std::size_t> line = lineAt(event);
        if (!line) {
            selection_.reset();
        } else if (event.GetParameter<int>("shift_key", 0) && selection_) {
            selection_->second = *line;
        } else {
            selection_ = std::pair{*line, *line};
        }
        showSelection();
    }

    void drag(Rml::Event& event)
    {
        if (!selection_)
            return;
        if (const std::optional<std::size_t> line = lineAt(event)) {
            selection_->second = *line;
            showSelection();
        }
    }

    void key(Rml::Event& event)
    {
        const bool command = event.GetParameter<int>("ctrl_key", 0) || event.GetParameter<int>("meta_key", 0);
        const auto id = Rml::Input::KeyIdentifier(event.GetParameter<int>("key_identifier", 0));
        if (command && id == Rml::Input::KI_A && !lines.empty()) {
            selection_ = std::pair{std::size_t(0), lines.size() - 1};
            showSelection();
            event.StopPropagation();
        } else if (command && id == Rml::Input::KI_C) {
            if (copy())
                event.StopPropagation();
        } else if (id == Rml::Input::KI_ESCAPE && selection_) {
            selection_.reset();
            showSelection();
            event.StopPropagation();
        }
    }

    Rml::Element* title_ = nullptr;
    Rml::Element* statusDot_ = nullptr;
    Rml::Element* status_ = nullptr;
    Rml::Element* count_ = nullptr;
    Rml::Element* empty_ = nullptr;
    Rml::Element* body_ = nullptr;
    std::string highlight_;
    /** The line the selection started on, and the one it reaches to */
    std::optional<std::pair<std::size_t, std::size_t>> selection_;
};

RMLUI_RTTI_Define(ElementLogTerminal)

ElementLogTerminal* asTerminal(Rml::Element* element)
{
    return element ? rmlui_dynamic_cast<ElementLogTerminal*>(element) : nullptr;
}

} // namespace

void registerData()
{
    static Rml::ElementInstancerGeneric<ElementLazyColumn> lazy;
    static Rml::ElementInstancerGeneric<ElementStatTile> stat;
    static Rml::ElementInstancerGeneric<ElementCountBar> countBar;
    static Rml::ElementInstancerGeneric<ElementKeyValue> keyValue;
    static Rml::ElementInstancerGeneric<ElementLogTerminal> terminal;
    Rml::Factory::RegisterElementInstancer("tm-lazy-column", &lazy);
    Rml::Factory::RegisterElementInstancer("tm-stat-tile", &stat);
    Rml::Factory::RegisterElementInstancer("tm-count-bar", &countBar);
    Rml::Factory::RegisterElementInstancer("tm-key-value", &keyValue);
    Rml::Factory::RegisterElementInstancer("tm-log-terminal", &terminal);
}

} // namespace detail

// --- LazyColumn ---

LazyColumn::LazyColumn(Rml::Element* parent, const LazyColumnOptions& options) : Component(create(parent, "tm-lazy-column"))
{
    setStickToEnd(options.stickToEnd);
}

LazyColumn& LazyColumn::setRows(std::size_t count, float height, Render render)
{
    return setRows(count, [height](std::size_t) { return height; }, std::move(render));
}

LazyColumn& LazyColumn::setRows(std::size_t count, Height height, Render render)
{
    if (auto* lazy = detail::asLazy(element_))
        lazy->setRows(count, std::move(height), std::move(render));
    return *this;
}

LazyColumn& LazyColumn::setCount(std::size_t count)
{
    if (auto* lazy = detail::asLazy(element_))
        lazy->setCount(count);
    return *this;
}

LazyColumn& LazyColumn::setStickToEnd(bool stick)
{
    if (auto* lazy = detail::asLazy(element_))
        lazy->setStick(stick);
    return *this;
}

void LazyColumn::refresh()
{
    if (auto* lazy = detail::asLazy(element_))
        lazy->refresh();
}

void LazyColumn::scrollToIndex(std::size_t index)
{
    if (auto* lazy = detail::asLazy(element_))
        lazy->scrollToIndex(index);
}

void LazyColumn::scrollToEnd()
{
    if (auto* lazy = detail::asLazy(element_))
        lazy->scrollToEnd();
}

std::size_t LazyColumn::count() const
{
    auto* lazy = detail::asLazy(element_);
    return lazy ? lazy->count() : 0;
}

std::pair<std::size_t, std::size_t> LazyColumn::shownRows() const
{
    auto* lazy = detail::asLazy(element_);
    return lazy ? lazy->shown() : std::pair<std::size_t, std::size_t>{0, 0};
}

std::optional<std::size_t> LazyColumn::rowAt(float y) const
{
    auto* lazy = detail::asLazy(element_);
    return lazy ? lazy->rowAt(y / detail::dpRatio(lazy)) : std::nullopt;
}

// --- Table ---

namespace {

void addCells(Rml::Element* row, const std::vector<TableColumn>& columns)
{
    for (const TableColumn& column : columns) {
        Rml::Element* cell = detail::addElement(row, "div", column.end ? "tm-table-cell tm-end" : "tm-table-cell");
        if (column.width > 0) {
            cell->SetProperty("flex", "0 0 auto");
            cell->SetProperty("width", detail::dp(column.width));
        } else {
            cell->SetProperty("flex", std::to_string(column.weight) + " 1 0");
        }
    }
}

} // namespace

Rml::Element* addTableHeader(Rml::Element* parent, const std::vector<TableColumn>& columns)
{
    if (!parent)
        return nullptr;
    Rml::Element* header = detail::addElement(parent, "div", "tm-table-header");
    addCells(header, columns);
    for (std::size_t i = 0; i < columns.size(); ++i)
        detail::addText(header->GetChild(int(i)), columns[i].title);
    detail::addElement(parent, "div", "tm-divider");
    return header;
}

TableRow::TableRow(Rml::Element* parent, const std::vector<TableColumn>& columns)
    : Component(parent ? fill(detail::addElement(parent, "div"), columns).element() : nullptr)
{
}

TableRow TableRow::fill(Rml::Element* element, const std::vector<TableColumn>& columns)
{
    if (!element)
        return {};
    element->SetClass("tm-table-row", true);
    detail::addElement(element, "div", "tm-tint");
    addCells(element, columns);
    return TableRow(element);
}

Rml::Element* TableRow::cell(std::size_t column) const
{
    // The tint comes first
    if (!element_ || int(column) + 1 >= element_->GetNumChildren())
        return nullptr;
    return element_->GetChild(int(column) + 1);
}

TableRow& TableRow::setText(std::size_t column, std::string_view text, bool numeric)
{
    if (Rml::Element* target = cell(column))
        target->SetInnerRML("<span class=\"" + std::string(numeric ? "tm-numeric" : "tm-label") + "\">" + escapeRml(text) + "</span>");
    return *this;
}

TableRow& TableRow::setSelected(bool selected)
{
    if (element_)
        element_->SetClass("tm-selected", selected);
    return *this;
}

TableRow& TableRow::onClick(std::function<void()> handler)
{
    if (!element_ || !handler)
        return *this;
    element_->SetClass("tm-clickable", true);
    tmui::onClick(element_, std::move(handler));
    return *this;
}

// --- StatTile, CountBar, KeyValue ---

StatTile::StatTile(Rml::Element* parent, const StatTileOptions& options) : Component(create(parent, "tm-stat-tile"))
{
    if (!element_)
        return;
    setAttribute("label", options.label);
    setAttribute("value", options.value);
    if (!options.icon.empty())
        setAttribute("icon", options.icon);
    if (!options.caption.empty())
        setAttribute("caption", options.caption);
    setAttention(options.attention);
}

StatTile& StatTile::setValue(std::string_view value)
{
    setAttribute("value", value);
    return *this;
}

StatTile& StatTile::setCaption(std::string_view caption)
{
    setAttribute("caption", caption);
    return *this;
}

StatTile& StatTile::setAttention(bool attention)
{
    setAttribute("attention", attention ? "true" : "false");
    return *this;
}

StatTile& StatTile::onClick(std::function<void()> handler)
{
    if (!element_ || !handler)
        return *this;
    setAttribute("clickable", "true");
    tmui::onClick(element_, std::move(handler));
    return *this;
}

CountBar::CountBar(Rml::Element* parent, std::string_view label, std::int64_t count, std::int64_t total,
    std::optional<ToneName> tone)
    : Component(create(parent, "tm-count-bar"))
{
    setAttribute("label", label);
    if (tone)
        setAttribute("tone", toString(*tone));
    setCount(count, total);
}

CountBar& CountBar::setCount(std::int64_t count, std::int64_t total)
{
    setAttribute("count", std::to_string(count));
    setAttribute("total", std::to_string(total));
    return *this;
}

Rml::Element* addKeyValue(Rml::Element* parent, std::string_view label, std::string_view value, bool numeric)
{
    if (!parent)
        return nullptr;
    Rml::Element* row = detail::addElement(parent, "tm-key-value");
    row->SetAttribute("label", Rml::String(label));
    row->SetAttribute("value", Rml::String(value));
    if (numeric)
        row->SetAttribute("numeric", Rml::String("true"));
    return row;
}

// --- Log terminal ---

const char* toString(LogLevel level)
{
    switch (level) {
    case LogLevel::Debug: return "DEBUG";
    case LogLevel::Warn: return "WARN";
    case LogLevel::Error: return "ERROR";
    default: return "INFO";
    }
}

std::string formatLogLine(const LogLine& line)
{
    std::string text = detail::timeOfDay(line.time) + " " + detail::paddedLevel(line.level) + " [" + line.tag + "] " + line.message;
    if (!line.stackTrace.empty())
        text += "\n" + line.stackTrace;
    return text;
}

LogTerminal::LogTerminal(Rml::Element* parent, const LogTerminalOptions& options) : Component(create(parent, "tm-log-terminal"))
{
    if (!element_)
        return;
    setAttribute("title", options.title);
    if (!options.status.empty())
        setAttribute("status", options.status);
    setAttribute("live", options.live ? "true" : "false");
    setAttribute("empty-text", options.emptyText);
}

LogTerminal& LogTerminal::setLines(std::vector<LogLine> lines)
{
    if (auto* terminal = detail::asTerminal(element_)) {
        terminal->lines = std::move(lines);
        terminal->linesChanged(false);
    }
    return *this;
}

LogTerminal& LogTerminal::append(LogLine line)
{
    if (auto* terminal = detail::asTerminal(element_)) {
        terminal->lines.push_back(std::move(line));
        terminal->linesChanged(true);
    }
    return *this;
}

LogTerminal& LogTerminal::clear()
{
    return setLines({});
}

LogTerminal& LogTerminal::setHighlight(std::string_view text)
{
    setAttribute("highlight", text);
    return *this;
}

LogTerminal& LogTerminal::setStatus(std::string_view status, bool live)
{
    setAttribute("status", status);
    setAttribute("live", live ? "true" : "false");
    return *this;
}

std::size_t LogTerminal::size() const
{
    auto* terminal = detail::asTerminal(element_);
    return terminal ? terminal->lines.size() : 0;
}

std::string LogTerminal::selectedText() const
{
    auto* terminal = detail::asTerminal(element_);
    return terminal ? terminal->selectedText() : std::string();
}

std::optional<std::pair<std::size_t, std::size_t>> LogTerminal::selection() const
{
    auto* terminal = detail::asTerminal(element_);
    return terminal ? terminal->selection() : std::nullopt;
}

bool LogTerminal::copySelection() const
{
    auto* terminal = detail::asTerminal(element_);
    return terminal && terminal->copy();
}

} // namespace tmui
