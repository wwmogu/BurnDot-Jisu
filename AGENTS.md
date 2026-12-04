# AGENTS.md

This repository is **BurnDot 极速版** (`BurnDot-Jisu`), a satirical unofficial fork of [BurnDot](https://github.com/wwmogu/BurnDot) 0.6.0. The user-visible product is Chinese only. The canonical user README is **README.md in Chinese** (not English). Do not reintroduce a language setting or English UI copy. Fake ads stay hard-coded and offline; `ads.json` is written only inside the chosen data folder (`burndot-jisu-data` / `burndot-jisu-home.txt` / `BURNDOT_JISU_DATA_DIR`). The Windows release ZIP contains one executable, `burndot-jisu.exe`. The CLI is available in source builds. Do not write official BurnDot paths (`burndot-home.txt`, `BURNDOT_DATA_DIR`). Code comments, commit messages, this file, CONTRIBUTING.md, SECURITY.md and CHANGELOG.md stay in English.

The rest of this file is the upstream BurnDot agent guide, with names that still say BurnDot in examples.


Guidance for AI coding agents (and a fast orientation for new contributors) working on BurnDot.
Humans should start with [README.md](README.md). This file is English only.

## What this project is

BurnDot reads the usage logs that coding agents (Claude Code, Codex, Grok Build, Pi, DeepSeek Harness, Google Antigravity)
already write on the user's computer and reports token counts and an **estimated** cost.

- Windows users run `burndot-jisu.exe` for the floating ball and card (Win32 + Direct2D).
- Source builds provide `burndot-jisu-cli.exe` on Windows and `burndot-jisu` on Linux for text or JSON output.
- C++20, CMake, no package manager. Two vendored dependencies: yyjson and zstd.

## Helping someone install or use it

If the person wants to *use* BurnDot rather than change it:

1. Windows 10 or later, x64. Check the [BurnDot-Jisu releases](https://github.com/wwmogu/BurnDot-Jisu/releases)
   for a matching `BurnDot-Jisu-<version>-windows-x64.zip` and `SHA256SUMS.txt`.
   If the desired version has no package there, use the build instructions in `README.md`.
2. Verify the SHA256 (`Get-FileHash <zip> -Algorithm SHA256` in PowerShell), then extract anywhere.
3. Run `burndot-jisu.exe` to open the floating ball.
   The executable is unsigned, so SmartScreen may warn. If a `VCRUNTIME140.dll`
   error appears, install the Microsoft Visual C++ Redistributable (x64).
4. On other platforms, or if they prefer, build from source (see "Build and test").

Never upload, paste, or summarize the person's real agent logs anywhere; BurnDot exists to keep
them local. For a bug report, share counts and error text only.

## Repository map

| Path | Contents |
| --- | --- |
| `include/burndot/burndot.hpp` | Umbrella header for the public API of the core and platform libraries. Start here to read the API; code in this repository includes the module headers it uses instead. |
| `include/burndot/<module>.hpp` | One header per module (`source`, `record`, `parse`, `report`, `scan`, `paths`, ...). Each compiles on its own; the build checks this. |
| `include/burndot/{geometry,panel_layout,panel_model,refresh_state,skin,zones,control_kit}.hpp` | Pure layout, view-model, refresh-state, skin (colour roles and metrics) and Settings control-kit (keys, slider steps, scrolling) logic shared by the UI and the tests. No Win32 types. |
| `src/names.cpp` | Source registry (`kSources`), cost-mode and speed-tier names. |
| `src/files.cpp` | Log discovery (one discover function per source), the credential-name block list, file reading, zstd. Static library `burndot_platform`. |
| `src/{claude,codex,grok,pi,dsh,antigravity}.cpp` | One parser and one dedup function per source. |
| `src/load.cpp` | Scan driver: discovery, reading logs, thread pool, `usage-cache.json`. `burndot_platform`. |
| `src/scan_plan.cpp` | The pure scan steps `load_usage` calls: per-source counts and status, cache decision, dedup across sources, row statistics. |
| `src/pricing.cpp` | Price table lookup. No network. |
| `src/price_update.cpp` | The only network code (one HTTPS GET). Static library `burndot_net`. `burndot_core` does not link it. |
| `src/report_aggregation.cpp` | Builds reports and summarizes usage by period. |
| `src/report_output.cpp` | Formats reports as JSON and text. |
| `src/report_diagnose.cpp` | Formats `--diagnose` output, builds and scrubs problem reports, and creates GitHub issue links. |
| `src/time.cpp` | Timestamps, civil dates, embedded tz database. |
| `src/i18n.cpp` | UI string table (English and Chinese). |
| `src/paths.cpp` | Data folder pointer file and `settings.json`. `burndot_platform`. |
| `cli/` | Command-line entry points. |
| `ui/` | Windows-only window layer. Not built or tested on Linux. |
| `assets/` | Icon artwork (`burndot.svg` is the source; `ui/burndot.ico` is built from it, except its hand-tuned 16 and 24 px frames) and README screenshots (`screenshot-*.png`). |
| `tests/` | Unit tests with synthetic logs. Own tiny runner (`TEST`, `CHECK`, `CHECK_EQ`, `CHECK_NEAR`). |
| `data/` | `model_prices.json` and `tzdata.bin`, embedded at build time. |
| `scripts/` | Data rebuild, privacy scan, Windows packaging. |
| `third_party/` | Vendored yyjson (JSON parser) and zstd (reads `.jsonl.zst` logs; trimmed to `common/`, `compress/`, `decompress/`). Byte-identical to upstream; do not edit. |

## Build and test

Linux, full program (the CLI links `burndot_net`, which needs libcurl):

```sh
sudo apt install build-essential cmake ninja-build python3 libcurl4-openssl-dev
cmake -S . -B build -G Ninja
cmake --build build
./build/burndot_tests          # core tests; prints "N passed, 0 failed"; does not link libcurl
./build/burndot_net_tests      # price-update tests; links libcurl
python3 scripts/check_privacy.py  # prints "privacy scan ok"
python3 scripts/check_layers.py   # prints "layer check ok"
```

Linux, sanitizer build (GCC or Clang; includes vendored yyjson and zstd; UBSan errors are fatal):

```sh
cmake -S . -B build-sanitize -G Ninja -DBURNDOT_SANITIZE=ON
cmake --build build-sanitize
ctest --test-dir build-sanitize --output-on-failure
```

Linux, core library and the tests that do not call the price client, on a machine without libcurl:

```sh
sudo apt install build-essential cmake ninja-build python3
cmake -S . -B build -G Ninja -DBURNDOT_WITH_NET=OFF
cmake --build build
./build/burndot_tests
```

`BURNDOT_WITH_NET` defaults to `ON`. `OFF` does not look for libcurl or WinHTTP, and it does not build `burndot_net`, `burndot`, `burndot-cli`, `burndot_net_tests`, or `burndot_golden_cli` (so the `cli_golden` test is absent too). The CLI test (`tests/test_cli.cpp`) is part of `burndot_tests` only when the CLI is built.

Windows (MSVC, Visual Studio 2022). WinHTTP is linked by `burndot_net` only; no extra package:

```bat
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
```

`burndot_tests` and `burndot_net_tests` are built on Linux and Windows. On Windows run them with `ctest --test-dir build -C Release`. `ui/` has no automated tests, so a change
there must be described as hand-checked or unchecked. On Windows, the `card_shots` CTest test runs
`burndot_card_shots`, which renders the card and the ball from synthetic inputs to
`build/card-shots/*.png` through the app's own painters; use those files as before and after pictures
for a card or ball change. They are not compared against baselines. Never claim a Windows change was verified if you
only built on Linux.

The layer check runs as the `layers` CTest test and checks include boundaries between the core,
public headers, and UI. Libraries depend one way: `burndot_core` (pure logic, no OS headers) <-
`burndot_platform` (`src/files.cpp`, `src/paths.cpp`, `src/load.cpp`) <- `burndot_net` <- the
programs; the check also fails if `CORE_SOURCES` in `CMakeLists.txt` lists a file that may use OS
headers.

Before you finish a change, run the unit tests, privacy scan, and layer check, and keep the build
free of warnings (`-Wall -Wextra -Wpedantic`, `/W4` on MSVC).

Run the CLI golden comparison with `ctest --test-dir build -C Release -R cli_golden --output-on-failure`.
It builds a temporary synthetic home and compares JSON, text and diagnostic output, including stderr.
For an intentional output change, rebuild and run
`python3 tests/check_cli_golden.py build/burndot_golden_cli --update` (on Windows use
`python tests/check_cli_golden.py build/Release/burndot_golden_cli.exe --update`).
Review the diff in `tests/golden/` and rerun the comparison before committing it.

## Hard rules

These are product promises. A change that breaks one will be rejected.

1. **No telemetry, no analytics, no background network.** The only network code is
   `src/price_update.cpp` (the `burndot_net` library, not `burndot_core`). It runs only on an explicit
   user action, and it only does an HTTPS GET. `scripts/check_privacy.py` and `tests/test_privacy.cpp`
   fail the build if HTTP client names appear anywhere else. `burndot_core` does not link WinHTTP or libcurl.
2. **Write nothing until the user picks a data folder.** After that, write only inside that folder,
   plus the `burndot-home.txt` pointer beside the executable. No AppData, no `~/.config`.
3. **Logs are read-only.** Do not follow symlinks or reparse points. Do not open credential-like files
   (see `blocked_name` in `src/files.cpp`). Never read Codex `config.toml`.
4. **Costs are estimates.** A model with no known price is flagged by name. Never guess a price and
   never show an unknown model as free without the flag.
5. **Never commit real data.** No real logs, session ids, account names, machine names, or home paths.
   Fixtures are synthetic: use `alice`, `acme`, `/home/alice`. `scripts/check_personal_data.py` (run by
   `scripts/check_privacy.py`, the pre-commit hook in `.githooks/`, and the `privacy-gate` workflow)
   enforces this; never weaken it or add an allowlist entry to make a change pass. Commit author and
   committer e-mails must be noreply addresses; `scripts/check_commit_emails.py` (pre-commit hook and
   `privacy-gate`) enforces that.
6. **The JSON output is a contract.** `schemaVersion` is 1. Adding a field is fine; renaming or
   removing one needs a schema version bump and a changelog entry.

## Conventions

- **Language.** Source code, comments, commit messages, and every document except translated READMEs
  are English. Text shown by the application goes through the string table (next section).
- **Paths.** Convert paths to and from UTF-8 explicitly. On Windows `std::filesystem::path::string()`
  returns the ANSI code page, not UTF-8, and can throw. Use wide APIs plus the UTF-8 helpers.
- **Numbers.** Token counts are `int64`. Use `checked_add`; reject values that do not fit instead of
  wrapping.
- **Cache.** If a parser change alters the records produced for an unchanged file, increment
  `kParserVersion` in `src/load.cpp` so existing caches are discarded.
- **Style.** Match the surrounding file. Keep changes focused; one logical change per pull request.
- **Dependencies.** Adding one needs an MIT-compatible license, a full entry in
  `THIRD_PARTY_NOTICES.md`, and a reason.

## Application strings (i18n)

The program ships its own string table; there is no gettext or resource DLL.

- `src/i18n.cpp`: `kLines` holds `{id, English, Chinese}`. `tr(language, id)` returns the text.
- `ui/ui_strings.hpp`: a few window-only strings, same shape.
- Languages are `en` and `zh`. A new user-visible string needs both texts.
- Strings used by the Settings window or the card must also be listed in `settings_string_ids()` or
  `panel_string_ids()`; `tests/test_report.cpp` checks that every listed id has both languages.
- Chinese text inside these two tables (and in tests that check them) is expected. Everywhere else in
  the code, write English.

## Documentation layout

| File | Audience | Language |
| --- | --- | --- |
| `README.md` | Users and contributors. The canonical document. | English |
| `README_CN.md` | Chinese translation of the README. May lag; English wins on conflict. | Chinese |
| `AGENTS.md` | AI coding agents. | English |
| `docs/skins.md` (with the example `docs/examples/skins/pixel/skin.json`) | People who make skins. The skin file format; `skinFormat` 1 is a compatibility promise. | English |
| `CONTRIBUTING.md` (including the release checklist), `SECURITY.md`, `CHANGELOG.md`, `THIRD_PARTY_NOTICES.md` | Contributors and maintainers. | English |

Rules:

- Update `README.md` first. Then update `README_CN.md` in the same change when the edit affects
  install steps, privacy statements, or known limits.
- A further translation is a new file named `README_<LANG>.md` (for example `README_JA.md`) and a new
  entry in the language line at the top of every README. Do not translate `AGENTS.md`, code comments,
  or the other documents.
- The release zips contain `README.md`, `README_CN.md`, `CHANGELOG.md`, `LICENSE`, and
  `THIRD_PARTY_NOTICES.md`. If you rename or add one of these, update `scripts/package_windows.ps1`,
  `scripts/package_windows.sh`, and the release section of `CONTRIBUTING.md`.

## Common tasks

**Add a log source.** Add the enum value (`Source`, `kSourceCount`) and one registry row in
`kSources` (`src/names.cpp`): its key, label, mask bit, cost rule, environment variables, and its
parse, dedup and discover functions. Write the parser and dedup in a new `src/<name>.cpp` and the
discover function next to the others in `src/files.cpp`, which holds the folder-walking helpers, and
declare them in `include/burndot/parse.hpp` and `include/burndot/discover.hpp`. Then add a label in `src/i18n.cpp`, synthetic
tests, a CLI path flag if wanted, and a row in the README source tables. `parse_log_file`,
`discover_logs` and `load_usage` loop over the registry and need no change. `settings.json` stores a
bit mask per source, so existing bit positions must not move.

**Add a setting.** Add the field to `Settings`, read and write it in `src/paths.cpp`, add the control
in `ui/settings_pages.cpp` and apply it in `SettingsWindow::change` (`ui/settings_window.cpp`), and add its strings as described above.

**Refresh embedded data.** `scripts/refresh_prices.py` rebuilds `data/model_prices.json` from the
LiteLLM list. `scripts/build_tzdata.py` rebuilds `data/tzdata.bin` from the system zoneinfo.
`scripts/refresh_holidays.py 2026 2027` rebuilds `src/cn_holidays.inc` (Chinese public holidays, from
the holiday-cn data set); run it each autumn when the next year's notice is out and extend the year
list. The DeepSeek rates live in `src/pricing.cpp` and are dated; update the README when they change.

**Change the version.** Only maintainers do this. The version lives in `CMakeLists.txt`
(`project(... VERSION ...)`) and `kVersion` in `include/burndot/version.hpp`. The "Releasing
(maintainers)" section of `CONTRIBUTING.md` has the versioning rules (Semantic Versioning).

## Do not

- Do not edit `third_party/` or hand-edit `data/tzdata.bin`.
- Do not add files that BurnDot writes at run time (`usage-cache.json`, `settings.json`,
  `prices.json`, `burndot-home.txt`, `burndot-data/`) or build output (`build*/`, `dist/`,
  `*.zip`, `*.exe`) to the repository.
- Do not skip or weaken a test, the privacy scan, or the credential block list to make a change pass.
- Do not describe estimated costs as exact, and do not add speed or accuracy claims to the README that
  were not measured.
