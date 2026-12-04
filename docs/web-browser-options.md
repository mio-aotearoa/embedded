# Web vs Browser on the T-Deck

Two drawer tiles, on purpose:

| Tile | What it is |
|---|---|
| **Web** | wadamesh Reader: fetch + `htmlToText`, native scroll/keyboard |
| **Browser** | Lexbor via pinned `tactilebrowser_core` (`firmware/tdeck-plus/browser/`) |

Browser adds an LVGL 8.3 `RenderInterface`, HTTP(S) fetch with shared redirect handling, and
Duktape 2.7.0 for inline scripts (`document.write` / `title` / `console.log`). Scripts run
on the fetch worker with a 200 ms page-wide execution budget. HTTPS verifies certificates
against the shared ISRG Root X1 and X2 trust anchors used by wadamesh app requests.
HTTPS sites chaining to other root authorities are rejected until those roots are added
to `common/tls_roots.cpp`.
No DOM, no events, no external scripts/stylesheets/images.

Lexbor’s encoding tables are `const` (`patches/TactileBrowser/`) so ~760 KB
stays in flash instead of DRAM. Flash budget uses the single-app partition table
(`partitions_tdeck_browser.csv`).

Engine choice in short: TactileBrowser’s core has no `lv_*` calls and builds
under PlatformIO/LVGL 8.3; LVGL 9 engines (eBrowser, Agave) were not adopted.
See [`architecture.md`](architecture.md).
