# Flux

Local-first personal finance for the **reTerminal Sticky** on **SolarOS**.

Flux is a native SolarOS C application: a single 1-bit canvas, large touch
targets, an optional Flux keyboard/keypad, the SolarOS screen keyboard, and a
small tab-separated data file. No network, no account, no background sync.

![Flux home](docs/screenshots/home-en.png)

| Reminders | Balance |
| --- | --- |
| ![Reminders](docs/screenshots/reminders.png) | ![Balance](docs/screenshots/balance.png) |

Portuguese is available in Settings. Amounts are always Brazilian reais; the
symbol setting changes only how they are written.

## Design

- [UX audit](docs/UX_AUDIT.md) — findings, evidence and physical-size analysis.
- [Design system](docs/DESIGN_SYSTEM.md) — tokens, components, type, touch and e-paper rules.
- [UX roadmap](docs/UX_ROADMAP.md) — incremental implementation plan and acceptance gates.
- [Responsive layout study](docs/RESPONSIVE_LAYOUT.md) — Clay/LVGL/Yoga/custom evaluation, five-size PoC and migration plan.

## What it does

- **New entry** — record an income or expense, choose a known entry or type a
  one-off name, set the date, amount and C/C, and mark it as already paid or
  received.
- **Timeline** — newest-first history with pending/paid state; open an entry to
  settle or delete it.
- **Balance** — current balance for each C/C and the combined total. Only
  settled entries affect the current balance.
- **Reminders** — recurring items expected today. “Done” records the entry and
  removes it from today's list. Recurring rules without a C/C ask for an
  account at confirmation; rules without a fixed amount ask for the amount.
- **Registrations** — C/C accounts, reusable entries, recurring expenses and
  recurring income.
- **Settings** — EN-US / PT-BR and `$` / `R$`.

The home screen shows an exclamation badge on Reminders only when something is
expected today. Without a due item the bell has no badge.

## Requirements

- Seeed Studio **reTerminal Sticky** (800 × 480 mono e-paper, GT911 touch).
- SolarOS with the **native modules** service, the full graphics stack, the
  `jobs` service, and the optional `screen-keyboard` job. The
  current `full` flavor includes both; the Sticky must expose `mono1`
  foreground video, pointer events, and `file_size` / `read_file` /
  `replace_file`.
- ESP-IDF **5.5.x** to build the module. The `espressif/elf_loader` managed
  component is fetched by the component manager.

The app targets the Sticky's native 800 × 480 horizontal surface and supports
the OS scale-2 400 × 240 compact canvas as a larger-type mode. Layouts are tuned
for those two horizontal canvases; other display sizes and portrait are not yet
supported or tested.

## Build

From this directory, with an ESP-IDF 5.5 environment exported:

```sh
idf.py set-target esp32s3
idf.py elf
```

The artifact is:

```text
build/solaros_native_flux.app.elf
```

Use `idf.py elf`, not `idf.py build`: this is a foreground module project, so
the normal firmware link has no `app_main` firmware entry point. `idf.py elf`
builds the shared-object-style module exactly as SolarOS expects.

The module imports only `solar_os_native_host_v1`. All renderer and data code,
fonts, and the small C runtime are inside the ELF. A host-side loader check is
available after building:

```sh
make loader-check   # needs a SolarOS checkout one directory up
```

## Install on the Sticky

Prebuilt modules are published on the repository's
[Releases](https://github.com/AndersonBargas/flux/releases) page. Download
`flux-<version>-reterminal-sticky.elf` and its `SHA256SUMS`, or build it
yourself as described above.

The signed catalog is not changed by this repository, so install the built ELF
manually:

1. Copy `solaros_native_flux.app.elf` to the device's default volume.
2. In the SolarOS shell, put it in the application module directory:

   ```text
   mkdir /modules/apps
   cp /sdcard/solaros_native_flux.app.elf /modules/apps/flux.elf
   ```

3. Launch it from a display shell:

   ```text
   flux
   ```

   or, without installing:

   ```text
   load /sdcard/solaros_native_flux.app.elf
   ```

Flux appears in SolarOS app discovery like other foreground applications. It
can be suspended and resumed with `Alt+Tab` / `Alt+Left` / `Alt+Right`, and
closed with `Ctrl+]` or the session controls.

The data file is `/.flux.tsv` on the default volume (normally the SD card).
Settings shows the resolved path. The file is written with the host's
backup/restore `replace_file` path; copy it elsewhere to back it up or inspect
it.

## Using Flux

### Mandatory fields

| Screen | Required |
| --- | --- |
| C/C account | nickname, bank, owner, opening balance |
| Reusable entry | name; type (income/expense); amount is optional |
| Recurring rule | a matching entry, at least one day; account and business-day shift are optional |
| New entry | date, amount, C/C; a name for one-off entries, or a known entry |
| Reminder confirmation | amount (prefilled when known), C/C if the rule has none |

A C/C's “name” is a nickname, not an account number. Example:

```text
PicPay      R$ 200.00     Anderson
MercadoPago R$ 3521.40    Andrea
```

### Recurring dates

- Days are 1–31. Day 31 means the last day of shorter months, so February
  schedules on the 28th or 29th.
- **Expenses** can move to the next business day when the selected day is not a
  business day.
- **Income** can move to the previous business day.
- Business days exclude weekends, Brazilian national holidays, Carnival,
  Good Friday, and Corpus Christi. The rule is evaluated per month, so a
  clamped 31st plus a shift can land in the following month.
- Setting a C/C on a recurring rule is optional. If it is not set, Flux asks
  for the account when the reminder is confirmed.

### Balance

`current = opening balance + settled income − settled expenses`.

Pending entries do not change the balance until they are marked paid or
received. One-off pending entries can be settled from Timeline → entry →
“Mark as paid/received”.

### Settings

- **Language**: EN-US (default) or PT-BR. It applies immediately.
- **Currency symbol**: `$` (default) or `R$`. This is a display glyph only;
  amounts remain Brazilian reais.
- **Flux keyboard**: off by default. When off, text fields use the SolarOS
  `screen-keyboard` job; Flux starts or restarts it with `visible=on` when a
  text field is focused. When on, Flux uses its own compact keyboard. If the
  SolarOS job is unavailable, Flux falls back to its own keyboard automatically.

## Limits and data

| Item | Limit |
| --- | --- |
| C/C accounts | 16 |
| Reusable entries | 48 |
| Recurring rules | 48 |
| Transactions | 192 |
| Data file | 32 KiB |
| Date range | 1970–2200 |

The data file is a tab-separated text file with a `FLUX` header. See
[docs/DATA-FORMAT.md](docs/DATA-FORMAT.md).

## Development

```sh
make test          # dates, money, recurring rules, storage
make ui-test       # tap-driven end-to-end UI flow on the host
make device-test   # fake SolarOS foreground service, suspend/resume, pointer
make preview       # renders every screen into build-host/screens/*.pbm
make elf-check     # validates build/solaros_native_flux.app.elf
```

`make preview` needs no hardware. The PBM frames are 1-bit and can be viewed or
converted with Pillow:

```sh
python3 -c "from PIL import Image; Image.open('build-host/screens/01-home.pbm').show()"
```

The device harness and preview use the same canvas code as the firmware, so
layout, hit testing, and the XBM frame format are exercised on the host. The
loader check compiles SolarOS's real `solar_os_native_elf.c` validator against
the built ELF and checks the manifest, relocations, and that only the host
symbol is imported.

Architecture notes are in [docs/DESIGN.md](docs/DESIGN.md).

## Releasing

Releases are tag-driven. The `release.yml` workflow checks that the tag is on
`main` and matches `version` in `module.toml`, runs the host tests, builds the
ELF with ESP-IDF 5.5.6, validates its imports and manifest, and publishes the
ELF plus `SHA256SUMS` on GitHub Releases.

After merging a version bump for `1.2.3`:

```sh
git switch main
git pull --ff-only
git tag -a v1.2.3 -m "Flux 1.2.3"
git push origin v1.2.3
```

The tag must be `vMAJOR.MINOR.PATCH` and its commit must be on `main`. The
workflow can also be started manually with an existing tag.

## Limitations

- Touch-first; every action has a touch target. Short UP/DOWN presses page
  through lists and Escape backs out on a keyboard (the Sticky's long DOWN
  press remains the OS app exit).
- Brazilian holiday rules are built in; other locales would need a holiday
  source.
- No transfers between C/Cs, no bank synchronization, no multi-currency, and no
  shared/cloud data.
- A recurring occurrence is one transaction; split bills need separate rules or
  a one-off entry.
- Full frames are submitted; the e-paper driver decides how much of the panel
  actually pulses.

## License

The Flux application is MIT-licensed. The vendored u8g2 subset is BSD-2-Clause,
and the bitmap fonts and native ABI headers come from SolarOS
(Apache-2.0). See [NOTICE.md](NOTICE.md) and
[main/vendor/u8g2/LICENSE](main/vendor/u8g2/LICENSE).
