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

// One CRLF-terminated line for callers that redirect the GUI's output.
inline constexpr const char* kGuiCliHint =
    "请不带参数打开 burndot-jisu.exe。在“设置 → 关于”中可以查看版本或报告问题。\r\n";

}  // namespace burndot
