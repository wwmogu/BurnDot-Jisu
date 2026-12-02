# Changelog

## 0.5.1-jisu1

- Based on BurnDot 0.5.1 (https://github.com/wwmogu/BurnDot).
- Renamed the product to BurnDot 极速版 (`burndot-jisu.exe`, `burndot-jisu-cli.exe`, `burndot-jisu-data`, `burndot-jisu-home.txt`, `BURNDOT_JISU_DATA_DIR`) so it does not share files with an official BurnDot install.
- The UI, first-run dialog, menus, Settings, report window, errors, and CLI help are Chinese only. The language setting was removed. JSON field names stay in English (`schemaVersion` 1).
- Added satirical, hard-coded, offline fake ads (splash, popups, ticker, one-click gags, fake membership page). Every ad is labelled 「广告 · 仅为讽刺」. Ads can be turned off from the ball menu or Settings. `ads.json` is written only if a data folder was chosen.
- Popup placement now avoids overlapping another visible popup when the work area has room.
- One-click Clean / Boost result text uses a full-width, taller button so Chinese (and English) results fit instead of covering the other button.
- The main README.md is Chinese. This is a satirical unofficial fork, not official BurnDot.
