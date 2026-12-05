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

## Lists and tabs (TmListRow.kt, TmTabs.kt, TmScrollColumn.kt)

```html
<tm-tabs value="people">
    <tm-option value="people">People</tm-option>
    <tm-option value="items" badge="12">Items</tm-option>
</tm-tabs>
<tm-list-row title="Dana Whitfield" subtitle="2 items" icon="user" selected="true" action="open-customer">
    <span class="tm-caption tm-muted">1 open</span>
</tm-list-row>
<tm-switch-row title="Remember login" subtitle="Save it after logging in" icon="lock" checked="true"/>
<div class="tm-scroll-column" style="height: 96dp">...</div>
```

```cpp
tmui::Tabs(screen, {{"people", "People"}, {.value = "items", .label = "Items", .badge = "12"}}, "people")
    .onSelect([&](const std::string& tab) { show(tab); });
tmui::ListRow(list, {.title = "Dana Whitfield", .subtitle = "2 items", .icon = "user"}).onClick([&] { open(1042); });
tmui::SwitchRow(settings, {.title = "Remember login", .icon = "lock"}, true).onChange([&](bool on) { remember = on; });
```

- A list row's own children go on the right. Put text there in an element (`<span>`): RmlUi doesn't draw bare text
  in a flex row. Elements with `slot="leading"` replace the icon.
- A row is clickable (hover tint, focus ring, Enter and Space) once it has `onClick`, an `action`, or
  `clickable="true"`; otherwise it only holds a control. `selected` adds the accent bar and tint.
- A switch row flips when clicked anywhere and sends `change` with `checked`, like `tm-switch`.
- Tabs send `change` with `value`, like the other choosing controls, and scroll sideways when they don't fit.
  `Tabs::setBadge(value, "3")` changes a count.

## Panels and headers (TmPanel.kt, TmPageHeader.kt)

```html
<tm-page-header title="Records" subtitle="All of them" back="nav:back">
    <tm-button variant="secondary" icon="refresh-cw">Refresh</tm-button>
</tm-page-header>
<tm-panel title="Customer" subtitle="Since 2021" icon="user">
    <tm-icon-button slot="actions" icon="edit-2" label="Edit"/>
    <p class="tm-body">Dana Whitfield</p>
    <p class="tm-section-label">Billing</p>
</tm-panel>
<tm-pane-header title="Tickets" subtitle="12 open" sticky="true"><tm-icon-button icon="plus" label="New"/></tm-pane-header>
```

```cpp
tmui::PageHeader header(screen, {.title = "Records"});
header.onBack([&] { goBack(); });
header.addAction("Refresh", {.variant = tmui::Variant::Secondary, .icon = "refresh-cw"}, [&] { reload(); });
tmui::Panel panel(screen, {.title = "Customer", .icon = "user"});
panel.addIconAction("edit-2", "Edit", [&] { edit(); });
tmui::addSectionLabel(panel.element(), "Billing");
```

- `back="true"` shows the back button; `back="name"` also runs that action. Elements with `slot="title"` take the
  title's place, for a title with a badge or a number.
- A panel's content is its children; `slot="actions"` children go to the right of its title row (TmPaneHeader).
  Without a title there's no title row.
- `sticky="true"` puts a pane header on glass (TmStickyHeader), for pinning over a list that scrolls under it.

## Dialogs and snackbars (TmDialog.kt, TmConfirmDeleteDialog.kt, TmTextEditDialog.kt, TmFullScreenDialog.kt, TmFeedback.kt)

```cpp
tmui::confirmDelete(context, {.itemName = "Customer", .twoStep = true, .note = "Invoices are kept."}, [&] { remove(); });
tmui::editText(context, {.label = "Name", .value = name, .hint = "Shown on every page"},
    [&](const std::string& value) { return rename(value); }); // false keeps it open and marks the value wrong
auto photo = tmui::FullScreenDialog::open(context, {.onKey = [&](Rml::Event& key) { return nextPhoto(key); }});
photo.content()->SetInnerRML("<img src='...'/>");
tmui::showSnackbar(context, "Ticket deleted", {.actionLabel = "Undo", .onAction = [&] { restore(); }});
```

- `confirmDelete` asks "Delete this customer?"; with `twoStep` its button says Continue, then it asks "Delete it
  for good?" before `onConfirm` runs. `confirmDeleteText` gives the words of each step.
- `editText` focuses the field with the caret after the text; Enter or Save checks the value.
- The full screen dialog closes from its X, Escape or a click around it. `onKey` gets keys first.
- Snackbars queue and show one at a time at the bottom of the window, in a layer that doesn't take the focus or
  block clicks around them. They go after 4 seconds, or 10 with an action; `SnackbarDuration::Indefinite` stays
  until `dismissSnackbar`. `<div class="tm-snackbar tm-glass">` (or `addSnackbar`) shows one in place.
- `Dialog::setTitle` and `setDescription` change an open dialog. `ConfirmOptions::onCancel` runs on Cancel,
  Escape or a click outside.

## Long lists (TmLazyColumn.kt)

```cpp
tmui::LazyColumn list(screen, {.stickToEnd = false});
list.setRows(records.size(), 46.f, [&](Rml::Element* row, std::size_t i) {
    row->SetInnerRML(tmui::escapeRml(records[i].name));
});
list.setCount(records.size()); // after adding some: rows on screen are made again
list.scrollToIndex(500);
```

- Only the rows on screen (and 4 either side) have elements; they're made again as it scrolls, so a row's element
  shouldn't hold state. Give it a height first (CSS, or flex in a column).
- Heights have to be known up front: one for all rows, or a function of the index. There's no measuring.
- `stickToEnd` follows new rows while it's scrolled to the bottom, like a log.

## Tables and numbers (TmTable.kt, TmData.kt)

```cpp
const std::vector<tmui::TableColumn> columns = {
    {.title = "Number", .width = 112.f}, {.title = "Name"}, {.title = "Size", .width = 88.f, .end = true}};
tmui::addTableHeader(panel, columns);
tmui::TableRow row(panel, columns);
row.setText(0, "0x8000", true).setText(1, "Sample").setText(2, "16", true);
row.onClick([&] { open(1); });
// In a lazy column: tmui::TableRow::fill(element, columns) in the render function
```

```html
<tm-stat-tile label="Open" value="18" icon="tool" caption="4 waiting" attention="true"/>
<tm-count-bar label="Done" count="5" total="18" tone="success"/>
<tm-key-value label="Address" value="0x0008_4F20" numeric="true"/>
<tm-key-value label="State"><tm-badge tone="success">Ready</tm-badge></tm-key-value>
```

- Columns have a fixed `width` (dp) or share what's left by `weight`. `end` lines a column up on the right, for
  numbers; `setText(i, text, true)` sets numbers in the monospace face. `cell(i)` takes anything else.
- A stat tile's value shrinks in 2 dp steps (to 14 dp at least) when it doesn't fit, rather than being cut off.
  `attention` turns it red.
- A count bar's fill stops at the total.

## Log terminal (TmLogTerminal.kt)

```cpp
tmui::LogTerminal log(screen, {.title = "app — server", .status = "Live"});
log.setLines(lines);            // std::vector<tmui::LogLine>: sequence, time, level, tag, message, stack trace
log.append(line);               // follows it while scrolled to the bottom
log.setHighlight(searchText);   // marks matches, ignoring case
```

- Always on the palette's dark colors (`--tm-terminal-*`), in light mode too.
- Lines don't wrap; it scrolls sideways. Stack traces go under their line.
- Click selects a line, drag or Shift+click selects lines between, Ctrl+A all of them, Escape none. Ctrl+C (Cmd+C
  on macOS) copies them as text, as `formatLogLine` writes them. `selectedText()` and `copySelection()` do the same
  from code.
- It's a lazy column inside, so 100,000 lines are fine.

## Navigation (TmAppShell.kt, TmNavigation.kt, TmStepper.kt)

```html
<tm-app-shell value="main">
    <tm-option value="main" icon="home">Main</tm-option>
    <tm-option value="settings" icon="settings">Settings</tm-option>
    <tm-list-row slot="footer" title="Dana W." subtitle="Admin" icon="user"/>
    <div id="screen">...</div>
</tm-app-shell>
<tm-top-bar title="Main" subtitle="This device">
    <tm-icon-button slot="navigation" icon="sidebar" label="Show or hide the sidebar"/>
    <tm-icon-button icon="bell" label="Notifications"/>
</tm-top-bar>
<tm-stepper current="1" reachable="2"><tm-option>Open</tm-option><tm-option>Check</tm-option>...</tm-stepper>
```

```cpp
tmui::AppShell shell(document->GetElementById("shell"));
shell.onSelect([&](const std::string& place) { show(place); });
tmui::Stepper(document->GetElementById("steps")).onSelect([&](int step) { openStep(step); });
```

- The app shell follows the size class: a nav rail beside the screen in wide windows (its top button expands it
  to show labels), a bottom bar floating over the screen in compact ones. It doesn't know about routes: give it
  the places and the open one, and listen for picks. Its other children are the screen.
- `tm-nav-rail` and `tm-bottom-nav` work on their own too, as choices (`value`, change events). A rail's
  `slot="header"` and `slot="footer"` children go above and below the places; `toggle="true"` adds the expand
  button.
- Snackbars sit above a bottom nav on screen.
- Steps before `current` show a check. Those up to `reachable` can be opened; later ones can't.

## Files (TmPathField.kt, TmDropZone.kt)

```html
<tm-path-field label="Save to" placeholder="Next to each video" path="/home/dana/Videos" clearable="true"
               browse-action="pick-folder"/>
<tm-drop-zone hint="Drop to add"><tm-empty-state title="No videos yet" message="Drop videos or folders here"/></tm-drop-zone>
```

```cpp
tmui::PathField field(document->GetElementById("save-to"));
field.browseForFolder({.title = "Save converted videos to"}).onChange([&](const std::string& path) { save(path); });
// or field.onBrowse([&] { ... }) to open a picker of the app's own
tmui::DropZone(document->GetElementById("drop")).onDrop([&](const std::vector<std::string>& paths) { add(paths); });
```

- The path is read only, since it's picked rather than typed. The × clears it and sends a change event with an
  empty value. `browseForFolder` and `browseForFile` open the platform's picker in the current folder; a pick sets
  the path and sends a change event, cancelling changes nothing.
- `tmui::App` gives drop zones the window's file drops (SDL's drop events): the zone under the pointer is
  outlined in the accent color with its hint while files are over it. Apps with their own loop call
  `dragFilesOver`, `dragFilesEnd` and `dropFiles`.

## Screenshots (Linux arm64)

| Dark, two columns | Messages | Light, Copper, reduce transparency, one column |
|---|---|---|
| ![dark](phase3/gallery-dark.png) | ![messages](phase3/messages-dark.png) | ![light](phase3/gallery-light-compact.png) |

| Fields | Choosing and search | Fields, light |
|---|---|---|
| ![fields](phase3/fields-dark.png) | ![choosing](phase3/choosing-dark.png) | ![fields light](phase3/fields-light.png) |

| Lists and tabs | Lists, light | Panels and headers |
|---|---|---|
| ![lists](phase3/lists-dark.png) | ![lists light](phase3/lists-light.png) | ![panels](phase3/panels-dark.png) |

| Two step delete | Edit one value | Snackbar | Full screen |
|---|---|---|---|
| ![delete](phase3/dialog-delete.png) | ![edit](phase3/dialog-edit.png) | ![snackbar](phase3/dialog-snackbar.png) | ![full screen](phase3/dialog-fullscreen.png) |

| Tables and steps | Numbers | Log terminal |
|---|---|---|
| ![tables](phase3/tables-dark.png) | ![numbers](phase3/numbers-dark.png) | ![logs](phase3/logs-dark.png) |

| Navigation | Navigation, light | Files |
|---|---|---|
| ![navigation](phase3/navigation-dark.png) | ![navigation light](phase3/navigation-light.png) | ![files](phase3/files-dark.png) |
