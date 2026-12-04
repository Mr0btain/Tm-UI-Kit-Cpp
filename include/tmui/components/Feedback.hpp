#pragma once

#include "tmui/components/Component.hpp"

#include <functional>
#include <optional>
#include <string>
#include <string_view>

namespace tmui {

struct BadgeOptions {
    ToneName tone = ToneName::Accent;
    /** Fills with the tone's color instead of its faint version, for when it has to stand out */
    bool solid = false;
    /** A dot before the text, so the color reads at a glance */
    bool dot = true;
};

/**
 * TmBadge: a small colored label for a state.
 *
 *     <tm-badge tone="success">Ready</tm-badge>  <tm-badge tone="danger" solid="true">Overdue</tm-badge>
 *     <tm-badge tone="accent" dot="false">Admin</tm-badge>
 */
class Badge : public Component {
public:
    Badge() = default;
    Badge(Rml::Element* parent, std::string_view text, const BadgeOptions& options = {});
    explicit Badge(Rml::Element* element) : Component(element) {}

    Badge& setText(std::string_view text);
    Badge& setTone(ToneName tone);
};

/** TmDot: a little round marker in a tone's color. <tm-dot tone="warning"/> */
Rml::Element* addDot(Rml::Element* parent, ToneName tone);

/** TmNoticeKind: picks the color and icon */
enum class NoticeKind { Info, Success, Warning, Error };
const char* toString(NoticeKind kind);

/**
 * TmNotice: a message box inside a screen or dialog. Say what happened and what to do about it.
 *
 *     <tm-notice kind="error" title="Couldn't reach the server">Check the address in Settings, then try again.</tm-notice>
 */
class Notice : public Component {
public:
    Notice() = default;
    Notice(Rml::Element* parent, std::string_view text, NoticeKind kind = NoticeKind::Info, std::string_view title = {});
    explicit Notice(Rml::Element* element) : Component(element) {}

    Notice& setText(std::string_view text);
    Notice& setKind(NoticeKind kind);
    Notice& setTitle(std::string_view title);
};

struct EmptyStateOptions {
    std::string title;
    std::string message;
    std::string icon;
    /** A secondary button offering the next step */
    std::string actionText;
    /** Runs the app's handler for action="name" when the button is clicked */
    std::string action;
};

/**
 * TmEmptyState: shown in place of a list with nothing in it.
 *
 *     <tm-empty-state icon="inbox" title="Nothing here yet" message="New records show up here." action-text="Add one" action="add"/>
 */
class EmptyState : public Component {
public:
    EmptyState() = default;
    EmptyState(Rml::Element* parent, const EmptyStateOptions& options, std::function<void()> onAction = {});
    explicit EmptyState(Rml::Element* element) : Component(element) {}

    /** Called when the action button is clicked */
    EmptyState& onAction(std::function<void()> handler);
};

/** TmLoading: a spinner with an optional line of text under it, for whole panes. <tm-loading text="Loading"/> */
Rml::Element* addLoading(Rml::Element* parent, std::string_view text = {});

/**
 * TmProgressBar: a thin bar. Runs on its own without a value (no known end, like a search), otherwise fills to the
 * value, 0 to 1, like an upload.
 *
 *     <tm-progress/>  <tm-progress value="0.4"/>
 */
class ProgressBar : public Component {
public:
    ProgressBar() = default;
    ProgressBar(Rml::Element* parent, std::optional<float> progress = std::nullopt);
    explicit ProgressBar(Rml::Element* element) : Component(element) {}

    ProgressBar& setProgress(std::optional<float> progress);
};

} // namespace tmui
