# Compact Editorial — screen composition

Roadmap item 4 migrates the supported Flux screens to the shared Clay layout
and component contracts. The four supported Sticky modes are landscape and
portrait at scale 1 and scale 2. This is not a claim that every frame uses
one Clay command list: Home uses native Clay text commands, while other
screens compose nested layout trees and rasterize their leaves through U8g2.

## Screen coverage

- Home: editorial summary and navigation with optical text alignment.
- Registrations and settings: component-driven cards and sections.
- Accounts and balances: shared account row, separate portrait name, amount,
  bank and owner regions, and synchronized pagination.
- Entries and recurring rules: shared row contracts, independent portrait
  schedule, business-day adjustment and account metadata.
- Account, entry, rule and settlement forms: responsive body and pinned
  primary action, independent clear affordance for editable amounts.
- New transaction: responsive layout, prominent amount, account warning
  and unchanged monetary input semantics.
- Timeline and transaction details: separate metadata tracks in portrait,
  adaptive detail and action regions.
- Reminders: independent name/value, account, kind and confirmation regions.
- Keyboard, monetary keypad, calendar, pickers and confirmations: isolated
  editing surfaces and common component geometry. The native SolarOS
  keyboard receives its contextual editor without exposed underlying controls.
- Empty states, pagination and feedback: shared components.

## Verification

The native preview suite exercises 57 scenarios across four display modes.
It rejects Clay failures, invalid hit bounds and overlapping active hit
regions. Modal blockers intentionally exclude underlying controls from
the active-target overlap check. Compact tests additionally cover long
localized headers and up to four metadata tracks. The component gallery
continues to exercise isolated components.

Portrait account and recurring-rule rows trade density for readability;
pagination uses the same stride in rendering and event dispatch. Modal
surfaces intentionally hide the underlying form. Remaining emergency
geometry fallbacks are counted by the preview suite; the former manual
Home design has been removed.

## Next stage

Item 5 is visual acceptance, not another migration: inspect the native
bitmaps, grade appearance, usability, legibility, intuitiveness, visual consistency,
space utilization, Clay usage and finish. Acceptance requires 10/10 in each
criterion for every supported scenario and display mode; averages cannot
compensate for defects. Record evidence and address findings. Technical CI
success alone is not visual or physical-device approval. Arbitrarily long user-provided names still
require bounded text fitting. The preferred 80 logical pixel target is a
goal, not an achieved universal minimum. Validate on physical Sticky before
release, including the native SolarOS keyboard. A single declarative Clay
tree per frame and page buffering are possible future renderer work, not
requirements of this screen refactor.
