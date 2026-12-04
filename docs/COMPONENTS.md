# Components

The kit's components, as markup and as C++. Each is an RmlUi element (`tm-*`) styled by `tm-components.rcss`, with a
C++ wrapper in `tmui/components/`. The Kotlin file named for each is its spec. To see them all in every state, run
the gallery:

```bash
./build/release/gallery/tm-gallery                        # --light, --palette copper, --font atkinson, --solid
./build/release/gallery/tm-gallery --section messages     # start at a section; F8 opens RmlUi's debugger
```

Elements read their attributes, so changing one from code (`element->SetAttribute(...)` or a wrapper's setter)
updates the element on the next frame. Text goes inside the element, as in HTML. Icons are a kit icon name
(`printer`, from `tm://icons/`) or any SVG path.

## Surfaces (Surfaces.kt, TmBackdrop.kt)

| Kotlin | Markup | C++ |
|---|---|---|
| `TmBackdrop` | `body` already has it; `class="tm-backdrop"` elsewhere | |
| `TmSurface(level)` | `<div class="tm-surface tm-raised">` (`tm-sunken`, `tm-borderless`) | `addSurface(parent, {.level, .border, .onClick})` |
| `TmGlassSurface` | `<div class="tm-glass"><div class="tm-noise"/>...</div>` | `addGlass(parent)` |
| `TmDivider` | `<div class="tm-divider"/>` (`tm-vertical`) | `addDivider(parent, vertical)` |

A clickable surface gets `tm-clickable` and a `<div class="tm-tint"/>` as its first child, for the hover and press
tint and the focus ring.

## Buttons (TmButton.kt, TmButtonRow.kt)

```html
<tm-button variant="secondary" size="small" icon="printer" trailing-icon="chevron-down" action="print">Print</tm-button>
<tm-button loading="true">Saving</tm-button>
<tm-icon-button icon="edit-2" label="Edit"/>
<div class="tm-button-row"><tm-button variant="ghost">Cancel</tm-button><tm-button>Save changes</tm-button></div>
```

```cpp
tmui::Button(row, "Save customer", {.icon = "check"}).onClick([&] { save(); });
tmui::IconButton(toolbar, "refresh-cw", "Refresh").onClick([&] { reload(); });
tmui::ButtonRow(footer, {.confirmText = "Delete ticket", .confirmVariant = tmui::Variant::Danger},
                [&] { remove(); }, [&] { close(); });
```

- `variant`: `primary` (default), `secondary`, `ghost`, `danger`. Icon buttons default to `ghost`.
- `size`: `small` 32dp, `medium` 40dp, `large` 52dp (subtitle type, for touch screens).
- `disabled` draws it at 40% and skips it for Tab and clicks. `loading="true"` shows a spinner in place of the icon
  and ignores clicks.
- A button row puts the ghost cancel first and confirm last, right aligned. `confirm()` dialogs use the same order.

## Badges and dots (TmBadge.kt)

```html
<tm-badge tone="success">Ready</tm-badge>
<tm-badge tone="danger" solid="true">Overdue</tm-badge>
<tm-badge tone="accent" dot="false">Admin</tm-badge>
<tm-dot tone="warning"/>
```

`tone` is `accent`, `success`, `warning`, `danger` or `neutral` (`tmui::ToneName`). Any element with a `tone`
attribute sets `--tone`, `--on-tone`, `--tone-soft` and `--tone-line` for itself and its children, so an app's own
styles can use the same colors.

## Messages and progress (TmFeedback.kt)

```html
<tm-notice kind="error" title="Couldn't reach the server">Check the address in Settings, then try again.</tm-notice>
<tm-empty-state icon="inbox" title="Nothing here yet" message="New records show up here." action-text="Add one" action="add"/>
<tm-loading text="Loading"/>
<tm-progress/>               <!-- runs on its own -->
<tm-progress value="0.4"/>   <!-- 0 to 1 -->
```

```cpp
tmui::Notice(pane, "Saved, and a copy was sent.", tmui::NoticeKind::Success);
tmui::EmptyState(list, {.title = "No tickets", .actionText = "New ticket"}, [&] { create(); });
auto upload = tmui::ProgressBar(pane, 0.f);
upload.setProgress(0.5f);
```

- Notice `kind`: `info`, `success`, `warning`, `error`. Each has its own icon and color. With a title, the text below
  it is muted.
- The empty state's `action` runs only from its button, not from clicks elsewhere in it.

## Fields (TmTextField.kt, TmFieldFrame.kt, TmPasswordField.kt, TmFieldPair.kt)

```html
<tm-field label="Email" icon="mail" supporting="Receipts go here" value="dana@example.com"/>
<tm-field label="Phone" value="555 01" error="Phone numbers need 10 digits"/>
<tm-field label="Price" prefix="$" placeholder="0.00"/>
<tm-field label="Notes" lines="3"/>
<tm-field type="password" label="Password" show-strength="true"/>
<div class="tm-field-pair"><tm-field label="First name"/><tm-field label="Last name"/></div>
```

```cpp
tmui::TextField name(form, {.label = "Name", .placeholder = "First and last name"});
name.onChange([&](const std::string& text) { draft.name = text; });
name.onSubmit([&](const std::string&) { save(); });   // Enter
name.setError("Needs a name");

tmui::PasswordField(form, {.showStrength = true}).onStrengthChange([&](bool strong) { canSave = strong; });
```

- The label sits above a sunken well, and help or an error sits below. An error turns the label, border and message
  red. The accent border shows while the field has focus.
- `value` follows what's typed. Typing sends RmlUi's `change` event from the field (`value` parameter, and
  `linebreak` when Enter is pressed), so `tmui::listen(field, Rml::EventId::Change, ...)` works too.
- `size`: `small`, `medium`, `large` (16dp text). `disabled`, `readonly`.
- Password fields have an eye button to show what's typed. `show-strength` adds TmPasswordField's meter; strong means
  8 or more characters with upper and lower case, a number and a symbol (`tmui::passwordStrength`).

## Search (TmSearchField.kt, HighlightMatch.kt)

```html
<tm-field type="search" placeholder="Search"/>
<tm-field type="search" value="busy" loading="true"/>
```

```cpp
tmui::SearchField search(toolbar, {});
search.onChange([&](const std::string& query) { filter(query); });
results->SetInnerRML(tmui::highlightMatch("Dana Whitfield", query));  // matches in <span class="tm-match">, bold
```

A search icon at the start; a clear button when there's text, or a spinner while `loading`. `tmui::searchDebounce`
(350 ms) is how long typing should pause before a search runs. `tmui::findMatches` gives the match ranges.
highlightMatch only ignores case for ASCII letters.

## Choosing (TmDropdown.kt, TmChoices.kt, TmToggles.kt)

```html
<tm-dropdown label="State" placeholder="Choose one" value="open">
    <tm-option value="open" tone="accent">Open</tm-option>
    <tm-option value="done" tone="success">Done</tm-option>
</tm-dropdown>
<tm-segmented label="Mode" value="dark"><tm-option value="dark">Dark</tm-option><tm-option value="light">Light</tm-option></tm-segmented>
<tm-chip checked="true" icon="user">Mine</tm-chip>
<tm-switch checked="true" label="Reduce transparency"/>
<tm-checkbox checked="true">Charge tax</tm-checkbox>
<tm-radio name="pay" value="card" checked="true">Card</tm-radio>
```

```cpp
tmui::Dropdown(form, {{"open", "Open", tmui::ToneName::Accent}, {"done", "Done", tmui::ToneName::Success}}, "open",
               {.label = "State"})
    .onSelect([&](const std::string& value) { setState(value); });
tmui::Segmented(header, {{"dark", "Dark"}, {"light", "Light"}}, "dark").onSelect(...);
tmui::Checkbox(form, "Charge tax", true).onChange([&](bool on) { tax = on; });
```

- The dropdown looks like a field and opens a menu as wide as itself, with the current option checked. A `tone` on
  an option shows a dot before it. Up or Down on the closed dropdown opens it too.
- The segmented control turns into a dropdown of the same options when its segments don't fit the width.
- Switches, checkboxes, radios and chips flip `checked` themselves when clicked (or Enter or Space) and send a
  `change` event with a `checked` parameter. Radios with the same `name` in a document are a group. Dropdowns and
  segmented controls send `change` with `value`.
- Options from code: `setOptions({...})`; from markup, `<tm-option>` children.

The switch row with a title (TmSwitchRow) comes with the list rows in 3c.

## Screenshots (Linux arm64)

| Dark, two columns | Messages | Light, Copper, reduce transparency, one column |
|---|---|---|
| ![dark](phase3/gallery-dark.png) | ![messages](phase3/messages-dark.png) | ![light](phase3/gallery-light-compact.png) |

| Fields | Choosing and search | Fields, light |
|---|---|---|
| ![fields](phase3/fields-dark.png) | ![choosing](phase3/choosing-dark.png) | ![fields light](phase3/fields-light.png) |
