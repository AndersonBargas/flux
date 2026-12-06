# Flux data format

Flux stores one tab-separated text file on the default SolarOS volume:

```text
/.flux.tsv
```

The Settings screen shows the resolved path (for example
`/sdcard/.flux.tsv`). Every field is UTF-8; tabs, CR, and LF inside names are
replaced with spaces when writing. The file is rewritten as a whole after every
change.

## Header

```text
FLUX<TAB>1
```

The second field is the format version. A file without this header is treated
as unreadable and the app starts empty (with an error toast). Unknown lines are
ignored.

## Settings

```text
L<TAB>0|1              language: 0 = EN-US, 1 = PT-BR
C<TAB>0|1              symbol:   0 = $,     1 = R$
K<TAB>0|1              Flux keyboard: 0 = SolarOS screen keyboard, 1 = Flux
```

All are optional; missing lines use the defaults above. The keyboard default is
off, so existing files use the SolarOS screen keyboard until the setting is
turned on.

## Accounts (C/C)

```text
A<TAB>id<TAB>initial_cents<TAB>nickname<TAB>bank<TAB>owner
```

- `initial_cents` is a signed integer in centavos, for example `20000` for
  `200.00` and `-1500` for `-15.00`.
- Names can contain spaces and Latin-1 characters, but not tabs.

Example:

```text
A	1	20000	PicPay	PicPay	Anderson
A	2	352140	MercadoPago	Mercado Pago	Andrea
```

## Reusable entries

```text
E<TAB>id<TAB>flow<TAB>has_amount<TAB>amount_cents<TAB>name
```

- `flow`: `0` = expense/out, `1` = income/in.
- `has_amount`: `1` if `amount_cents` is meaningful, `0` for an amount chosen
  at confirmation.
- `amount_cents` is ignored when `has_amount` is `0`.

Example:

```text
E	1	0	1	12000	Academia
E	2	0	0	0	Mercado
```

## Recurring rules

```text
R<TAB>id<TAB>entry_id<TAB>days_mask<TAB>shift<TAB>account_id
```

- `days_mask` is a decimal 32-bit mask. Bit `day - 1` selects that day; bit 0
  is day 1, bit 30 is day 31. `0x7FFFFFFF` (2147483647) is all 31 days.
- `shift`: `1` moves an expense to the next business day or income to the
  previous business day.
- `account_id` may be `0` for “choose at confirmation”.

Example — Academy on day 20 with the MercadoPago account:

```text
R	1	1	524288	0	2
```

## Transactions

```text
T<TAB>id<TAB>flow<TAB>amount_cents<TAB>date<TAB>settled<TAB>rule_id<TAB>occurrence<TAB>account_id<TAB>name
```

- `date` is the record/confirmation date, `YYYY-MM-DD`.
- `settled`: `1` means paid (expense) or received (income) and counts toward
  the account balance; `0` is pending.
- `rule_id` is `0` for one-off entries and the rule ID for a confirmed
  recurring occurrence.
- `occurrence` is the scheduled date for a recurring transaction and
  `0000-00-00` for one-off entries. The pair `(rule_id, occurrence)` is used to
  hide the reminder once confirmed.
- `account_id` must reference an account for a transaction created by the UI.

Example:

```text
T	1	0	1000	2026-12-10	1	0	0000-00-00	1	Cafe
T	2	0	12000	2026-12-20	1	1	2026-12-20	2	Academia
```

## Limits

| Field | Limit |
| --- | --- |
| Accounts | 16 |
| Entries | 48 |
| Rules | 48 |
| Transactions | 192 |
| IDs | 1–65535, assigned incrementally |
| File | 32 KiB |

## Reading and editing safely

- Stop the app (or use a copy) before editing the file on another machine.
- Keep tabs as separators; do not add spaces around them.
- Keep IDs unique. A missing referenced entry or account makes the dependent
  line or rule ineffective.
- The app overwrites the file after the next change, so keep a backup if you
  want to preserve manual edits.
- To back up, copy `/.flux.tsv` from the SD card; the Settings screen shows the
  actual path.
