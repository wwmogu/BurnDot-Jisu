# Security policy

## Scope

BurnDot reads local agent log files and prints totals. It does not run a server, does not accept network connections, and uploads nothing. Its only outbound request is the HTTPS price download you start yourself (see "Privacy" in `README.md`).

Reports that matter most: a way to make BurnDot read, write, or send something it should not (for example a path traversal, following a symlink, opening credential files), a crash or memory error triggered by a crafted log or price file, or a flaw in the price download (accepting non-HTTPS, unbounded download, overwriting `prices.json` with bad data).

## Supported versions

Only the latest release receives fixes.

## Reporting a vulnerability

Please report it privately instead of opening a public issue. Use GitHub's "Report a vulnerability" (private security advisory) on this repository's Security tab.

Please include the version shown in **设置 → 关于**, steps to reproduce, and, if a file triggers it, a minimal synthetic file. If the app cannot start, use the product version in the Details tab of the executable's properties. For a source-built CLI, use `--version`. Do not send real logs.

This is a volunteer project. There is no guaranteed response time or bug bounty.

## Release integrity

The Windows executable is unsigned. Verify the downloaded ZIP against `SHA256SUMS.txt` before running `burndot-jisu.exe`. Build from source if you prefer.
