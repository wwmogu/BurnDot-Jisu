#include "jisu/ads.hpp"

#include <cctype>
#include <fstream>
#include <sstream>

namespace jisu {
namespace {

struct Line {
    const char* id;
    const char* en;
    const char* zh;
};

const Line kLines[] = {
    {"adBadge", "Ad (parody)", "广告 · 仅为讽刺"},
    {"adClose", "Close", "关闭"},
    {"adEscHint", "Esc to close", "按 Esc 关闭"},
    {"splashTitle", "Lucky-user welcome reel", "恭喜幸运用户"},
    {"splashBody",
     "Thanks for opening this unofficial parody of BurnDot. Watch this splash for 5 seconds. No bundleware will be "
     "installed, and the 8.88 million tokens will not arrive.",
     "感谢打开这款非官方的 BurnDot 整活版。本则开机小广告仅供观赏 5 秒：不会安装全家桶，888 万 Token 也不会到账。"},
    {"pop1Title", "You qualified for the Speed Family Pack", "恭喜抽中「极速全家桶」体验资格"},
    {"pop1Body",
     "Includes a fake boot boost, imaginary memory compression, and a complimentary air membership. Nothing will be "
     "installed.",
     "内含开机加速、内存压缩和一份空气会员。点了也不会安装任何东西。"},
    {"pop2Title", "SVIP is 0.00 this week (still a joke)", "本周特价：开通 SVIP 只需 0.00 元"},
    {"pop2Body",
     "The payment button is painted on. The next popup will still appear.",
     "付款按钮是画上去的，下一则广告照样来。"},
    {"pop3Title", "Today's slacking quota looks complete", "检测到您今日摸鱼达标"},
    {"pop3Body",
     "We recommend the imaginary Slacking Shield. This is a joke and will not change your system.",
     "建议领取「摸鱼保护罩」。这是玩笑，不会改你的系统。"},
    {"pop4Title", "One-click boot boost is pre-warmed", "一键开机加速已预热完成"},
    {"pop4Body",
     "The fan is still the same fan. We will not install a startup item.",
     "风扇还是那个风扇。我们不会添加任何开机启动项。"},
    {"pop5Title", "Congratulations, you are user 100,001", "恭喜成为第 100001 位「快人一步」用户"},
    {"pop5Body",
     "The queue is made up, and so is the gift pack.",
     "排队是编的，礼包也是编的。可以关掉这则广告。"},
    {"pop6Title", "Token spend looks a bit toasty", "Token 烧得有点旺呀"},
    {"pop6Body",
     "A complimentary 'cooling service' has been booked. It does nothing. This is satire, not a bill.",
     "已为您预约「降温服务」，实际效果为零。这是讽刺，不是账单。"},
    {"pop7Title", "Found 3 skippable optimizations", "发现 3 个可优化项（均可忽略）"},
    {"pop7Body",
     "No viruses found, and no coupons either. Please go back to writing code.",
     "未发现病毒，也未发现优惠券。请继续写代码。"},
    {"pop8Title", "A deluxe skin is waiting to be unlocked", "您的「尊享皮肤」待解锁"},
    {"pop8Body",
     "The unlock button is fake, and the skin does not exist.",
     "解锁按钮是假的，皮肤也不存在。"},
    {"pop9Title", "A made-up startup checkup", "一份编出来的开机体验报告"},
    {"pop9Body",
     "Conclusion: we will not add anything to startup. This is not a system warning.",
     "结论：一个启动项都不会被我们添加。这不是系统警告。"},
    {"pop10Title", "Today's ad quota is already overfilled", "今日广告份额已超额完成"},
    {"pop10Body",
     "One more popup would be a 'super bonus'. You can also turn the ads off now.",
     "再弹一次就算「超级加倍」。当然也可以马上关掉广告。"},
    {"tick1", "Breaking: someone put a family pack inside a cost tracker (they did not; this is a joke)",
     "震惊！有人把全家桶装进了烧钱统计里（没有，这是玩笑）"},
    {"tick2", "Experts say dragging the ball left boosts boot time (it does not)",
     "专家建议：把悬浮球拖到左边能开机加速（不能）"},
    {"tick3", "Exclusive: tokens cost more than milk tea, and milk tea you can drink",
     "独家：Token 比奶茶还贵，但奶茶能喝"},
    {"tick4", "New study: the world still turns after you turn the ads off", "最新研究：关掉广告后世界依然转动"},
    {"tick5", "News: someone clicked One-click Clean, and not a single file went missing",
     "突发：有人点了「一键清理」，文件一个都没少"},
    {"tick6", "Rumor that SVIP removes ads; we checked, it is only a button", "传闻 SVIP 可免除广告，经核实只是个按钮"},
    {"tick7", "Live: a ticker is scrolling under your usage numbers for no practical reason",
     "现场直播：有人正在认真看这行滚动字"},
    {"oneClickClean", "One-click Clean", "一键清理"},
    {"oneClickBoost", "One-click Boost", "一键加速"},
    {"gagWorking", "Working… {n}%", "正在处理… {n}%"},
    {"clean1", "Saved 0 tokens (for entertainment only)", "已为您节省 0 个 Token（仅供娱乐）"},
    {"clean2", "Cleaned 0 files, because we will not touch your files", "已清理 0 个文件，因为我们不会动你的文件"},
    {"clean3", "Scan complete: found some humor and put it back", "扫描完成：幽默感已放回原处"},
    {"boost1", "Boost complete: efficiency +0.00%", "加速成功：效率 +0.00%"},
    {"boost2", "The imaginary fan is now at maximum", "想象中的风扇已调到最大"},
    {"boost3", "Optimization done. A walk would actually help", "优化完成。去散步更有用"},
    {"groupAds", "Ads", "广告"},
    {"adIntensity", "Ad intensity", "广告强度"},
    {"intensityOff", "Off", "关闭"},
    {"intensityMild", "Mild", "轻微"},
    {"intensityAnnoying", "Annoying", "烦人"},
    {"intensityBundleware", "Bundleware", "全家桶套装"},
    {"closeAds", "Close ads", "关闭广告"},
    {"disableAdsNow", "Disable ads now", "立即关闭广告"},
    {"memberTitle", "Subscribe to remove ads (not really)", "开通极速会员免广告（并不会）"},
    {"memberCaption", "This is a joke. Nothing will be charged.", "这是个玩笑，不会扣费。"},
    {"memberScan", "This pattern is not a scan code and cannot take payment.", "这不是扫码图案，也不能付款。"},
    {"memberPoor", "I'm broke — just turn them off", "我是穷人，直接关闭"},
    {"memberBack", "Keep the ads, I guess", "算了，继续看广告"},
    {"memberNote", "This page cannot take payment and has no links.", "本页面不会付款，也没有链接。"},
};

bool chinese(std::string_view language) {
    return language == "zh" || language == "zh-CN" || language == "zh-Hans";
}

std::string extract_json_string(std::string_view body, std::string_view key) {
    const std::string needle = std::string("\"") + std::string(key) + "\"";
    const auto at = body.find(needle);
    if (at == std::string_view::npos) return {};
    auto colon = body.find(':', at + needle.size());
    if (colon == std::string_view::npos) return {};
    auto i = colon + 1;
    while (i < body.size() && std::isspace(static_cast<unsigned char>(body[i]))) ++i;
    if (i >= body.size()) return {};
    if (body[i] == '"') {
        ++i;
        std::string value;
        for (; i < body.size() && body[i] != '"'; ++i) {
            if (body[i] == '\\' && i + 1 < body.size()) {
                ++i;
                value.push_back(body[i]);
            } else {
                value.push_back(body[i]);
            }
        }
        return value;
    }
    if (body.compare(i, 4, "true") == 0) return "true";
    if (body.compare(i, 5, "false") == 0) return "false";
    return {};
}

}  // namespace

const char* tr(std::string_view language, std::string_view id) {
    const bool zh = chinese(language);
    for (const auto& line : kLines) {
        if (id == line.id) return zh ? line.zh : line.en;
    }
    return nullptr;
}

bool has_string(std::string_view id) {
    for (const auto& line : kLines) {
        if (id == line.id) return line.en[0] != '\0' && line.zh[0] != '\0';
    }
    return false;
}

const std::vector<Copy>& popup_catalog() {
    static const std::vector<Copy> catalog = {
        {"pop1Title", "pop1Body"}, {"pop2Title", "pop2Body"}, {"pop3Title", "pop3Body"},
        {"pop4Title", "pop4Body"}, {"pop5Title", "pop5Body"}, {"pop6Title", "pop6Body"},
        {"pop7Title", "pop7Body"}, {"pop8Title", "pop8Body"}, {"pop9Title", "pop9Body"},
        {"pop10Title", "pop10Body"},
    };
    return catalog;
}

const std::vector<const char*>& ticker_ids() {
    static const std::vector<const char*> ids = {"tick1", "tick2", "tick3", "tick4", "tick5", "tick6", "tick7"};
    return ids;
}

const std::vector<const char*>& clean_result_ids() {
    static const std::vector<const char*> ids = {"clean1", "clean2", "clean3"};
    return ids;
}

const std::vector<const char*>& boost_result_ids() {
    static const std::vector<const char*> ids = {"boost1", "boost2", "boost3"};
    return ids;
}

const std::vector<const char*>& all_string_ids() {
    static std::vector<const char*> ids;
    if (ids.empty()) {
        ids.reserve(std::size(kLines));
        for (const auto& line : kLines) ids.push_back(line.id);
    }
    return ids;
}

Settings load_settings(const std::filesystem::path& data_dir) {
    Settings settings;
    if (data_dir.empty()) return settings;
    const auto file = data_dir / "ads.json";
    std::error_code error;
    if (!std::filesystem::is_regular_file(file, error)) return settings;
    std::ifstream input(file, std::ios::binary);
    if (!input) return settings;
    std::ostringstream buffer;
    buffer << input.rdbuf();
    const std::string body = buffer.str();
    const std::string intensity = extract_json_string(body, "intensity");
    Intensity parsed = settings.intensity;
    if (intensity_from_name(intensity, parsed)) settings.intensity = parsed;
    const std::string enabled = extract_json_string(body, "enabled");
    if (enabled == "true") settings.enabled = true;
    else if (enabled == "false") settings.enabled = false;
    return settings;
}

bool save_settings(const std::filesystem::path& data_dir, const Settings& settings, std::string& error) {
    if (data_dir.empty()) {
        error = "还没有选择数据文件夹，所以广告设置没有写入";
        return false;
    }
    std::error_code fs_error;
    std::filesystem::create_directories(data_dir, fs_error);
    if (fs_error) {
        error = "无法创建数据文件夹";
        return false;
    }
    const auto file = data_dir / "ads.json";
    std::ofstream output(file, std::ios::binary | std::ios::trunc);
    if (!output) {
        error = "无法写入 ads.json";
        return false;
    }
    output << "{\n  \"intensity\": \"" << intensity_name(settings.intensity) << "\",\n  \"enabled\": "
           << (settings.enabled ? "true" : "false") << "\n}\n";
    if (!output) {
        error = "无法完成 ads.json 的写入";
        return false;
    }
    return true;
}

}  // namespace jisu
