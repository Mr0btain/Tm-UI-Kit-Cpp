#pragma once

#include "tmui/components/Component.hpp"

#include <chrono>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace Rml {
class Element;
}

namespace tmui {

struct LazyColumnOptions {
    /** Stays at the end as rows are added, while it's scrolled to the end (setStickToEnd) */
    bool stickToEnd = false;
};

/**
 * TmLazyColumn: a scrolling list that only makes elements for the rows on screen, for long lists. The app says how
 * many rows there are, how tall each is, and fills in a row's element when it comes into view.
 *
 *     tmui::LazyColumn list(screen, {});
 *     list.setRows(tickets.size(), 56.f, [&](Rml::Element* row, std::size_t i) {
 *         tmui::ListRow(row, {.title = tickets[i].title});
 *     });
 *
 * Give it a height (or a flex size), like any scrolling element: <tm-lazy-column style="height: 400dp"/>. Each row's
 * height includes the 2dp gap under it. Rows must know their height up front; content taller than that is cut off
 */
class LazyColumn : public Component {
public:
    using Render = std::function<void(Rml::Element* row, std::size_t index)>;
    using Height = std::function<float(std::size_t index)>;

    LazyColumn() = default;
    LazyColumn(Rml::Element* parent, const LazyColumnOptions& options);
    /** Wraps a <tm-lazy-column> from markup */
    explicit LazyColumn(Rml::Element* element) : Component(element) {}

    /** [count] rows of [height] dp, filled in by [render] */
    LazyColumn& setRows(std::size_t count, float height, Render render);
    /** Rows whose heights differ, all known up front (a log line's height by its number of lines, say) */
    LazyColumn& setRows(std::size_t count, Height height, Render render);
    /**
     * Changes how many rows there are, keeping the height and render functions. Rows on screen are filled in again.
     * With setStickToEnd, a list scrolled to the end stays there as rows are added
     */
    LazyColumn& setCount(std::size_t count);
    LazyColumn& setStickToEnd(bool stick);
    /** Fills in the rows on screen again, after the data under them changed */
    void refresh();
    void scrollToIndex(std::size_t index);
    void scrollToEnd();

    std::size_t count() const;
    /** The rows that have elements now, [first, last) */
    std::pair<std::size_t, std::size_t> shownRows() const;
    /** The row at [y] px from the top of the list's content (not counting scrolling), if any */
    std::optional<std::size_t> rowAt(float y) const;
};

/**
 * A table column (TmColumn). Give it a fixed [width] in dp, or leave it 0 to share the leftover space by [weight]
 */
struct TableColumn {
    std::string title;
    float width = 0.f;
    float weight = 1.f;
    /** Lines the column up on the right, for numbers and buttons */
    bool end = false;
};

/** TmTableHeader: the column titles over a table, and a line under them */
Rml::Element* addTableHeader(Rml::Element* parent, const std::vector<TableColumn>& columns);

/**
 * TmTableRow: one row of a table, a cell per column. Put the cell's content in cell(i), as text or elements.
 *
 *     tmui::TableRow row(table, columns);
 *     row.setText(0, "0x8000").setText(1, "Sample 1");
 *     tmui::Badge(row.cell(2), "Ready", tmui::ToneName::Success);
 */
class TableRow : public Component {
public:
    TableRow() = default;
    TableRow(Rml::Element* parent, const std::vector<TableColumn>& columns);
    explicit TableRow(Rml::Element* element) : Component(element) {}

    /** Turns [element] (a lazy column's row, say) into a table row with empty cells */
    static TableRow fill(Rml::Element* element, const std::vector<TableColumn>& columns);

    Rml::Element* cell(std::size_t column) const;
    /** Sets a cell's text; numeric uses the monospace face so digits line up */
    TableRow& setText(std::size_t column, std::string_view text, bool numeric = false);
    /** Highlights the row, for the item open beside the table */
    TableRow& setSelected(bool selected);
    /** Makes the row clickable, like opening the item */
    TableRow& onClick(std::function<void()> handler);
};

struct StatTileOptions {
    std::string label;
    std::string value;
    std::string icon;
    std::string caption;
    /** The number in the danger color, for things someone needs to look at */
    bool attention = false;
};

/**
 * TmStatTile: a number with its label, for overview screens. Long values shrink to fit narrow tiles.
 * <tm-stat-tile label="Open" value="18" icon="tool" caption="4 waiting" attention="false"/>; clickable with an action
 */
class StatTile : public Component {
public:
    StatTile() = default;
    StatTile(Rml::Element* parent, const StatTileOptions& options);
    explicit StatTile(Rml::Element* element) : Component(element) {}

    StatTile& setValue(std::string_view value);
    StatTile& setCaption(std::string_view caption);
    StatTile& setAttention(bool attention);
    StatTile& onClick(std::function<void()> handler);
};

/**
 * TmCountBar: a labelled bar whose length is count out of total. <tm-count-bar label="Done" count="5" total="18" tone="success"/>
 */
class CountBar : public Component {
public:
    CountBar() = default;
    CountBar(Rml::Element* parent, std::string_view label, std::int64_t count, std::int64_t total,
        std::optional<ToneName> tone = std::nullopt);
    explicit CountBar(Rml::Element* element) : Component(element) {}

    CountBar& setCount(std::int64_t count, std::int64_t total);
};

/**
 * TmKeyValueRow: a label on the left, a value on the right, for detail panes and receipts. Its own children take the
 * value's place. <tm-key-value label="Address" value="0x0008_4F20" numeric="true"/>
 */
Rml::Element* addKeyValue(Rml::Element* parent, std::string_view label, std::string_view value, bool numeric = false);

/** How bad a log line is */
enum class LogLevel { Debug, Info, Warn, Error };
const char* toString(LogLevel level);

/** One line of a log, for TmLogTerminal. Any logger's lines fit it */
struct LogLine {
    /** Tells lines apart and keeps their order */
    std::int64_t sequence = 0;
    std::chrono::system_clock::time_point time;
    LogLevel level = LogLevel::Info;
    std::string tag;
    /** Can run over more than one line */
    std::string message;
    /** Shown under the message */
    std::string stackTrace;
};

/** A log line as plain text, as copying gives it: "14:03:07.250 INFO  [Server] Started", then the stack trace */
std::string formatLogLine(const LogLine& line);

struct LogTerminalOptions {
    /** In the bar across the top, like "server" */
    std::string title = "log";
    /** On the right of the bar, like "Live" or "Paused", after a dot that's green when live */
    std::string status;
    bool live = true;
    std::string emptyText = "Nothing logged yet";
};

/**
 * TmLogTerminal: log lines drawn like a terminal, in monospace on the palette's dark colors whatever the mode: each
 * line's time, level, tag and message, errors and warnings in their tone, a stack trace under its line.
 *
 * It only makes elements for the lines on screen, so it takes long logs. While it's scrolled to the bottom it follows
 * new lines; scrolling up stops that until it's back at the bottom. Lines are selected whole: click, drag or
 * Shift+click, Ctrl+A for all, and Ctrl+C copies them as text.
 *
 *     tmui::LogTerminal log(screen, {.title = "server", .status = "Live"});
 *     log.append({.sequence = 1, .time = std::chrono::system_clock::now(), .tag = "App", .message = "Started"});
 *
 * In markup: <tm-log-terminal title="server" status="Live" live="true" highlight="smtp"/>; give it a height
 */
class LogTerminal : public Component {
public:
    LogTerminal() = default;
    LogTerminal(Rml::Element* parent, const LogTerminalOptions& options);
    explicit LogTerminal(Rml::Element* element) : Component(element) {}

    LogTerminal& setLines(std::vector<LogLine> lines);
    LogTerminal& append(LogLine line);
    LogTerminal& clear();
    /** Marks this text wherever it's in a message, like a search's */
    LogTerminal& setHighlight(std::string_view text);
    LogTerminal& setStatus(std::string_view status, bool live);

    std::size_t size() const;
    /** The selected lines as text, one after another */
    std::string selectedText() const;
    /** The selected lines, [first, last), or nothing */
    std::optional<std::pair<std::size_t, std::size_t>> selection() const;
    /** Copies the selected lines to the clipboard; false when nothing is selected */
    bool copySelection() const;
};

} // namespace tmui
