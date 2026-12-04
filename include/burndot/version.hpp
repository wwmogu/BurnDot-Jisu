#pragma once

// Program version, schema version, and the fixed texts and links the programs share.

namespace burndot {

inline constexpr int kSchemaVersion = 1;
inline constexpr const char* kVersion = "0.6.0";
// Opened in the browser only after the user reviews a report. The program does not post it.
inline constexpr const char* kReportIssueUrl = "https://github.com/wwmogu/BurnDot-Jisu/issues/new";
inline constexpr int kGithubUrlLimit = 7500;

// burndot-jisu.exe is the Windows GUI program and only opens the ball.
// Any extra argument is a command. That executable does not run commands.
inline bool gui_exe_has_cli_args(int argc) { return argc > 1; }

// One line, CRLF, no dialog. The console program is burndot-jisu-cli.exe.
inline constexpr const char* kGuiCliHint =
    "burndot-jisu.exe 是悬浮球窗口。请运行 burndot-jisu-cli.exe 来使用 --help、--version、--diagnose 及其他命令。\r\n";

}  // namespace burndot
