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
    {"takeoutTitle", "Shrimp and egg fried rice", "虾仁蛋炒饭"},
    {"takeoutBody", "Desktop pickup only. Bring your own cutlery.", "限桌面自取，餐具请自备。"},
    {"takeoutClaim", "Claim a free meal voucher", "领 0 元餐券"},
    {"takeoutClaimedTitle", "Meal voucher received", "餐券已到账"},
    {"takeoutClaimedBody", "Pickup location: your desktop. Bring a spoon.", "取餐地点：电脑桌面。勺子请自备。"},
    {"takeoutPlay", "Add the voucher to a group order", "拿餐券去凑单"},
    {"dramaTitle", "Boss, the weekly report bounced", "总裁，周报退回了"},
    {"dramaBody", "She sent her resignation to the weekly report chat.", "她把辞职信发进了周报群。"},
    {"dramaWatch", "Watch episode 1 for free", "免费看第 1 集"},
    {"dramaOneTitle", "Episode 1: Wrong chat", "第 1 集 · 手滑"},
    {"dramaOneBody", "Her: Wrong chat!\nBoss: Too late. Downloaded.", "她：发错群了！\n老板：晚了，我已下载。"},
    {"dramaTwoTitle", "Episode 2: One comment", "第 2 集 · 有一处批注"},
    {"dramaTwoBody", "Boss: See my note on page two.\nHer: My reason for quitting needs edits?",
     "老板：第二页，看批注。\n她：离职理由也要改？"},
    {"dramaThreeTitle", "Episode 3: Save as", "第 3 集 · 另存为"},
    {"dramaThreeBody", "Boss: Lend me the template. I'm quitting too.\nHer: Then who signs my report?",
     "老板：模板借我，我也要走。\n她：那我的周报谁批？"},
    {"dramaNext", "Next episode", "下一集"},
    {"dramaFinish", "Roll credits and clock out", "看完收工"},
    {"blindBoxTitle", "Mystery requirement box", "需求盲盒"},
    {"blindBoxBody", "Common pull: change a color. Rare pull: redesign the interface.", "常规款改个颜色，隐藏款重做界面。"},
    {"blindBoxOpen", "Open a box for free", "免费拆一盒"},
    {"blindBoxRareTitle", "Rare pull: redesign the interface", "隐藏款：重做界面"},
    {"blindBoxRareBody", "Bonus requirement: stay compatible with yesterday.", "附赠小需求一件：兼容昨天。"},
    {"blindBoxPlay", "Sign for it at the parcel station", "去驿站签收"},
    {"couponTitle", "Clock-out coupon booster", "下班膨胀券"},
    {"couponBody", "Tap to see how early you can leave today.", "点一下，看看今天能早走多久。"},
    {"couponBoost", "Boost now", "立即膨胀"},
    {"couponBoostedTitle", "Your clock-out coupon grew", "下班券已膨胀"},
    {"couponBoostedBody", "Valid after work only. The time clock has final say.", "仅限下班后使用。解释权归打卡机。"},
    {"couponPlay", "Group up to clock out", "去凑下班单"},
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
    {"tick8", "Tonight's auction lot is an empty calendar slot. Someone just booked a meeting to discuss it.",
     "今晚拍卖一格空日历，刚被人约去开会讨论底价"},
    {"tick9", "The spinner has completed a marathon. The progress bar is still tying its shoes.",
     "加载圈已跑完马拉松，进度条还在系鞋带"},
    {"tick10", "The office canteen serves alphabet soup today. Anyone who finds a bug gets seconds.",
     "食堂今日供应字母汤，捞出 BUG 的同学可以免费重打一碗"},
    {"tick11", "The undo club has canceled its opening ceremony. Now it wants to undo the cancellation.",
     "撤销键协会宣布取消成立大会，随后申请撤销取消"},
    {"tick12", "One more for the clock-out group deal! The compiler says it needs another minute.",
     "下班拼单还差编译器，它说再等一分钟"},
    {"tick13", "Collect five stamps for a Friday. Friday stamps are issued on Saturdays.",
     "集齐五枚章兑换周五，周五章仅限周六领取"},
    {"tick14", "There's a semicolon in the parcel locker. Three programmers are still debating which line it belongs on.",
     "快递柜里有个分号，三位程序员还在争它该放哪一行"},
    {"oneClickClean", "One-click Clean", "一键清理"},
    {"oneClickBoost", "One-click Boost", "一键加速"},
    {"gagWorking", "Working… {n}%", "正在处理… {n}%"},
    {"clean1", "Saved 0 tokens (for entertainment only)", "已为您节省 0 个 Token（仅供娱乐）"},
    {"clean2", "Cleaned 0 files, because we will not touch your files", "已清理 0 个文件，因为我们不会动你的文件"},
    {"clean3", "Scan complete: found some humor and put it back", "扫描完成：幽默感已放回原处"},
    {"clean4", "Swept yesterday's deadline under the rug", "已把昨天的截止日期扫进地毯底下"},
    {"clean5", "Found three identical Mondays. HR insists you keep them.", "扫出三个重复的周一，人事要求保留"},
    {"boost1", "Boost complete: efficiency +0.00%", "加速成功：效率 +0.00%"},
    {"boost2", "The imaginary fan is now at maximum", "想象中的风扇已调到最大"},
    {"boost3", "Optimization done. A walk would actually help", "优化完成。去散步更有用"},
    {"boost4", "Your coffee is running at double espresso speed", "咖啡加速成功，美式现已升级为双倍浓缩"},
    {"boost5", "Switched to the express queue for waiting", "等待速度翻倍，现在每秒能等两秒"},
    {"arcadeTitle", "Break Room Arcade", "摸鱼营业厅"},
    {"arcadeVisit", "Visit the Break Room Arcade", "逛逛摸鱼营业厅"},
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

const std::vector<Campaign>& popup_catalog() {
    static constexpr AdFrame takeout[] = {
        {"takeoutTitle", "takeoutBody", "takeoutClaim"},
        {"takeoutClaimedTitle", "takeoutClaimedBody", "takeoutPlay"},
    };
    static constexpr AdFrame drama[] = {
        {"dramaTitle", "dramaBody", "dramaWatch"},
        {"dramaOneTitle", "dramaOneBody", "dramaNext"},
        {"dramaTwoTitle", "dramaTwoBody", "dramaNext"},
        {"dramaThreeTitle", "dramaThreeBody", "dramaFinish"},
    };
    static constexpr AdFrame blind_box[] = {
        {"blindBoxTitle", "blindBoxBody", "blindBoxOpen"},
        {"blindBoxRareTitle", "blindBoxRareBody", "blindBoxPlay"},
    };
    static constexpr AdFrame coupon[] = {
        {"couponTitle", "couponBody", "couponBoost"},
        {"couponBoostedTitle", "couponBoostedBody", "couponPlay"},
    };
    static const std::vector<Campaign> catalog = {
        {CreativeStyle::Takeout, takeout},
        {CreativeStyle::Drama, drama},
        {CreativeStyle::BlindBox, blind_box},
        {CreativeStyle::Coupon, coupon},
    };
    return catalog;
}

const std::vector<const char*>& ticker_ids() {
    static const std::vector<const char*> ids = {"tick1", "tick2", "tick3", "tick4", "tick5", "tick6", "tick7",
                                                 "tick8", "tick9", "tick10", "tick11", "tick12", "tick13", "tick14"};
    return ids;
}

const std::vector<const char*>& clean_result_ids() {
    static const std::vector<const char*> ids = {"clean1", "clean2", "clean3", "clean4", "clean5"};
    return ids;
}

const std::vector<const char*>& boost_result_ids() {
    static const std::vector<const char*> ids = {"boost1", "boost2", "boost3", "boost4", "boost5"};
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
