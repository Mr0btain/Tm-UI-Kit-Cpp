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

## Screenshots (Linux arm64)

| Dark, two columns | Messages | Light, Copper, reduce transparency, one column |
|---|---|---|
| ![dark](phase3/gallery-dark.png) | ![messages](phase3/messages-dark.png) | ![light](phase3/gallery-light-compact.png) |
