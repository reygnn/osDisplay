# osDisplay

Project rules. The rules for all C projects, mwc as their reference, are in the global
CLAUDE.md.


## Build and test

Test inside mwc's `mwc-dev` distrobox; the host lacks grim.
`distrobox enter mwc-dev -- bash -lc 'cd ~/data/C-Projects/osDisplay && make test'`.

| Target | |
|---|---|
| `make` | osDisplay: `osd.c` and `numbers.c` on mtk from `mtk/` |
| `make check` | `tests/test_numbers.c` under ASan and UBSan, no compositor |
| `make test` | `tests/ui.sh`: osDisplay in a headless mwc's dock with a fake `/proc` (`OSD_PROC`), checked in screenshots; log in `build/ui.log`, osDisplay's own in `build/ui-osDisplay.log`, a failing screenshot in `build/ui-last.png` |

`make test` needs a built mwc with `build/vinput`, `build/pngtool` and `build/xdgc`
in `MWC_DIR` (default `../mwc`), the Adwaita cursor theme and the sisters built in
`../deskControl`, `../pulseControl` and `../digitalClock` (or `DESK`, `PULSE`, `CLOCK`),
or `SKIP_SISTERS=1`. Polling helpers come from mwc's `tests/lib.sh`. To check that a test fails without a fix, build the old sources elsewhere and run
`OSD=/path/to/old/osDisplay tests/ui.sh`.


## Rules

- `mtk/` is mtk, vendored with git subtree: changed in mtk's repository and taken
  with `git subtree pull --prefix=mtk`, never edited here.
- The window is as high as deskControl, pulseControl and digitalClock with the same
  font; a change to the layout keeps that, and the test compares it.
- The window never shrinks by itself, so the dock does not jump.
- Colours and bevels follow mwc and the sisters; a fix there is checked here too.
- A test client osDisplay needs belongs in mwc's `tests/`, not here.
- C lines at most 100 columns, tabs as 8, as in mwc.
