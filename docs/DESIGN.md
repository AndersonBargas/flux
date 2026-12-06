# Flux design notes

Flux is a foreground SolarOS application (lifecycle ABI 2) written in C. It
owns one display surface, one touch queue, one data file, and a worker. There is
no dynamic allocation, no background task, and no network.

## Layers

```text
main.c                     SolarOS foreground service, manifest, event loop
  ├─ app.c                 screen state, actions, forms, persistence triggers
  │   ├─ book.c            accounts, entries, rules, transactions, reminders
  │   ├─ dates.c           calendar math, Brazilian holidays, business days
  │   ├─ money.c           BRL formatting and parsing
  │   ├─ store.c           TSV serialization
  │   └─ i18n.c            EN-US / PT-BR strings, dates, day summaries
  ├─ screens.c             six screens, lists and forms
  ├─ modals.c              keyboard, keypad, date picker, picker, confirmation
  ├─ canvas.c              u8g2 canvas over SolarOS's 1-bit XBM frame
  ├─ ui.c                  text, fields, buttons, icons, cards, footer
  └─ compat.c              freestanding mem/str and 64-bit helpers
```

`main` is the only file that touches SolarOS services. Everything below it can
run on the host, which is how the preview and tap-driven tests work.

## Rendering

The Sticky's foreground `mono1` frame is row-major XBM: `stride =
(width + 7) / 8`, bit 0 is the leftmost pixel, one means black. u8g2 normally
uses a page layout of its own, so `canvas.c` supplies a custom low-level
horizontal/vertical line callback that writes the XBM layout directly. This
allows the u8g2 object to render into the host's frame with no extra 48 KiB
canvas and no transpose pass.

The app draws a complete frame, then exchanges it through the foreground
service. On e-paper the driver decides which regions actually pulse; the app
does not animate. Redraws happen only for state changes and toast expiry. A
20 ms worker loop polls touch, date changes, stop/suspend requests, and sleeps
otherwise.

Drawing is immediate-mode:

1. Clear the canvas.
2. Draw the current screen.
3. Register hit rectangles while drawing.
4. Draw any modal, registering its hits after the screen (and a full-screen
   blocker before its own controls).
5. Draw the toast.

Pointer release hit-tests the same rectangle that was pressed, with a 24 px
slop. If no action matches, a vertical drag changes the list page. Because
modal controls are registered after the base screen, reverse-order hit testing
keeps them on top without a separate dispatch tree.

## Screens and state

`flux_app_t` contains the book, settings, current screen and modal, form
buffers, page numbers, reminders, hits and toast. A screen is a small enum; a
modal is another enum. Navigation helpers set the screen and its back target.
Forms copy a book record into a form, edit the copy, then add or update on save;
this keeps the book consistent while a modal is open.

`flux_app_render` is called by both `main.c` and the host preview. It resets the
u8g2 surface, initializes the UI to the current language and currency, clears
hits, and calls the screen dispatcher.

## Persistence

Every mutation marks the book dirty and attempts a full-file rewrite through the
foreground `replace_file` service. The file is a versioned tab-separated text
file (see [DATA-FORMAT.md](DATA-FORMAT.md)). A failed write leaves the in-memory
book intact, shows an error toast, and is retried on the next save or on exit.
The app's Settings tile shows the resolved data path.

The fixed 32 KiB buffer is also the load buffer. The book's limits are chosen
so the worst-case file remains under 32 KiB.

## Recurring occurrences

A rule stores a 31-bit day mask, an optional business-day shift, an entry, and
an optional account. For a reminder on a given date, the app evaluates the
selected days of the previous, current, and next month. This catches:

- day 31 clamped to the end of a shorter month;
- an expense shifting across the month boundary;
- income on day 1 shifting back into the previous month.

The adjusted date must equal today for the reminder to appear. Duplicate
occurrences for one rule are collapsed. A confirmed occurrence is identified by
`(rule_id, due_date)`; if a transaction with that pair exists, the reminder is
hidden. The transaction's own date is the confirmation date, while its
`occurrence` field preserves the scheduled date.

Business days exclude weekends plus Brazilian national holidays and the
bank-observed Carnival Monday/Tuesday, Good Friday, and Corpus Christi. Easter
is computed for the Gregorian calendar and cached per year. The shift is capped
at ten days to keep the loop bounded.

## Input

Touch events are absolute or relative. The app stores the pressed control and
activates on release when the release hits the same control. Drags over lists
change pages. A pointer reset (session switch, queue overflow) clears the
pressed state without losing form data.

The foreground key queue is a secondary input path: UP/DOWN or LEFT/RIGHT page
through lists, and Escape closes a modal or returns to the previous screen.
The Sticky's long DOWN press remains the operating system's app-exit action.

Text fields can use either the SolarOS `screen-keyboard` job or the optional
Flux keyboard. The Flux keyboard is a QWERTY sheet with digits, symbols, common
Portuguese accents, shift, space, delete, cancel, and done. It is off by
default; when enabled, the app starts the SolarOS job with `visible=on` on the
first text focus, restarts it if it was hidden, and forwards printable keys,
backspace, and Enter into the focused form buffer. The screen keyboard is drawn
above the app and consumes its own touch panel. Amount fields use a numeric
keypad with a locale decimal separator; the opening-balance keypad also has a
sign toggle. Dates use a month calendar with year/month arrows, Today, and
Cancel. A picker sheet selects C/Cs or known entries.

If the SolarOS jobs service or screen-keyboard job is unavailable, Flux falls
back to its own keyboard for the focused field. All custom controls are drawn
with the same 1-bit primitives and registered as hits; a physical keyboard is
not required.

## Display scale

The UI is authored against an 800x480 virtual canvas. At display scale 2 the
logical canvas is 400x240; `ui` applies a half-coordinate transform and maps
the font hierarchy to smaller logical faces, so the same screens stay legible
instead of being cropped. The current responsive pass covers landscape; a
dedicated portrait arrangement is still to be done.

## Lifecycle

The manifest declares `RESUMABLE | POINTER_EVENTS`, a 12 KiB worker stack, and
a PSRAM admission minimum. `main` calls `enable_suspend`, handles
`suspend_requested` by flushing the data file and calling `suspend`, and
re-renders after resume with pointer state cleared. `stop_requested` exits the
loop, flushes, and returns; the host then unloads the module.

The worker never runs a callback after `main` returns. The only persistent
memory is the module's `.bss`; the host owns the frame buffers.

## Testing

- `tests/core_test.c` covers dates, holidays, money, storage round-trips,
  recurring dates (including February), deduplication, balance and delete
  protection.
- `tests/ui_flow_test.c` drives the real hit rectangles with synthetic taps:
  accounts, entries, rules, one-off and recurring entries, keyboard, keypad,
  date picker, picker, confirmations, settings and persistence.
- `tests/device_harness.c` implements a fake SolarOS foreground service and
  calls the real `main.c` loop: frame exchange, pointer routing, suspend/resume,
  calendar, path resolution, and stop.
- `tests/loader_probe.c` compiles SolarOS's loader validator against the built
  ELF and verifies the manifest, program headers, relocations, and imports.

The host preview renders every screen into PBM and was used to check the layout
at 800 × 480 in both languages.
