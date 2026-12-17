# BeQuattro (v1.2.0 — Haiku Native Spreadsheet, Fork of Atomo123)

# Atomo123

Native spreadsheet application (Excel-style) for Haiku, built with
Haiku's own APIs (Interface/Layout Kit, Locale Kit, Translation Kit) —
compatible with files produced by Microsoft Excel and
OpenOffice/LibreOffice through Translation Kit conversion add-ons.

![Atomo123 editing a real-world XLSX project form](screenshots/Atomo123_V0.8.0.png)

If Atomo123 saves you time, consider supporting development: [![Buy Me A Coffee](https://img.shields.io/badge/Buy%20Me%20A%20Coffee-atomozero-yellow?logo=buymeacoffee)](https://buymeacoffee.com/atomozero)

## Fork Enhancements & Changelog

This fork builds upon the original [Atomo123](https://github.com) project with usability, localization, and spreadsheet workflow improvements:

### UI, Localization & Usability (Base Fork Commit)
* **Native Haiku Locale Kit switching & Polish translation (`pl`):** Replaced the non-functional `LANGUAGE` environment variable with direct `B_CATALOG->SetTo(...)` loading, added full Polish (`Polski`) localization alongside all 12 built-in locales, and made **English** the universal fallback language when the system locale has no dedicated catalog.
* **Two-row toolbar layout:** Split the crowded single-row toolbar into two clean, logical rows—with font family (widened to 220 px) and font size selectors starting the second formatting row.
* **Vector icons across the entire menu bar:** Added `IconMenuItem` and `SubIconMenuItem` support so menu items and submenus display crisp 16×16 HVIF icons.
* **Automatic dark/light theme icon adaptation:** Monochrome text-formatting and grid icons automatically adapt their contrast to Haiku's active `B_PANEL_BACKGROUND_COLOR`.
* **Excel-style sheet headers & translated default tab:** Removed dotted resize handles from column/row headers in favor of clean continuous dividers with active column/row accent lines, and localized the default sheet name (`Arkusz1` / `Sheet1`).
* **Startup & window management:** Disabled the splash screen by default for instant startup, sized the initial window dynamically to 90% of the screen (centered), ensured `mimeset` runs during build, and fixed `App::QuitRequested()` so closing the window cleanly terminates the process in Deskbar.

### Stage 1: Excel Formula Compatibility & New Functions
* **New engine functions:** Added `COUNTBLANK(range)`, `RANDBETWEEN(bottom, top)`, `WEEKNUM(date, [return_type])` (supporting US Sunday-start `1`, Monday-start `2`, and ISO-8601 `21`), `FACT(number)`, and `MROUND(number, multiple)`.
* **Enhanced formula & sheet UX:** Added yellow bordered function argument calltip popups, mouse range selection (`A1:A5`) while editing formulas, direct arrow-key cell commit/navigation, double-click column/row border AutoFit, and 2D diagonal AutoFill with high-contrast preview.
* **Standard Excel aliases:** Added `AVERAGE`, `STDEV`, `VAR`, `RAND`, `ISNUMBER`, `WEEKDAY`, `CHAR`, and `CODE` mapped directly to the native calculation engine.

### Stage 2: Data Cleaning & Transformation Tools
* **Remove Duplicates (`Data > Remove Duplicates…`):** Interactive dialog allowing users to choose key columns and toggle header detection, removing duplicate rows in-place with full Undo/Redo support and summary statistics.
* **Text to Columns (`Data > Text to Columns…`):** Splits delimited cell text (semicolon, comma, tab, space, or custom delimiter, with consecutive-delimiter merging and live preview) across adjacent columns with full Undo/Redo support.

* **Multi-column & multi-row header drag selection:** Click and drag across column letters or row numbers to select multiple full columns or rows at once (with Shift-click range extension preserved).

* **Flicker-free header scrolling & instant toolbar tooltips:** Batched header invalidations inside `DisableUpdates()`/`EnableUpdates()` during `ScrollTo()` to eliminate column/row header flicker while drag-selecting off-screen, and reduced `BToolTipManager` show delay to 50 ms for instant toolbar icon tooltips.

### Stage 3: Flicker-Free External Headers, Smooth Auto-Scroll & Sheet Zoom (50%–200%)
* **Separate non-scrolling column & row headers (`SheetHeaders.h/.cpp`):** Moved column headers (`A, B, C...`), row headers (`1, 2, 3...`), and the top-left Select-All corner outside `BScrollView` so `ScrollTo()` never blits headers across the sheet, eliminating header flicker while preserving multi-header drag-selection, AutoFit double-click, and context menus.
* **Interactive Sheet Zoom (50%–200%):** Added a graduated status-bar zoom slider (`50%`–`200%`) with magnetic snapping to `100%`, a one-click `100%` reset button, and `Ctrl + Mouse Wheel` zooming synchronized across the grid and both headers.
* **Navigation & selection refinements:** Mapped `Home` directly to cell `A1`, updated Select-All (and the top-left corner button) to select the entire sheet (`A1:ZZ16384`), widened row headers to `48 px` for 5-digit row numbers, and added a `35 ms` off-screen drag auto-scroll timer.
### Stage 4: Built-in VBA Macro Editor
* **In-app VBA Macro Editor (`MacroEditorWindow`):** Added `Data > VBA macro editor…` with a fixed-width code editor with live light/dark-aware VBA syntax highlighting (keywords, spreadsheet objects, strings, comments, numbers), starter template, live `Run` execution on the active sheet, and native `.ascd` persistence (`ATMVBA1` inline module storage alongside existing `.xlsm` binary `vbaProject.bin` support).

### Stage 5: Interactive Function Wizard (`fx`)
* **Insert Function Dialog (`FunctionWizardWindow`):** Added an `fx` button next to the formula bar and `Formulas > Insert function (fx)…` with live search, category filtering (Math, Statistical, Logical, Text, Date & Time, Lookup, Financial, Information), signature/description preview, pre-filled argument insertion, interactive mouse range picker (`...`), and *Recently Used* function tracking.

* **External disk-based `.catalog` localization & stripped release binary (~1.8 MB):** Built `.catalog` files into `locale/catalogs/<signature>/` on disk instead of embedding all 13 languages into the executable, and stripped debug symbols prior to `xres` resource attachment so the binary shrinks from ~20 MB to ~1.8 MB while keeping full HVIF icon and function table resources.

* **Live font family preview in toolbar dropdown (`FontPreviewMenuItem`):** Renders each installed font family name in its own typeface inside the toolbar font selector (with safe plain-font fallback for symbolic/emoji fonts).

* **Tabbed Preferences dialog (`BTabView`):** Reorganized `PreferencesWindow` into three clean tabs (*General*, *Format & Numbers*, and *View & Status Bar* with a two-column status-bar statistics grid).

* **Refined Page Setup dialog layout (`PageSetupWindow`):** Redesigned into a full-size **Print Preview & Page Setup** window (`1140×700`) with high-resolution (`920 px`) live page preview, *Portrait / Landscape* page orientation selector, direct *Export PDF…* button, and stacked page-order options.

* **Format Painter & quick number-format toolbar buttons:** Added one-click *Format Painter* (copies `CellStyle` across any target selection with Undo/Redo support), *Thousands Separator*, *Increase Decimal*, and *Decrease Decimal* buttons.

* **Quattro Pro 9 / WordPerfect 9 style 72-swatch color picker (`ColorWindow`):** Replaced the cramped horizontal RGB sliders with a 12×6 curated swatch grid (grayscale + 5 luminance tiers across 12 hues), live `#RRGGBB` preview, double-click instant apply, and one-click *Default / None* reset.

* **Unified Format Cells dialog (`FormatCellsWindow`, `Ctrl+1` & context menu):** Added a 3-tab dialog (*Numbers* with live preview, *Font & Alignment*, and *Borders & Fill* with an interactive clickable cell-edge preview and color swatch tiles) accessible from `Format > Format cells…` (`Ctrl+1`) and right-click cell context menu.

* **Automatic URL/mailto link detection & quick Date/Time insertion (`Ctrl+;` / `Ctrl+Shift+;`):** Typing `http://`, `https://`, or `mailto:` into any cell automatically creates a clickable hyperlink; added `Insert > Current Date` (`Ctrl+;`) and `Insert > Current Time` (`Ctrl+Shift+;`).

* **Chart Wizard color palettes & auto-hide range picker (`ChartWindow`):** Added 5 one-click color palette presets (*Default*, *Vivid*, *Pastel*, *Ocean*, *Warm*), automatic window hiding during mouse range selection on the sheet, and automatic closing upon chart insertion.

* **Interactive Text / CSV Import Wizard (`CsvImportWindow`):** Added a live-preview CSV import dialog for `.csv`/`.tsv`/`.txt` files and `Edit > Paste CSV from clipboard…` supporting UTF-8, Windows-1250, ISO-8859-2, Windows-1252, auto/custom delimiters, quoted fields with embedded separators, start-row offset, automatic number/percentage detection, optional styled header row formatting, and automatic column-width fitting.

* **Excel-style AutoFilter popup (`AutoFilterWindow`):** Replaced the flat popup menu with an interactive filter dialog featuring column sorting (A→Z / Z→A), live search box, *(Select All)* toggle, scrollable checkbox value list, and blue active-filter header indicators.

* **Filtered CSV Export dialog (`CsvExportWindow`, `File > Export CSV…`):** Added configurable CSV export supporting *Visible rows only* (respecting active AutoFilter exclusions), *Selected range only*, UTF-8 (with/without BOM), Windows-1250, ISO-8859-2, custom delimiters, and proper field quoting.

* **Built-in multi-page PDF Export (`PdfExport`, `File > Export PDF…`):** Exports the active sheet (respecting AutoFilter visibility, cell colors, borders, bold/italic styles, gridlines, and automatic landscape/portrait layout) directly to crisp, selectable vector PDF 1.4 with full Polish diacritics with `application/pdf` MIME type.

* **Semantic spreadsheet vector icons (`IconCatalog::Render`):** Replaced misleading placeholder glyphs in the toolbar and main menu with crisp 4× supersampled spreadsheet icons (Σ AutoSum, Pivot grid, Insert Row/Column, Merge cells, Comment bubble, Conditional Formatting bars, and Currency coin).

* **Gnumeric-style ergonomics (`Duplicate Sheet`, `F4` `$A$1` cycling & `Multi-Column Sort`):** Added *Duplicate Sheet* in the sheet tab context menu, `F4` absolute/relative reference cycling during formula editing (`A1` → `$A$1` → `A$1` → `$A1`), and a 3-level *Custom Sort…* dialog with header-row awareness.

* **Subtotals (`Data > Subtotals…`), Polish UTF-8 sorting & lossless Undo/Redo:** Added group subtotal and grand total insertion/removal (`SubtotalsWindow`), Polish diacritic alphabetical ordering (`Ą Ć Ę Ł Ń Ó Ś Ź Ż`), and `Ctrl+Z` / `Ctrl+Y` lossless `Value` snapshots.

* **Row grouping & outline (`Data > Group Rows / Ungroup Rows` & row-header context menu):** Added interactive `[+]` / `[-]` collapse/expand brackets in the row header margin, keeping the group's top summary row visible when collapsed and automatically adjusting vertical scroll.

* **Formula parenthesis matching (`HighlightMatchingParens`):** Highlights matching `(` and `)` pairs in bold blue (or unmatched parentheses in red) in both the in-cell editor and the top formula bar.

* **Built-in multi-sheet OpenDocument (`.ods`) as primary format (`OdsBookIO`):** Made multi-sheet `.ods` the default save/load format directly inside BeQuattro (preserving all sheets, formulas, cell styles, colors, borders, and column widths without external translators), while retaining full `.ascd` compatibility.

* **Cell range Drag & Drop (`Move` & `Ctrl+Drag Copy`):** Grab any edge of the active selection border to move cells (or hold `Ctrl` to copy them) across the grid with live green target preview and full `Ctrl+Z` Undo support.

## Status

**v0.2.6 released; v0.2.7 in progress** — see [ROADMAP.md](ROADMAP.md) for the phased plan
and up-to-date status. In short: the calculation engine and legacy
Excel importer reuse and modernize the old BeOS **Sum-It** project
(community fork `OpenSumIt`), ported to build on modern 64-bit Haiku;
the UI is written from scratch in Interface/Layout Kit (the historical
pre-Layout-Kit UI code is not reused).

## Features

* Native Haiku GUI — Interface/Layout Kit only, no external toolkit
* Localized interface (English/Italian) via Haiku's Locale Kit
* Multi-sheet workbooks with a scrollable tab strip, like Excel/LibreOffice Calc
* Formulas with named functions (`SUM`, `IF`, `SUMIF`, ...) and cell/range references
* Cut/copy/paste through the real system clipboard, extended to multi-cell ranges
* Undo/redo, Find & replace, sort ascending/descending, fill down/right,
  Excel-style AutoFill (drag the selection handle to extend a series)
* Insert/delete rows and columns
* Bar charts and pivot tables
* Opens CSV/XLS/XLSX/ODS through Translation Kit add-ons (`BTranslatorRoster`
  picks the right one automatically); imports column widths and cell/column
  background/text colors from XLSX theme and direct styles
* Exports to CSV/XLSX/ODS, with XLSX/ODS writing live formulas (not just
  calculated values) for same-sheet references — legacy XLS is import-only
* Native ASCD/ASCB file format round-trips everything above (multiple sheets,
  charts, colors, column widths), not just cell values
* Registers itself as Tracker's preferred app for its supported file types, so
  double-clicking a spreadsheet opens it directly — without overriding a choice
  already made by the user or another app
* Opens each new file in its own window instead of replacing the one you
  already have open
* Toolbar built from real HVIF vector icons, grouped by category
  (File/Edit/Data/Insert) with separators, icon-only with tooltips
* No external dependencies beyond Haiku system libraries

## Quick start

```
cd ui
make
./Atomo123
```

To open CSV/XLS/XLSX/ODS files (not just the native ASCD format), install
the corresponding Translation Kit add-ons once:

```
cd translators/csv && make && make install
cd translators/xls && make && make install
cd translators/xlsx && make && make install
cd translators/ods && make && make install
```

`make install` copies the add-on to
`~/config/non-packaged/add-ons/Translators/`, where Atomo123's Translation
Kit finds it automatically.

To see a sample workbook (formulas, charts, formatting, frozen panes,
AutoFilter, a comment and a hyperlink), open
[`examples/Atomo123_esempio.ascd`](examples/Atomo123_esempio.ascd) — see
[examples/README.md](examples/README.md) for details.

## Repository layout

```
legacy/opensumit/   historical Sum-It/OpenSumIt source, patched to build on
                     64-bit Haiku (see PORTING_STATUS.md)
engine/              isolated calculation engine
translators/         Translation Kit add-ons for xlsx/ods/csv/xls
ui/                  native Interface/Layout Kit application
docs/                technical research, architecture, porting notes
```

## Build

Requires Haiku with GCC and standard system libraries (`libbe`,
`libtranslation`, `libtracker`).

The `ui` target additionally needs the **`glu_devel`** package. OpenGL
(Mesa) ships with the base Haiku system, but the GLU utility library
(`libGLU` + `GL/glu.h`) is a separate, optional package and is *not*
installed by default. `ui/Makefile` links against `-lGL -lGLU`, and
`ui/src/AtomGLView.cpp` — the animated 3D view used by the splash
screen — calls GLU functions directly (`gluNewQuadric`, `gluPerspective`,
`gluLookAt`, `gluSphere`, ...). Without `glu_devel` installed, `cd ui &&
make` fails at the link step with `cannot find -lGLU` (or, if only the
headers are missing, with `GL/glu.h: No such file or directory`).

The `translators/xlsx` and `translators/ods` targets additionally need the
**`expat_devel`** package. Both link against `-lexpat` and include `expat.h`
for XML parsing (MiniZip on top of zlib ships with the base system, expat
headers do not). Without `expat_devel` installed, `cd translators/xlsx &&
make` (or `translators/ods`) fails with `expat.h: No such file or directory`.

Install them once with:

```
pkgman install glu_devel expat_devel
```

Then build:

```
cd engine && make && make test                              # isolated engine
cd translators/<name> && make && make test && make install  # csv/xls/xlsx/ods
cd ui && make && make run                                   # the app (needs a graphical session)
```

### Secondary architecture (32-bit x86)

Every Makefile builds for the primary architecture (x86_64) by
default, but `CXX`/`CXXFLAGS` (and `AR` in `engine/Makefile`) are
overridable, and `packaging/build-hpkg.sh` accepts an `ARCH` variable
that drives the package name/architecture/`requires` line. Once
Haiku's x86 secondary-architecture toolchain is installed (`gcc_x86`/
`gcc_syslibs_x86` from HaikuPorts):

```
ARCH=x86 CXX=<secondary-arch-g++> packaging/build-hpkg.sh
```

No toolchain for a secondary architecture ships with this repository
or has been verified against it — this is unbuilt, untested
groundwork, not a supported 32-bit release.

## Documentation

- [ROADMAP.md](ROADMAP.md) — project phases and current status
- [docs/USER_GUIDE.md](docs/USER_GUIDE.md) — quick start + full guide for
  using the app (not for developing the code)
- [docs/RESEARCH.md](docs/RESEARCH.md) — initial technical research (Haiku
  APIs, file format libraries, Sum-It evaluation)
- [docs/ENGINE_API.md](docs/ENGINE_API.md) — isolated calculation engine
  architecture, stubs, bugs found
- [docs/TRANSLATORS.md](docs/TRANSLATORS.md) — CSV/XLS/XLSX/ODS translator
  architecture
- [docs/UI_ARCHITECTURE.md](docs/UI_ARCHITECTURE.md) — native app
  architecture, bugs found
- [legacy/opensumit/PORTING_STATUS.md](legacy/opensumit/PORTING_STATUS.md) —
  technical detail of the 64-bit port of the historical code

## Related work

A separate concept proposal by Jürgen Ihlau ("Haiku Office UI
Scaffold", August 2026) explores a shared project generator and UI
conventions across independently-developed native Haiku office apps —
this project and his own **LetterPro** are cited as examples. Not
adopted; kept here as a pointer for future discussion.

## License

New code in this project (`translators/`, `ui/`, `docs/`, `packaging/`) is
distributed under the **MIT** license — see [LICENSE](LICENSE).

Code under `legacy/opensumit/` comes from the Sum-It project (Copyright
1996-2000 Hekkelman Programmatuur B.V.) and is distributed under a 4-clause
BSD license, including the advertising clause — see
`legacy/opensumit/sum-it/Docs/Licence`. `engine/` extracts and modifies that
historical code (not a rewrite from scratch), so it stays under that same
4-clause BSD license, not MIT — see [LICENSE](LICENSE) for full detail. Any
binary distribution that includes `legacy/opensumit/` or `engine/` code must
honor the advertising clause.

## Development notes
> This software is developed with the assistance of LLM-based tools,
> under human review and testing, with passion for the Haiku platform.

## Support

If you find this project useful, you can buy me a coffee: [![Buy Me A Coffee](https://img.shields.io/badge/Buy%20Me%20A%20Coffee-atomozero-yellow?logo=buymeacoffee)](https://buymeacoffee.com/atomozero)
