# Web pages: quality check and refactoring concept (BeerCSS / Material 3)

Status: all seven steps done in version 0.4.2 (PRs #58–#64). A clean-up PR (#65) then did the leftovers: hidden attribute instead of style.display, inline styles and handlers, rem, shared state polling and Centre button, Help tables, status bar button contrast. Not done on purpose: partials for the help link and the notices (Crow's templates have no parameters for partials; the help links differ in target and text, the notices are made by scripts). The findings below describe the state before (0.4.1). Checked on 4 Dec 2026 against version 0.4.1.

## In short

BeerCSS is a ready-made set of Material 3 building blocks: buttons, cards, lists, sliders, fields. Today our pages use some of them, but in many places I built my own version instead, page by page. The concept is to:

1. **Fix the few real bugs** (section 2).
2. **Use the BeerCSS building block wherever there is one** for the job.
3. **Where BeerCSS has the right building block but it doesn't quite do what we need,** make our own variant of it, named `ht_<name of the BeerCSS block>`. Example: BeerCSS's help text under a field is `.helper`; ours, which doesn't run into the next field on a phone, becomes `.ht_helper`. So every own variant says which BeerCSS block it comes from.
4. **Collect all our own styles in one file** instead of nine places, so each thing is defined once.

That's done in seven small steps, one PR each, that you check on the phone (section 4.4).

**Scope:**
- all templates in `templates/`, `static/colors.css` and `static/fonts.css`;
- BeerCSS 3.12.13, as served by the Pi;
- the pages measured live on dacia in light and dark mode, at desktop and phone width.

## 1. Summary

The pages work, are consistent in wording, and are usable on a phone. Nothing sticks out sideways on any page at 375 px. The colour scheme is a proper Material 3 scheme with the extra roles success, warning and info, and the readouts in Barlow Condensed give the pages their own look.

Over many small fixes, however, the CSS has grown page by page:

| Measure | Now |
|---|---|
| `<style>` blocks in templates | 9 (one per page, plus the status bar's inside `<body>` on every page) |
| `style="…"` attributes | 21 |
| Show/hide through `element.style.display` | 11 places (because BeerCSS buttons ignore `hidden`) |
| Sizes in `px` / in `rem` | 132 / 22 |
| Fixed colours in templates | 7 (`#9e9e9e`, `#4caf50`, `#ff5252`, `#ffffff`) |
| `<i>` icons / of them hidden from screen readers | 94 / 0 |
| Field labels without `for=` (Config) | 10 (the checkbox and switch labels wrap their input and are fine) |
| Section cards made from `<fieldset>` / BeerCSS `<article>` cards | 7 / 0 |

The same thing is often built in different ways:
- **Notice boxes,** four ways: status bar, update notice, update running/result, Wi-Fi notice.
- **Lists,** two ways: Wi-Fi networks and signed-in devices.
- **Page headers,** three identical copies: login, PIN and portal.
- **Centre buttons,** three different markups.

Several BeerCSS components that would give the Material 3 look for free aren't used:
- the slider;
- the list;
- the card (`article`);
- the active marker in the navigation;
- the tonal button;
- heading sizes.

## 2. Bugs found

| # | Where | What | Effect |
|---|---|---|---|
| B1 | `status.html:7` | `<body class="dark">` is fixed. | The **home page is always dark**, even in light mode, while every other page follows the device. Measured: light mode, `/` has a dark background, the other pages light. |
| B2 | `menu.html` | No `active` class on the current page's link. | Material 3 navigation (rail, drawer, bottom bar) always marks where you are. BeerCSS supports it (`a.active`); we don't use it, so the menu never shows the current page. |
| B3 | Config | 10 field labels without `for=` (face model, detection size, face search, cores, width, height, frames per second, joystick device, address, port). In BeerCSS fields, the `<label>` comes after the `<input>` and doesn't wrap it. | Screen readers announce the fields without a name. Tapping the label doesn't focus the field. |
| B4 | All pages | Icons are font ligatures (`<i>help</i>`) without `aria-hidden="true"`. | Screen readers read out "help", "bolt", "save Save" and similar. |
| B5 | Login → page | The login keeps `next` but loses the `#part` (e.g. `/help#updates`). | After the login, the Help page opens at the top, not at the part you asked for. |

None of these is urgent. B1 and B2 are visible to every user, so they'd go first.

## 3. Findings by topic

### 3.1 Structure of the CSS
- **Page CSS in the templates.** Every page has its own `<style>`. The status bar's CSS sits in `statusbar.html`, so it lands in the `<body>` of every page and is sent again with every page instead of being cached.
- **Duplicates:**
  - `.field-help` in `config.html` and `wifi.html`;
  - `.live-note` in `adjust.html` and `config.html`;
  - `.login-head` / `.pin-head` / `.portal-head`, three identical rules;
  - the tinted notice box (`color-mix(… 16%, transparent)`) in `statusbar.html` (twice) and `help.html` (three times), while `wifi.html` uses the proper `*-container` colour roles for the same purpose.
- **Leftovers:** `adjust.html` still has `.field:has(> .helper)`, but there's no `.helper` on that page. `colors.css` mixes the colour scheme with component rules (carbon menu, readouts, help links).
- **Unused files** (not installed, but in the repository):
  - `static/stylesheet.css`, `static/fancypage.html`, `static/styles.html`, `static/test.html`, `static/topnav.html`;
  - `templates/example_chat.html`;
  - `RPiHTWebServer.cpp` (the old web server test with the compiler warning).

### 3.2 Use of BeerCSS components

| Our element | Now | BeerCSS / Material 3 has |
|---|---|---|
| Sections on Config and Adjust | `fieldset` + `legend` as an outlined box | Fieldsets are a form outline in BeerCSS, not a Material 3 component. Material 3 groups settings in **cards** (`article.border.round`) with a title row, or in lists. A fieldset only fits real forms (Camera, Joystick device and web server). |
| Adjust sliders | Native `input[type=range]` with `accent-color` | **M3 slider:** `<label class="slider"><input type="range"><span></span></label>`, with an optional value label (`.tooltip`). The track, handle and focus ring follow the theme and look the same in every browser. |
| Invert switches | Own wrapper `label.switch-row > span.switch` | `<label class="switch"><input type="checkbox"><span></span></label>` next to the text, in a `nav` or `.row`. |
| Wi-Fi networks | Own list (`.networks`, `button.net { all: unset }`), selection colour by hand | **M3 list:** `ul.list.border` with `li` (leading icon, `.max` text, trailing value). Hover/ripple with `.wave`; the selection as `li.active` or a `secondary-container` background. The device list on Config already uses `ul.list`, so the two lists look different today. |
| Notices (status bar, update notice, update result, Wi-Fi notice) | Four own designs, two of them with `color-mix` | One notice component using the colour roles: `error-container`, plus success, warning and info containers. BeerCSS only ships `.error-container`/`.primary-container`…, so the three extra roles need three matching classes in our colour file. |
| Help expansion panels | Own `details` styling (summary row, chevron, padding) | BeerCSS styles `details`/`summary` only partly. Keeping our own styling is fine, but in the shared CSS, and as a card (`article`) with a `summary` row like a list item. |
| Help texts under fields | Own `.field-help` paragraph (BeerCSS's `.helper` is positioned absolutely and ran into the next field on a phone) | Keep it: the right workaround. Define it once instead of twice. |
| Buttons in a group (Undo / Try / Save) | Two filled buttons next to each other | Material 3: **one** filled button per group for the main action. The second becomes tonal (BeerCSS: `button.fill`, i.e. secondary-container), and Undo becomes a text button (`.transparent`) or outlined (`.border`). |
| Show/hide | `style.display` everywhere, because BeerCSS sets `display` on buttons and `hidden` loses | One global rule `[hidden] { display: none !important; }` (today only in `wifi.html`), then the `hidden` attribute everywhere. |
| Page titles | `h5` on some pages, nothing on Config/Adjust, no `h1` anywhere | One title per page as `h1`. BeerCSS sizes it down with `class="small"` (headline small), so it looks like now but gives screen readers and search a proper outline. |
| Spacing | Mostly `px` | BeerCSS spacing helpers (`.small-margin`, `.medium-padding`, `.space`, `.small-space`) or a few `rem` steps in our own CSS (4/8/12/16/24 px as 0.25…1.5 rem). |
| Camera overlay colours | `#4caf50`, `#ff5252`, `#ffffff` | `var(--success)`, `var(--error)` and `var(--inverse-on-surface)`, so they follow light and dark. |
| Status bar fallback colour | `#9e9e9e` | `var(--outline)`. |

### 3.3 Typography and readability
- **Much running text uses `.small-text`** (12 px, Material 3 *body small*), for example the explanations on Config, the PIN notes and the Help introduction. On a phone that's hard to read. Material 3 uses *body medium* (14 px) for explanations and keeps *body small* for captions and secondary lines.
- **The readouts and readout labels in Barlow Condensed** are a good, deliberate brand choice: Material 3 allows an own typeface for display/label roles. Keep them, documented as brand tokens.
- **Heading levels jump** (`h5` → `h6`), and on Adjust the graph titles are `h6` inside a fieldset with a `legend`. That's fine visually, but there's no outline.

### 3.4 Colour and theme
- **`colors.css` is correct** and complete (light and dark, the surface container steps, three extra roles). Two changes:
  - split it into the colour scheme itself and the components (carbon menu, readouts, help links);
  - add the missing classes for the extra roles (`.success`, `.success-container`, `.warning-container`, `.info-container`, `.success-text`, …), like BeerCSS's own `.error-container`.
- **The carbon menu** always uses the dark scheme's colours, which is intentional for the brand. With the active marker (B2), its colours need checking: `--secondary-container` is already set to the dark value there, so it will work.
- **B1** (home page always dark) is the only real theme error.

### 3.5 JavaScript used by the pages (only as far as the HTML is concerned)
- **Four pages poll `/state` in their own loop,** at different rates: Status 200 ms, Config 100 ms, Wi-Fi setup 500 ms, Adjust its own. Each page also has its own `el()` helper. A small shared `static/app.js` would hold:
  - `el`, `show(id, on)`;
  - one `/state` poller that pages subscribe to;
  - the Centre button.
- **Inline `onsubmit="return false"`** in Adjust and Config: an event listener in the script is cleaner.

## 4. Refactoring concept

### 4.1 Principles
1. **BeerCSS first:** where BeerCSS has a Material 3 component, use its markup unchanged. Own CSS only for what BeerCSS doesn't have:
   - the status bar;
   - the joystick box and the graphs;
   - the camera overlay;
   - the readouts;
   - the carbon menu.
2. **Colour only through roles:** no `#hex` and no `color-mix` in templates. Every colour is a role: `--primary`, `--error-container`, `--success-container`, ….
3. **CSS in one cached file:** `static/app.css`, in sections (base, components, pages). A page's `<style>` only for something that really exists on that page alone.
4. **Partials for repeated markup:**
   - the brand header (login, PIN, portal);
   - the Centre button;
   - the help link next to a title;
   - the notice.
5. **Accessible by default:**
   - decorative icons get `aria-hidden="true"`;
   - every field gets a `<label for>`;
   - one `h1` per page;
   - show/hide with `hidden`.
6. **Derived components `ht_<beercss name>`:** if a BeerCSS component is the right one in principle but doesn't fully support what we need, we don't build a new one from scratch. Instead we make a derived component:
   - **Named after its base:** the class is `ht_` + the BeerCSS component's name, e.g. `.ht_helper` from `.helper`, `.ht_slider` from `.slider`, `.ht_list` from `.list`.
   - **Markup like the base:** it keeps the BeerCSS markup and base class (`<label class="slider ht_slider">`) and only adds or overrides what is missing.
   - **Documented in `app.css`:** each one under a heading with its base, what it changes and why, e.g. "`.ht_helper`, from BeerCSS `.helper`: in the normal flow instead of absolutely positioned, so a long help text doesn't run into the next field on a phone".
   - **Reviewed on BeerCSS updates:** when BeerCSS is updated, each `ht_` component is checked again; if BeerCSS now covers the need, it goes away.

   Components with no BeerCSS base at all (status bar, joystick box, graphs, camera overlay, readouts, carbon menu) are our own and keep plain descriptive names without `ht_`. So the prefix always means "derived from BeerCSS".
7. **No visible change without a reason:** the pages should look the same or more like Material 3, never different just for the sake of it. Every step is checked on the phone (375 px) and the desktop, in light and dark mode.

### 4.2 Target structure

```
static/
  colors.css   colour scheme only (light, dark, extra roles) + role classes
               (.success-container, .warning-container, .info-container, ...)
  app.css      base ([hidden], spacing steps, typography helpers),
               derived components ht_<beercss name> (ht_helper, ht_details,
               and ht_slider / ht_list only if needed), each with base and reason,
               own components (notice, status bar, page header, readouts,
               help link, carbon menu, data tables),
               page parts (joystick box, graphs, camera overlay)
  app.js       el(), show(), state poller, Centre button, 401 → login
templates/
  head.html        links app.css / app.js (instead of the inline fetch wrapper)
  menu.html        with active marker (the page passes its name)
  brand.html       logo + "Head Tracker" + subtitle (login, PIN, portal)
  notice.html      (if mustache partials with parameters are enough; else markup convention)
  statusbar.html   markup only, CSS in app.css
```

### 4.3 Component mapping (old → new)

| Old | New |
|---|---|
| `fieldset.border.round.label` + `legend` (non-form sections: Face detection, Wi-Fi, Access, Head tracking) | `article.border.round` with `<h2 class="small">Title <help-link></h2>`, or `h6` styling via BeerCSS classes |
| `fieldset` for real forms (Camera, Joystick device and web server, Join a network) | stays a `fieldset`, but inside the card, without its own outline (`fieldset.no-border` or a plain fieldset) |
| `.notice`, `.upd-note`, `.upd-running`, `.upd-last`, status bar halves | one `.notice` with a modifier `.notice.success / .warning / .info / .error` on the `*-container` roles; the status bar keeps its own layout and only uses the same colours |
| `.networks` / `button.net` | `ul.list.border` + `li.wave` (+ `li.active` for the chosen network); `ul.list.ht_list` only if BeerCSS can't show the chosen network or a disabled one |
| `ul.list` devices | stays, same list style as the networks |
| `input[type=range]` + `accent-color` | `label.slider` (BeerCSS M3 slider); the value stays in the readout next to the label; `label.slider.ht_slider` only if something is missing (e.g. the value display) |
| `.field-help` (config, wifi) | `.ht_helper`, derived from BeerCSS `.helper` (in the normal flow, so it takes the room it needs on a phone) |
| Help expansion panels (`.help-section`) | `details.ht_details`, derived from BeerCSS's `details`/`summary` (adds the card look, leading icon and chevron) |
| `span.switch` inside `label.switch-row` | `label.switch` + text, in `nav.wrap` |
| Undo / Try / Save | `button.transparent` (Undo), `button.fill` (Try, tonal), `button` (Save, filled) |
| `style.display = …` | `el.hidden = …` + global `[hidden]` rule |
| `#4caf50` / `#ff5252` / `#fff` / `#9e9e9e` | `var(--success)` / `var(--error)` / `var(--inverse-on-surface)` / `var(--outline)` |
| `.small-text` for explanations | normal body text; `.small-text` only for secondary lines (device list dates, captions) |

### 4.4 Steps (each one PR, each checked in the browser)

1. **Bugs and groundwork** (done in 0.4.2), small and visible: B1 (home page theme), B2 (active menu item), global `[hidden]` rule, fixed colours → roles, `aria-hidden` on icons, `for=` on labels. Remove the unused files.
2. **`app.css` and `app.js`** (done in 0.4.2): move all `<style>` blocks and the shared JavaScript out of the templates, without changing the look. Done: all styles, the sign-out redirect and the menu marker; the shared state poller and Centre button are left for a later step, because they change how the pages behave. Measure: the same screenshots before and after, at 375 px and 1280 px, light and dark.
3. **Notices and colour role classes** (done in 0.4.2, Material 3 container colours chosen): one notice component; the status bar, update notice, update result and Wi-Fi notice use it.
4. **Cards and headings** (done in 0.4.2): sections as `article` cards with `h1` (page) / `h2` (card) in BeerCSS sizes; real forms stay fieldsets inside them; the brand header as a partial.
5. **Lists** (done in 0.4.2): Wi-Fi networks as `ul.list`, same look as the device list.
6. **Adjust** (done in 0.4.2): M3 sliders and switches; the help texts as `field-help`; the button emphasis on Config and Adjust (one filled button per group).
7. **Typography pass** (done in 0.4.2): `.small-text` only for captions; check line lengths and spacing on a phone.

Steps 1 and 2 are pure quality work with no visible change except the bug fixes. Steps 3–7 change the look a little, towards Material 3, and are best reviewed by you on the phone after each step.

### 4.5 Risks and how to check
- **BeerCSS details:** the slider and list markup differ slightly between BeerCSS versions. Each component is first tried on dacia (test tracker over the SSH tunnel) before a page uses it.
- **Phone layout:** every step is measured at 375 px (nothing sticking out sideways, as in the Access card fix) and in both themes.
- **Captive portal:** `/portal` must keep working without the menu, and without internet: `app.css`/`app.js` are served by the Pi, like BeerCSS today.
- **Caching:** after an update the browser must load the new `app.css`. A version query (`app.css?v={{version}}`) avoids stale styles.

### 4.6 Not part of this concept
- **The page wording and layout ideas** (which settings go on which page).
- **A light/dark switch on the page:** the device setting decides, as now.
- **Replacing BeerCSS or the colour scheme.**
