# Changelog

## Unreleased

- The Windows x64 ZIP now includes the floating-ball app, `burndot-jisu.exe`, as its only executable. Developers can still build the command-line tool from source on Windows and Linux.

## 0.6.0-jisu1

- Sync BurnDot v0.6.0 (upstream commit `c7bbc4871474b8115a402bffde57172bd3fdb93b`). The fork retains its independent data directory, executable names, Chinese interface and local advertising preferences.
- Integrate the rebuilt ball, card and modeless Settings, light/dark themes, BITE and Pixel skins, local skin files and the new Sources page with the fork's ad controls.
- Add Google Antigravity usage, streamed Codex logs, safer settings and cache writes, improved report redaction and per-installation single-instance handling.

- Added a Chinese offline arcade with an exact-total shopping puzzle and a parcel matching game. Open it from a notice or the ball menu. Scheduled ads pause during play.
- Added four playable parody campaigns, three original product and drama images embedded in the Windows executable, and a ball-menu screening room for previewing each campaign.
- Added on-device coupon reveals, a three-part office drama, blind-box unboxing, new ticker headlines and gag results. Every notice has a direct disable button.
- Added a clickable campaign banner above the usage panel's range controls. At the default intensity it rotates every ten seconds and pauses while hovered or keyboard-focused. Its disable button turns off ads throughout the app.
- App-drawn desktop notices now stack upward from the work area's bottom-right corner and avoid the floating ball. At the default intensity the first notice arrives six to ten seconds after the splash closes. Click its action button to continue the campaign.

## 0.5.1-jisu1

- Based on BurnDot 0.5.1 (https://github.com/wwmogu/BurnDot).
- Renamed the product to BurnDot 极速版 (`burndot-jisu.exe`, `burndot-jisu-cli.exe`, `burndot-jisu-data`, `burndot-jisu-home.txt`, `BURNDOT_JISU_DATA_DIR`) so it does not share files with an official BurnDot install.
- The UI, first-run dialog, menus, Settings, report window, errors, and CLI help are Chinese only. The language setting was removed. JSON field names stay in English (`schemaVersion` 1).
- Added satirical, hard-coded, offline fake ads (splash, popups, ticker, one-click gags, fake membership page). Every ad is labelled 「广告 · 仅为讽刺」. Ads can be turned off from the ball menu or Settings. `ads.json` is written only if a data folder was chosen.
- Popup placement now avoids overlapping another visible popup when the work area has room.
- One-click Clean / Boost result text uses a full-width, taller button so Chinese (and English) results fit instead of covering the other button.
- The main README.md is Chinese. This is a satirical unofficial fork, not official BurnDot.
