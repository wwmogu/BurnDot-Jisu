#include "cli.hpp"

#include "burndot/diagnose.hpp"
#include "burndot/discover.hpp"
#include "burndot/paths.hpp"
#include "burndot/price_update.hpp"
#include "burndot/report.hpp"
#include "burndot/scan.hpp"
#include "burndot/source.hpp"
#include "burndot/time.hpp"
#include "burndot/version.hpp"
#include "jisu/product.hpp"

#include <chrono>
#include <cstdlib>
#include <iostream>
#include <mutex>
#include <string>
#include <string_view>
#include <vector>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

namespace {

struct Args {
    bool help = false;
    bool version = false;
    bool json = false;
    bool no_cost = false;
    bool by_agent = false;
    bool update_prices = false;
    bool remember = false;
    bool portable = false;
    bool no_cache = false;
    bool diagnose = false;
    std::string section = "all";
    std::string mode = "auto";
    std::string timezone = "local";
    std::string week = "monday";
    std::string language = "zh";
    std::string speed = "auto";
    std::string data_dir;
    std::string price_url;
    std::string since;
    std::string until;
    std::vector<std::filesystem::path> claude;
    std::vector<std::filesystem::path> codex;
    std::vector<std::filesystem::path> grok;
    std::vector<std::filesystem::path> pi;
    std::vector<std::filesystem::path> dsh;
    std::vector<std::filesystem::path> antigravity;
    bool claude_set = false;
    bool codex_set = false;
    bool grok_set = false;
    bool pi_set = false;
    bool dsh_set = false;
    bool antigravity_set = false;
    bool exclude_cn_holidays = false;
};

void print_help() {
    std::cout << jisu::kProductName << " " << jisu::kProductVersion
              << "\n这是 BurnDot 的讽刺改编版（非官方）。读取本机 Claude Code、Codex、Grok Build、Pi、DeepSeek Harness 和 Antigravity\n"
                 "日志，统计 Token 用量和估计费用。不会上传用量。只有在你主动使用 --update-prices 时才会访问网络。\n"
                 "本版为纯中文界面，并带有全部写死在程序里的假广告，可随时关闭。\n"
                 "\n"
                 "用法：\n"
                 "  burndot-jisu                       今天、本周、本月的文字摘要\n"
                 "  burndot-jisu --json                稳定 JSON（schemaVersion 1）\n"
                 "  burndot-jisu --json --report daily 只输出一个时段，便于和其他工具对比\n"
                 "  burndot-jisu --diagnose            显示日志文件夹、文件数量和扫描耗时。不写入。\n"
                 "在 Windows 上请运行 burndot-jisu-cli.exe。burndot-jisu.exe 只会打开悬浮球窗口。\n"
                 "  burndot-jisu --update-prices       下载公开价格表（需明确执行）\n"
                 "\n"
                 "选项：\n"
                 "  --json, -j                 输出 JSON，而不是文字摘要\n"
                 "  --report all|daily|weekly|monthly|session\n"
                 "  --mode auto|calculate|display\n"
                 "                             auto：Claude、Grok 和 Pi 优先用日志里的费用；\n"
                 "                             Codex 和 Antigravity 用离线价格表。DeepSeek Harness 按高峰价估计（可能与账单不同）\n"
                 "  --exclude-cn-holidays      中国法定节假日按非高峰计价\n"
                 "  --timezone ZONE            local、UTC、UTC+8、UTC+09:30，或任意 IANA 名称\n"
                 "  --start-of-week DAY        monday（默认）到 sunday\n"
                 "  --since YYYYMMDD           起始日期（含），按所选时区\n"
                 "  --until YYYYMMDD           结束日期（含）\n"
                 "  --by-agent                 每行增加按代理的分解\n"
                 "  --no-cost                  省略费用字段\n"
                 "  --speed auto|standard|flex|fast|ultrafast\n"
                 "                             Codex 档位。auto 用日志里记录的档位，不会读 Codex 配置文件\n"
                 "  --language zh              本版只有中文，此选项会被忽略\n"
                 "  --data-dir PATH            缓存和 prices.json 的文件夹。未指定时不会写入\n"
                 "  --portable                 使用程序旁边的 burndot-jisu-data\n"
                 "  --remember-data-dir        把所选文件夹记在程序旁边\n"
                 "  --no-cache                 不读写 usage-cache.json\n"
                 "  --claude PATH              读取这个 Claude 数据或 projects 目录\n"
                 "  --codex PATH               读取这个 Codex 主目录（可重复）\n"
                 "  --grok PATH                读取这个 Grok 主目录（可重复）\n"
                 "  --pi PATH                  读取这个 Pi sessions 目录（可重复）\n"
                 "  --dsh PATH                 读取这个 DeepSeek Harness 主目录（可重复）\n"
                 "  --antigravity PATH         读取这个 Antigravity 存储或 brain 目录（可重复）\n"
                 "  --diagnose                 打印主目录、各日志文件夹是否存在、文件数量和扫描耗时。\n"
                 "                             不写入，也不访问网络。\n"
                 "  --update-prices            把价格表下载到数据文件夹\n"
                 "  --price-url URL            --update-prices 使用的 https 地址\n"
                 "  --help, -h                 显示本帮助\n"
                 "  --version                  显示版本\n"
                 "\n"
                 "未指定路径时，日志来自 CLAUDE_CONFIG_DIR 或默认的 Claude projects 目录、CODEX_HOME 或 ~/.codex、\n"
                 "GROK_HOME 或 ~/.grok、PI_CODING_AGENT_SESSION_DIR 或 ~/.pi/agent/sessions，以及 DSH_HOME 或 ~/.dsh。\n"
                 "Antigravity 使用 ANTIGRAVITY_DATA_DIR 或 ~/.gemini 下的本地存储。\n"
                 "未指定数据目录时，命令行优先使用 BURNDOT_JISU_DATA_DIR，再使用已保存的目录。\n"
                 "悬浮球只使用设置中选择的数据目录。\n"
                 "凭据、cookie 和认证文件永远不会被打开。\n";
}

bool take_value(int argc, char** argv, int& index, std::string& out, const char* name) {
    if (index + 1 >= argc) {
        std::cerr << "缺少参数值：" << name << "\n";
        return false;
    }
    out = argv[++index];
    return true;
}

bool parse_date_flag(const std::string& text, int& ymd) {
    std::string digits;
    for (char c : text) {
        if (c == '-') continue;
        if (c < '0' || c > '9') return false;
        digits.push_back(c);
    }
    if (digits.size() != 8) return false;
    const int year = std::stoi(digits.substr(0, 4));
    const int month = std::stoi(digits.substr(4, 2));
    const int day = std::stoi(digits.substr(6, 2));
    if (month < 1 || month > 12 || day < 1 || day > 31) return false;
    ymd = year * 10000 + month * 100 + day;
    return true;
}

// Environment text as UTF-8. On Windows getenv returns the ANSI code page, so read the wide value.
std::string env_utf8(const char* name) {
#if defined(_WIN32)
    std::wstring wide_name;
    for (const char* c = name; *c; ++c) wide_name.push_back(static_cast<wchar_t>(*c));
    const DWORD size = GetEnvironmentVariableW(wide_name.c_str(), nullptr, 0);
    if (size == 0) return {};
    std::wstring value(static_cast<std::size_t>(size), L'\0');
    const DWORD length = GetEnvironmentVariableW(wide_name.c_str(), value.data(), size);
    if (length == 0 || length >= size) return {};
    value.resize(static_cast<std::size_t>(length));
    return burndot::path_to_utf8(std::filesystem::path(std::move(value)));
#else
    const char* value = std::getenv(name);
    return value ? value : "";
#endif
}

std::filesystem::path home_dir() {
    std::string home = env_utf8("USERPROFILE");
    if (home.empty()) home = env_utf8("HOME");
    return burndot::path_from_utf8(home);
}

}  // namespace

int burndot_main(int argc, char** argv, std::optional<std::int64_t> now_ms, int parse_threads) {
    Args args;
    for (int i = 1; i < argc; ++i) {
        const std::string flag = argv[i];
        if (flag == "--help" || flag == "-h")
            args.help = true;
        else if (flag == "--version")
            args.version = true;
        else if (flag == "--json" || flag == "-j")
            args.json = true;
        else if (flag == "--no-cost")
            args.no_cost = true;
        else if (flag == "--by-agent")
            args.by_agent = true;
        else if (flag == "--update-prices")
            args.update_prices = true;
        else if (flag == "--remember-data-dir")
            args.remember = true;
        else if (flag == "--portable")
            args.portable = true;
        else if (flag == "--no-cache")
            args.no_cache = true;
        else if (flag == "--diagnose")
            args.diagnose = true;
        else if (flag == "--report") {
            if (!take_value(argc, argv, i, args.section, "--report")) return 1;
        } else if (flag == "--mode") {
            if (!take_value(argc, argv, i, args.mode, "--mode")) return 1;
        } else if (flag == "--timezone" || flag == "-z") {
            if (!take_value(argc, argv, i, args.timezone, "--timezone")) return 1;
        } else if (flag == "--start-of-week") {
            if (!take_value(argc, argv, i, args.week, "--start-of-week")) return 1;
        } else if (flag == "--since") {
            if (!take_value(argc, argv, i, args.since, "--since")) return 1;
        } else if (flag == "--until") {
            if (!take_value(argc, argv, i, args.until, "--until")) return 1;
        } else if (flag == "--language") {
            if (!take_value(argc, argv, i, args.language, "--language")) return 1;
        } else if (flag == "--speed") {
            if (!take_value(argc, argv, i, args.speed, "--speed")) return 1;
        } else if (flag == "--data-dir") {
            if (!take_value(argc, argv, i, args.data_dir, "--data-dir")) return 1;
        } else if (flag == "--price-url") {
            if (!take_value(argc, argv, i, args.price_url, "--price-url")) return 1;
        } else if (flag == "--claude") {
            std::string path;
            if (!take_value(argc, argv, i, path, "--claude")) return 1;
            args.claude.push_back(burndot::path_from_utf8(path));
            args.claude_set = true;
        } else if (flag == "--codex") {
            std::string path;
            if (!take_value(argc, argv, i, path, "--codex")) return 1;
            args.codex.push_back(burndot::path_from_utf8(path));
            args.codex_set = true;
        } else if (flag == "--grok") {
            std::string path;
            if (!take_value(argc, argv, i, path, "--grok")) return 1;
            args.grok.push_back(burndot::path_from_utf8(path));
            args.grok_set = true;
        } else if (flag == "--pi") {
            std::string path;
            if (!take_value(argc, argv, i, path, "--pi")) return 1;
            args.pi.push_back(burndot::path_from_utf8(path));
            args.pi_set = true;
        } else if (flag == "--dsh") {
            std::string path;
            if (!take_value(argc, argv, i, path, "--dsh")) return 1;
            args.dsh.push_back(burndot::path_from_utf8(path));
            args.dsh_set = true;
        } else if (flag == "--antigravity") {
            std::string path;
            if (!take_value(argc, argv, i, path, "--antigravity")) return 1;
            args.antigravity.push_back(burndot::path_from_utf8(path));
            args.antigravity_set = true;
        } else if (flag == "--exclude-cn-holidays") {
            args.exclude_cn_holidays = true;
        } else {
            std::cerr << "未知参数：" << flag << "\n";
            return 1;
        }
    }
    args.language = "zh";
    if (args.help) {
        print_help();
        return 0;
    }
    if (args.version) {
        std::cout << jisu::kProductId << " " << jisu::kProductVersion << "\n";
        return 0;
    }
    if (args.section != "all" && args.section != "daily" && args.section != "weekly" && args.section != "monthly" &&
        args.section != "session") {
        std::cerr << "未知的报告类型 '" << args.section << "'\n";
        return 1;
    }

    std::filesystem::path data_dir;
    if (!args.data_dir.empty())
        data_dir = burndot::path_from_utf8(args.data_dir);
    else if (args.portable)
        data_dir = burndot::portable_data_dir();
    else if (const std::string env = env_utf8("BURNDOT_JISU_DATA_DIR"); !env.empty()) {
        data_dir = burndot::path_from_utf8(env);
    } else
        data_dir = burndot::read_saved_data_dir();

    if (args.diagnose) {
        if (args.update_prices) {
            std::cerr << "--diagnose 不会访问网络\n";
            return 2;
        }
        burndot::LoadOptions load;
        load.parse_threads = parse_threads;
        load.discover.home = home_dir();
        burndot::read_source_env(load.discover, env_utf8);
        load.discover.roots_of(burndot::Source::Claude) = args.claude;
        load.discover.roots_of(burndot::Source::Codex) = args.codex;
        load.discover.roots_of(burndot::Source::Grok) = args.grok;
        load.discover.roots_of(burndot::Source::Pi) = args.pi;
        load.discover.roots_of(burndot::Source::Dsh) = args.dsh;
        load.discover.roots_of(burndot::Source::Antigravity) = args.antigravity;
        const bool named_source =
            args.claude_set || args.codex_set || args.grok_set || args.pi_set || args.dsh_set || args.antigravity_set;
        load.discover.set_loaded(burndot::Source::Claude, !named_source || args.claude_set);
        load.discover.set_loaded(burndot::Source::Codex, !named_source || args.codex_set);
        load.discover.set_loaded(burndot::Source::Grok, !named_source || args.grok_set);
        load.discover.set_loaded(burndot::Source::Pi, !named_source || args.pi_set);
        load.discover.set_loaded(burndot::Source::Dsh, !named_source || args.dsh_set);
        load.discover.set_loaded(burndot::Source::Antigravity, !named_source || args.antigravity_set);
        load.data_dir = data_dir;
        load.use_cache = !args.no_cache && !data_dir.empty();
        load.write_cache = false;
        std::mutex status_mu;
        auto say = [&](std::string_view line) {
            std::lock_guard<std::mutex> lock(status_mu);
            std::cerr << line << "\n";
            std::cerr.flush();
        };
        if (args.no_cache) {
            say("正在扫描日志。--no-cache 会读取每一个选中的文件。本命令不会写入。");
        } else if (load.use_cache) {
            say("正在扫描日志。未改动的文件来自用量缓存。本命令不会写入。");
        } else {
            say("正在扫描日志。还没有数据文件夹，因此会读取每一个选中的文件。本命令不会写入。");
        }
        load.discover.on_status = [&](std::string_view line) { say(line); };
        load.on_progress = [&](const burndot::FileProgress& progress) {
            say("正在解析 " + std::to_string(progress.done) + "/" + std::to_string(progress.total));
        };
        burndot::LoadOutput loaded = burndot::load_usage(load);
        std::string diagnose = burndot::format_diagnose(loaded.scan, loaded.warnings, args.language);
#if defined(_WIN32)
        // stdout is in text mode and turns each LF into CRLF, so drop the CR to avoid CR CR LF.
        std::erase(diagnose, '\r');
#endif
        std::cout << diagnose;
        std::cout.flush();
        return 0;
    }

    if (args.remember) {
        if (data_dir.empty()) {
            std::cerr << "使用 --remember-data-dir 时请同时指定 --data-dir 或 --portable\n";
            return 1;
        }
        std::string error;
        if (!burndot::write_saved_data_dir(data_dir, error)) {
            std::cerr << error << "\n";
            return 1;
        }
    }

    if (args.update_prices) {
        auto updated = burndot::update_prices(data_dir, args.price_url);
        if (args.json) {
            std::cout << "{\"schemaVersion\":1,\"updated\":" << (updated.ok ? "true" : "false") << ",\"message\":";
            std::string escaped;
            for (char c : updated.message) {
                if (c == '"' || c == '\\') escaped.push_back('\\');
                escaped.push_back(c);
            }
            std::cout << "\"" << escaped << "\"}\n";
        } else {
            std::cout << updated.message << "\n";
        }
        return updated.ok ? 0 : 3;
    }

    burndot::CostMode mode;
    if (!burndot::cost_mode_from_name(args.mode, mode)) {
        std::cerr << "未知的费用方式 '" << args.mode << "'\n";
        return 2;
    }
    burndot::SpeedTier speed;
    if (!burndot::speed_from_name(args.speed, speed)) {
        std::cerr << "未知的速度档位 '" << args.speed << "'\n";
        return 2;
    }
    int week = 0;
    if (!burndot::parse_week_start(args.week, week)) {
        std::cerr << "未知的一周起始日 '" << args.week << "'\n";
        return 2;
    }

    burndot::LoadOptions load;
    load.parse_threads = parse_threads;
    load.discover.home = home_dir();
    burndot::read_source_env(load.discover, env_utf8);
    load.discover.roots_of(burndot::Source::Claude) = args.claude;
    load.discover.roots_of(burndot::Source::Codex) = args.codex;
    load.discover.roots_of(burndot::Source::Grok) = args.grok;
    load.discover.roots_of(burndot::Source::Pi) = args.pi;
    load.discover.roots_of(burndot::Source::Dsh) = args.dsh;
    load.discover.roots_of(burndot::Source::Antigravity) = args.antigravity;
    const bool named_source =
        args.claude_set || args.codex_set || args.grok_set || args.pi_set || args.dsh_set || args.antigravity_set;
    load.discover.set_loaded(burndot::Source::Claude, !named_source || args.claude_set);
    load.discover.set_loaded(burndot::Source::Codex, !named_source || args.codex_set);
    load.discover.set_loaded(burndot::Source::Grok, !named_source || args.grok_set);
    load.discover.set_loaded(burndot::Source::Pi, !named_source || args.pi_set);
    load.discover.set_loaded(burndot::Source::Dsh, !named_source || args.dsh_set);
    load.discover.set_loaded(burndot::Source::Antigravity, !named_source || args.antigravity_set);
    load.data_dir = data_dir;
    load.use_cache = !args.no_cache && !data_dir.empty();

    burndot::LoadOutput loaded = burndot::load_usage(load);
    burndot::ReportOptions options;
    options.mode = mode;
    options.speed = speed;
    options.timezone = args.timezone;
    options.start_of_week = args.week;
    options.include_cost = !args.no_cost;
    options.by_agent = args.by_agent;
    options.section = args.section;
    options.language = args.language;
    options.exclude_cn_holidays = args.exclude_cn_holidays;
    if (!args.since.empty()) {
        int ymd = 0;
        if (!parse_date_flag(args.since, ymd)) {
            std::cerr << "无法解析 --since " << args.since << "\n";
            return 1;
        }
        options.since_yyyymmdd = ymd;
    }
    if (!args.until.empty()) {
        int ymd = 0;
        if (!parse_date_flag(args.until, ymd)) {
            std::cerr << "无法解析 --until " << args.until << "\n";
            return 1;
        }
        options.until_yyyymmdd = ymd;
    }

    burndot::Report report = burndot::build_report(loaded.records, loaded.prices, options);
    if (!report.error.empty()) {
        std::cerr << report.error << "\n";
        return 2;
    }
    for (const auto& warning : loaded.warnings) {
        const std::string text = warning.path.empty() ? warning.message : warning.path + ": " + warning.message;
        report.notes.push_back(text);
        if (!args.json) std::cerr << "警告：" << text << "\n";
    }
    if (!now_ms) {
        const auto elapsed = std::chrono::system_clock::now().time_since_epoch();
        now_ms = std::chrono::duration_cast<std::chrono::milliseconds>(elapsed).count();
    }
    burndot::Summary summary = burndot::summarize_current(loaded.records, loaded.prices, options, *now_ms);
    summary.notes = report.notes;
    if (args.json) {
        std::cout << burndot::report_to_json(report, args.section == "all" ? &summary : nullptr, options);
    } else {
        std::cout << burndot::report_to_text(summary, report, args.language);
    }
    return 0;
}
