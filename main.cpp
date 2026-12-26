#if defined(_MSC_VER)
#pragma execution_character_set("utf-8")
#endif

#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <map>
#include <cctype>
#include <algorithm>
#include <iomanip>

#ifdef _WIN32
#include <windows.h>
#endif

using namespace std;

namespace starpet {
// 一、基础类型

// 宠物在一个回合中的行为状态
enum class PetPhase {
    Resting = 0,   
    Eating = 1,     
    Frolicking = 2, 
    Sleeping = 3   
};

// 自动行为决策策略
enum class PolicyMode {
    RuleFirst, 
    ScoreFirst
};

// 宠物的基础体征
struct Vitals {
    int hunger = 40;     
    int energy = 70;  
    int mood = 60;    
    int health = 100;    
    int cleanliness = 85;  
    int affection = 0;   
};

// 宠物的成长信息
struct Growth {
    int level = 1;   
    int exp = 0;   
    int coins = 20;  
};

// 背包库存
struct Bag {
    int normalFood = 3;
    int premiumFood = 0;  
    int snack = 0;     
    int toy = 1;          
    int medicine = 0;
    int soap = 0;
};

// 统计计数
struct Tally {
    int feeds = 0;    
    int plays = 0;                 
    int rests = 0;                 
    int autoTurns = 0;             
    int stateHits[4] = {0, 0, 0, 0}; 
    int itemUses = 0;           
    int shopBuys = 0;            
    int coinsEarned = 0;       
    int coinsSpent = 0;  
};

// 宠物完整档案
struct PetData {
    string name = "未命名";
    Vitals vitals;
    Growth growth;
    Bag bag;
    Tally tally;
    PetPhase phase = PetPhase::Resting;
    PetPhase lastPhase = PetPhase::Resting;
    int round = 0;
};

// 商店物品条目
struct ShopItem {
    int id;
    string name;
    int price;
    string note;
};

// 成就条目
struct BadgeInfo {
    int id;
    string name;
    string hint;
};


// 二、通用工具函数

static string trimCopy(const string& raw) {
    size_t left = 0;
    size_t right = raw.size();
    while (left < right && isspace(static_cast<unsigned char>(raw[left]))) {
        ++left;
    }
    while (right > left && isspace(static_cast<unsigned char>(raw[right - 1]))) {
        --right;
    }
    return raw.substr(left, right - left);
}

static int clampValue(int value, int low, int high) {
    if (value < low) return low;
    if (value > high) return high;
    return value;
}

static string phaseLabel(PetPhase phase) {
    switch (phase) {
        case PetPhase::Resting:    return "空闲";
        case PetPhase::Eating:     return "进食";
        case PetPhase::Frolicking: return "玩耍";
        case PetPhase::Sleeping:   return "睡眠";
    }
    return "未知";
}

static string phaseCode(PetPhase phase) {
    switch (phase) {
        case PetPhase::Resting:    return "Idle";
        case PetPhase::Eating:     return "Eating";
        case PetPhase::Frolicking: return "Playing";
        case PetPhase::Sleeping:   return "Sleeping";
    }
    return "Idle";
}

static bool phaseFromCode(const string& code, PetPhase& out) {
    if (code == "Idle") {
        out = PetPhase::Resting;
        return true;
    }
    if (code == "Eating") {
        out = PetPhase::Eating;
        return true;
    }
    if (code == "Playing") {
        out = PetPhase::Frolicking;
        return true;
    }
    if (code == "Sleeping") {
        out = PetPhase::Sleeping;
        return true;
    }
    return false;
}

static string policyLabel(PolicyMode policy) {
    return policy == PolicyMode::RuleFirst ? "优先规则" : "评分选择";
}


static string policyCode(PolicyMode policy) {
    return policy == PolicyMode::RuleFirst ? "Priority" : "Scoring";
}


static bool policyFromCode(const string& code, PolicyMode& out) {
    if (code == "Priority") {
        out = PolicyMode::RuleFirst;
        return true;
    }
    if (code == "Scoring") {
        out = PolicyMode::ScoreFirst;
        return true;
    }
    return false;
}


static bool validName(const string& name, string& why) {
    if (name.empty()) {
        why = "名字不能为空，请重新输入。";
        return false;
    }
    if (name.size() > 60) {
        why = "名字太长，请控制在约 20 个汉字以内。";
        return false;
    }
    if (name.find('=') != string::npos) {
        why = "名字中不能包含 = 字符。";
        return false;
    }
    return true;
}

static int xpToNext(int level) {
    if (level < 1) return 30;
    return 30 + (level - 1) * 15;
}

// 生成一个 20 格的字符进度条
static string barText(int value) {
    value = clampValue(value, 0, 100);
    int filled = value / 5;
    string result = "[";
    result.append(static_cast<size_t>(filled), '+');
    result.append(static_cast<size_t>(20 - filled), '-');
    result += "]";
    return result;
}

static bool readLineSafe(string& line) {
    if (!getline(cin, line)) return false;
    if (!line.empty() && line.back() == '\r') line.pop_back();
    return true;
}

static bool askIntRange(const string& prompt, int low, int high, int& out) {
    while (true) {
        cout << prompt;
        string line;
        if (!readLineSafe(line)) return false;
        line = trimCopy(line);
        if (line.empty()) {
            cout << "输入为空，请重新输入。\n";
            continue;
        }
        stringstream ss(line);
        int value = 0;
        char tail = 0;
        if ((ss >> value) && !(ss >> tail) && value >= low && value <= high) {
            out = value;
            return true;
        }
        cout << "输入无效，请输入 " << low << " 到 " << high << " 之间的整数。\n";
    }
}

static string percentOf(int part, int total) {
    if (total <= 0) return "0.0%";
    ostringstream oss;
    oss << fixed << setprecision(1)
        << (static_cast<double>(part) * 100.0 / static_cast<double>(total)) << "%";
    return oss.str();
}

static string csvQuote(const string& text) {
    bool needQuote = false;
    for (size_t i = 0; i < text.size(); ++i) {
        char ch = text[i];
        if (ch == ',' || ch == '"' || ch == '\n' || ch == '\r') {
            needQuote = true;
            break;
        }
    }
    if (!needQuote) return text;
    string result;
    result += '"';
    for (size_t i = 0; i < text.size(); ++i) {
        char ch = text[i];
        if (ch == '"') result += '"';
        result += ch;
    }
    result += '"';
    return result;
}

static bool parseIntExact(const string& text, int& out) {
    if (text.empty()) return false;
    try {
        size_t pos = 0;
        int value = stoi(text, &pos);
        if (pos != text.size()) return false;
        out = value;
        return true;
    } catch (...) {
        return false;
    }
}

// 三、商店物品表与成就表

static const vector<ShopItem>& shopCatalog() {
    static vector<ShopItem> items = {
        {1, "普通粮",   5,  "使用后饥饿额外 -20，情绪 +3，健康 +2，经验 +3"},
        {2, "营养餐",   12, "使用后饥饿额外 -40，精力 +5，情绪 +6，健康 +5，经验 +6"},
        {3, "零食",     8,  "使用后饥饿额外 -10，情绪 +12，健康 -1，经验 +3"},
        {4, "玩具",     15, "可重复使用；玩耍时饥饿 +6，精力 -15，情绪 +30，亲密度 +5"},
        {5, "药品",     20, "使用后健康 +30，精力 -3，情绪 -1，以睡眠方式休养"},
        {6, "清洁用品", 10, "使用后清洁值 +40，情绪 +3，经验 +2"}
    };
    return items;
}

static const vector<BadgeInfo>& badgeCatalog() {
    static vector<BadgeInfo> badges = {
        {1,  "初来乍到", "完成至少 1 个回合"},
        {2,  "第一顿饭", "累计喂食 1 次"},
        {3,  "美食达人", "累计喂食 10 次"},
        {4,  "爱玩伙伴", "累计玩耍 10 次"},
        {5,  "安睡专家", "累计休息 5 次"},
        {6,  "自动生活", "完成至少 1 次自动行为回合"},
        {7,  "四态收集", "空闲、进食、玩耍、睡眠四种状态都出现过"},
        {8,  "成长之路", "宠物等级达到 Lv.2"},
        {9,  "健康满分", "健康值达到 100 且至少进行过 1 个回合"},
        {10, "整洁小能手", "清洁值达到 95"},
        {11, "亲密伙伴", "亲密度达到 50"},
        {12, "小富翁", "金币达到 100"},
        {13, "满级宠物", "宠物等级达到 Lv.5"}
    };
    return badges;
}

// 四、主控类声明

class StarPetApp {
public:
    explicit StarPetApp(const string& archivePath) : saveFile(archivePath) {}
    void launch();

private:
    string saveFile;
    bool hasPet = false;
    PetData companion;
    PolicyMode policy = PolicyMode::RuleFirst;
    vector<string> journal;
    string fileError;

    // 存档
    bool restoreArchive();
    bool saveArchive();

    // 基础流程
    void resetCompanion(const string& petName);
    bool askForNewPet();
    PetPhase pickByRule(string& reason) const;
    PetPhase pickByScore(string& reason, int scores[4]) const;
    PetPhase pickAuto(string& reason) const;
    void runRound(PetPhase phase, bool automatic, const string& reason, int itemEffect = 0);

    // 菜单
    void drawMenu() const;
    void actFeed();
    void actPlay();
    void actRest();
    void actAuto();
    void printProfile() const;
    void printStatistics() const;
    void renameCurrent();
    void togglePolicy();
    void reAdopt();
    void visitShop();
    void visitBag();
    void consumeItem(int itemId);
    void previewPolicy() const;
    bool badgeEarned(int id) const;
    int earnedBadgeCount() const;
    void printBadgeWall() const;
    void exportCsv() const;
    void printGuide() const;
};

// 五、存档读写

bool StarPetApp::restoreArchive() {
    ifstream fin(saveFile.c_str());
    if (!fin) {
        fileError = "未找到存档文件";
        return false;
    }

    string line;
    bool sawHeader = false;
    map<string, string> fields;
    vector<string> logs;

    while (getline(fin, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.size() >= 3 &&
            static_cast<unsigned char>(line[0]) == 0xEF &&
            static_cast<unsigned char>(line[1]) == 0xBB &&
            static_cast<unsigned char>(line[2]) == 0xBF) {
            line.erase(0, 3);
        }
        if (line.empty()) continue;

        if (line == "PET_SAVE_V1" || line == "PET_SAVE_V2") {
            sawHeader = true;
            continue;
        }
        if (line.rfind("log=", 0) == 0) {
            logs.push_back(line.substr(4));
            continue;
        }
        size_t eq = line.find('=');
        if (eq == string::npos) {
            fileError = "存档格式错误：存在无法解析的行";
            return false;
        }
        fields[line.substr(0, eq)] = line.substr(eq + 1);
    }

    if (!sawHeader) {
        fileError = "存档缺少版本标记 PET_SAVE_V1 / PET_SAVE_V2";
        return false;
    }

    auto readText = [&](const string& key, string& out) -> bool {
        map<string, string>::const_iterator it = fields.find(key);
        if (it == fields.end()) {
            fileError = "存档缺少字段：" + key;
            return false;
        }
        out = it->second;
        return true;
    };

    auto readInt = [&](const string& key, int& out) -> bool {
        string raw;
        if (!readText(key, raw)) return false;
        if (!parseIntExact(raw, out)) {
            fileError = "字段不是合法整数：" + key;
            return false;
        }
        return true;
    };

    auto readOptionalInt = [&](const string& key, int& out, int fallback) -> bool {
        map<string, string>::const_iterator it = fields.find(key);
        if (it == fields.end()) {
            out = fallback;
            return true;
        }
        if (!parseIntExact(it->second, out)) {
            fileError = "字段不是合法整数：" + key;
            return false;
        }
        return true;
    };

    string name, stateTextValue, lastTextValue, policyTextValue;
    int hunger, energy, mood, round;
    int feeds, plays, rests, autos;
    int sIdle, sEating, sPlaying, sSleeping;

    if (!readText("name", name) ||
        !readInt("hunger", hunger) ||
        !readInt("energy", energy) ||
        !readInt("mood", mood) ||
        !readText("state", stateTextValue) ||
        !readText("lastBehavior", lastTextValue) ||
        !readInt("round", round) ||
        !readInt("feeds", feeds) ||
        !readInt("plays", plays) ||
        !readInt("rests", rests) ||
        !readInt("autos", autos) ||
        !readInt("stateIdle", sIdle) ||
        !readInt("stateEating", sEating) ||
        !readInt("statePlaying", sPlaying) ||
        !readInt("stateSleeping", sSleeping) ||
        !readText("mode", policyTextValue)) {
        return false;
    }

    int health, cleanliness, affection, level, exp, coins;
    int foodNormal, foodPremium, foodSnack, toyCount, medicineCount, soapCount;
    int itemUses, shopBuys, coinsEarned, coinsSpent;

    if (!readOptionalInt("health", health, 100) ||
        !readOptionalInt("cleanliness", cleanliness, 85) ||
        !readOptionalInt("affection", affection, 0) ||
        !readOptionalInt("level", level, 1) ||
        !readOptionalInt("exp", exp, 0) ||
        !readOptionalInt("coins", coins, 20) ||
        !readOptionalInt("foodNormal", foodNormal, 3) ||
        !readOptionalInt("foodPremium", foodPremium, 0) ||
        !readOptionalInt("foodSnack", foodSnack, 0) ||
        !readOptionalInt("toyCount", toyCount, 1) ||
        !readOptionalInt("medicineCount", medicineCount, 0) ||
        !readOptionalInt("soapCount", soapCount, 0) ||
        !readOptionalInt("itemUses", itemUses, 0) ||
        !readOptionalInt("shopBuys", shopBuys, 0) ||
        !readOptionalInt("coinsEarned", coinsEarned, 0) ||
        !readOptionalInt("coinsSpent", coinsSpent, 0)) {
        return false;
    }

    PetPhase loadedState, loadedLast;
    PolicyMode loadedPolicy;
    if (!phaseFromCode(stateTextValue, loadedState) ||
        !phaseFromCode(lastTextValue, loadedLast)) {
        fileError = "存档中的状态字段无效";
        return false;
    }
    if (!policyFromCode(policyTextValue, loadedPolicy)) {
        fileError = "存档中的行为选择模式无效";
        return false;
    }

    string nameError;
    if (!validName(name, nameError)) {
        fileError = "存档中的宠物名字无效：" + nameError;
        return false;
    }
    if (hunger < 0 || hunger > 100 || energy < 0 || energy > 100 ||
        mood < 0 || mood > 100) {
        fileError = "存档中的属性值超出 0~100 范围";
        return false;
    }
    if (health < 0 || health > 100 || cleanliness < 0 || cleanliness > 100 ||
        affection < 0 || affection > 100) {
        fileError = "存档中的拓展属性值超出 0~100 范围";
        return false;
    }
    if (round < 0 || feeds < 0 || plays < 0 || rests < 0 || autos < 0 ||
        sIdle < 0 || sEating < 0 || sPlaying < 0 || sSleeping < 0 ||
        itemUses < 0 || shopBuys < 0 || coinsEarned < 0 || coinsSpent < 0 ||
        level < 1 || level > 99 || exp < 0 || coins < 0 ||
        foodNormal < 0 || foodPremium < 0 || foodSnack < 0 ||
        toyCount < 0 || medicineCount < 0 || soapCount < 0) {
        fileError = "存档中的计数或数值字段无效";
        return false;
    }

    PetData loaded;
    loaded.name = name;
    loaded.vitals.hunger = hunger;
    loaded.vitals.energy = energy;
    loaded.vitals.mood = mood;
    loaded.vitals.health = health;
    loaded.vitals.cleanliness = cleanliness;
    loaded.vitals.affection = affection;
    loaded.growth.level = level;
    loaded.growth.exp = exp;
    loaded.growth.coins = coins;
    loaded.bag.normalFood = foodNormal;
    loaded.bag.premiumFood = foodPremium;
    loaded.bag.snack = foodSnack;
    loaded.bag.toy = toyCount;
    loaded.bag.medicine = medicineCount;
    loaded.bag.soap = soapCount;
    loaded.tally.feeds = feeds;
    loaded.tally.plays = plays;
    loaded.tally.rests = rests;
    loaded.tally.autoTurns = autos;
    loaded.tally.stateHits[0] = sIdle;
    loaded.tally.stateHits[1] = sEating;
    loaded.tally.stateHits[2] = sPlaying;
    loaded.tally.stateHits[3] = sSleeping;
    loaded.tally.itemUses = itemUses;
    loaded.tally.shopBuys = shopBuys;
    loaded.tally.coinsEarned = coinsEarned;
    loaded.tally.coinsSpent = coinsSpent;
    loaded.phase = loadedState;
    loaded.lastPhase = loadedLast;
    loaded.round = round;

    companion = loaded;
    policy = loadedPolicy;
    journal = logs;
    if (journal.size() > 200) {
        journal.erase(journal.begin(), journal.begin() + (journal.size() - 200));
    }
    hasPet = true;
    fileError.clear();
    return true;
}

bool StarPetApp::saveArchive() {
    ofstream fout(saveFile.c_str(), ios::out | ios::trunc);
    if (!fout) return false;

    fout << "PET_SAVE_V2\n";
    fout << "name=" << companion.name << "\n";
    fout << "hunger=" << companion.vitals.hunger << "\n";
    fout << "energy=" << companion.vitals.energy << "\n";
    fout << "mood=" << companion.vitals.mood << "\n";
    fout << "state=" << phaseCode(companion.phase) << "\n";
    fout << "lastBehavior=" << phaseCode(companion.lastPhase) << "\n";
    fout << "round=" << companion.round << "\n";
    fout << "feeds=" << companion.tally.feeds << "\n";
    fout << "plays=" << companion.tally.plays << "\n";
    fout << "rests=" << companion.tally.rests << "\n";
    fout << "autos=" << companion.tally.autoTurns << "\n";
    fout << "stateIdle=" << companion.tally.stateHits[0] << "\n";
    fout << "stateEating=" << companion.tally.stateHits[1] << "\n";
    fout << "statePlaying=" << companion.tally.stateHits[2] << "\n";
    fout << "stateSleeping=" << companion.tally.stateHits[3] << "\n";
    fout << "mode=" << policyCode(policy) << "\n";
    fout << "health=" << companion.vitals.health << "\n";
    fout << "cleanliness=" << companion.vitals.cleanliness << "\n";
    fout << "affection=" << companion.vitals.affection << "\n";
    fout << "level=" << companion.growth.level << "\n";
    fout << "exp=" << companion.growth.exp << "\n";
    fout << "coins=" << companion.growth.coins << "\n";
    fout << "foodNormal=" << companion.bag.normalFood << "\n";
    fout << "foodPremium=" << companion.bag.premiumFood << "\n";
    fout << "foodSnack=" << companion.bag.snack << "\n";
    fout << "toyCount=" << companion.bag.toy << "\n";
    fout << "medicineCount=" << companion.bag.medicine << "\n";
    fout << "soapCount=" << companion.bag.soap << "\n";
    fout << "itemUses=" << companion.tally.itemUses << "\n";
    fout << "shopBuys=" << companion.tally.shopBuys << "\n";
    fout << "coinsEarned=" << companion.tally.coinsEarned << "\n";
    fout << "coinsSpent=" << companion.tally.coinsSpent << "\n";
    for (size_t i = 0; i < journal.size(); ++i) {
        fout << "log=" << journal[i] << "\n";
    }
    return fout.good();
}

// 六、单回合增量与核心流程

// 一个回合内各属性的增量
struct RoundDelta {
    int hunger = 6;
    int energy = -4;
    int mood = -3;
    int health = -1;
    int cleanliness = -2;
    int affection = 0;
    int exp = 2;
    int coins = 1;
};

static void addPhaseDelta(RoundDelta& d, PetPhase phase) {
    switch (phase) {
        case PetPhase::Eating:
            d.hunger -= 30;
            d.mood += 5;
            d.health += 2;
            d.cleanliness -= 1;
            d.exp += 4;
            d.coins += 2;
            break;
        case PetPhase::Frolicking:
            d.hunger += 8;
            d.energy -= 20;
            d.mood += 22;
            d.cleanliness -= 3;
            d.affection += 3;
            d.exp += 6;
            d.coins += 3;
            break;
        case PetPhase::Sleeping:
            d.energy += 30;
            d.mood += 3;
            d.health += 3;
            d.cleanliness -= 1;
            d.exp += 3;
            d.coins += 1;
            break;
        case PetPhase::Resting:
            break;
    }
}

static void addNeglectDelta(RoundDelta& d, const Vitals& v) {
    if (v.hunger >= 85 || v.energy <= 5) d.health -= 2;
    if (v.cleanliness <= 15) d.health -= 1;
}

static void addItemDelta(RoundDelta& d, int itemEffect) {
    switch (itemEffect) {
        case 1: // 普通粮
            d.hunger -= 20;
            d.mood += 3;
            d.health += 2;
            d.exp += 3;
            break;
        case 2: // 营养餐
            d.hunger -= 40;
            d.energy += 5;
            d.mood += 6;
            d.health += 5;
            d.exp += 6;
            break;
        case 3: // 零食
            d.hunger -= 10;
            d.mood += 12;
            d.health -= 1;
            d.exp += 3;
            break;
        case 4: // 玩具
            d.hunger += 6;
            d.energy -= 15;
            d.mood += 30;
            d.affection += 5;
            d.cleanliness -= 2;
            d.exp += 6;
            break;
        case 5: // 药品
            d.health += 30;
            d.energy -= 3;
            d.mood -= 1;
            d.exp += 2;
            break;
        case 6: // 清洁用品
            d.cleanliness += 40;
            d.mood += 3;
            d.exp += 2;
            break;
        default:
            break;
    }
}

// 创建一份全新的宠物档案
void StarPetApp::resetCompanion(const string& petName) {
    companion = PetData();
    companion.name = petName;
    companion.vitals.hunger = 40;
    companion.vitals.energy = 70;
    companion.vitals.mood = 60;
    companion.vitals.health = 100;
    companion.vitals.cleanliness = 85;
    companion.vitals.affection = 0;
    companion.growth.level = 1;
    companion.growth.exp = 0;
    companion.growth.coins = 20;
    companion.bag.normalFood = 3;
    companion.bag.premiumFood = 0;
    companion.bag.snack = 0;
    companion.bag.toy = 1;
    companion.bag.medicine = 0;
    companion.bag.soap = 0;
    companion.phase = PetPhase::Resting;
    companion.lastPhase = PetPhase::Resting;
    companion.round = 0;
    policy = PolicyMode::RuleFirst;
    journal.clear();
    hasPet = true;
}

bool StarPetApp::askForNewPet() {
    while (true) {
        cout << "\n请输入新宠物的名字（输入 0 取消）：";
        string line;
        if (!readLineSafe(line)) return false;
        line = trimCopy(line);
        if (line == "0") return false;

        string error;
        if (!validName(line, error)) {
            cout << error << "\n";
            continue;
        }

        resetCompanion(line);
        cout << "已创建宠物「" << companion.name << "」。"
             << "初始属性：饥饿 40，精力 70，情绪 60；"
             << "等级 1，金币 20，普通粮 3，玩具 1。\n";
        return true;
    }
}

// 优先规则
PetPhase StarPetApp::pickByRule(string& reason) const {
    if (companion.vitals.energy <= 25) {
        reason = "优先规则：精力 " + to_string(companion.vitals.energy) +
                 " <= 25，睡眠优先级最高（睡眠 > 进食 > 玩耍 > 空闲）";
        return PetPhase::Sleeping;
    }
    if (companion.vitals.hunger >= 65) {
        reason = "优先规则：精力尚可，饥饿 " + to_string(companion.vitals.hunger) +
                 " >= 65，选择进食";
        return PetPhase::Eating;
    }
    if (companion.vitals.mood <= 30) {
        reason = "优先规则：饥饿与精力未触发阈值，情绪 " + to_string(companion.vitals.mood) +
                 " <= 30，选择玩耍";
        return PetPhase::Frolicking;
    }
    reason = "优先规则：饥饿 < 65、精力 > 25、情绪 > 30，未达到触发阈值，进入空闲";
    return PetPhase::Resting;
}

// 评分选择
PetPhase StarPetApp::pickByScore(string& reason, int scores[4]) const {
    int sleepScore = (100 - companion.vitals.energy) +
                     (companion.vitals.energy <= 25 ? 40 : 0);
    int eatScore = companion.vitals.hunger +
                   (companion.vitals.hunger >= 65 ? 40 : 0);
    int playScore = (100 - companion.vitals.mood) +
                    (companion.vitals.mood <= 30 ? 40 : 0) +
                    (companion.vitals.energy >= 40 ? 10 : 0);
    int idleScore = 20;

    scores[0] = sleepScore;
    scores[1] = eatScore;
    scores[2] = playScore;
    scores[3] = idleScore;

    struct Candidate {
        PetPhase phase;
        int score;
    };
    Candidate list[4] = {
        {PetPhase::Sleeping, sleepScore},
        {PetPhase::Eating, eatScore},
        {PetPhase::Frolicking, playScore},
        {PetPhase::Resting, idleScore}
    };

    int best = 0;
    for (int i = 1; i < 4; ++i) {
        if (list[i].score > list[best].score) best = i;
    }

    ostringstream why;
    why << "评分选择：睡眠 " << sleepScore
        << "，进食 " << eatScore
        << "，玩耍 " << playScore
        << "，空闲 " << idleScore
        << "；选择得分最高项（同分按 睡眠 > 进食 > 玩耍 > 空闲 处理）";
    reason = why.str();
    return list[best].phase;
}

PetPhase StarPetApp::pickAuto(string& reason) const {
    if (policy == PolicyMode::RuleFirst) {
        return pickByRule(reason);
    }
    int scores[4] = {0, 0, 0, 0};
    return pickByScore(reason, scores);
}

// 执行一个完整回合
void StarPetApp::runRound(PetPhase phase, bool automatic, const string& reason, int itemEffect) {
    const int oldHunger = companion.vitals.hunger;
    const int oldEnergy = companion.vitals.energy;
    const int oldMood = companion.vitals.mood;
    const int oldHealth = companion.vitals.health;
    const int oldCleanliness = companion.vitals.cleanliness;
    const int oldAffection = companion.vitals.affection;
    const int oldLevel = companion.growth.level;
    const int oldExp = companion.growth.exp;
    const int oldCoins = companion.growth.coins;

    vector<bool> wasEarned;
    const vector<BadgeInfo>& badges = badgeCatalog();
    for (size_t i = 0; i < badges.size(); ++i) {
        wasEarned.push_back(badgeEarned(badges[i].id));
    }

    RoundDelta delta;
    addPhaseDelta(delta, phase);
    addNeglectDelta(delta, companion.vitals);
    if (itemEffect != 0) addItemDelta(delta, itemEffect);

    const int rawHunger = oldHunger + delta.hunger;
    const int rawEnergy = oldEnergy + delta.energy;
    const int rawMood = oldMood + delta.mood;
    const int rawHealth = oldHealth + delta.health;
    const int rawCleanliness = oldCleanliness + delta.cleanliness;
    const int rawAffection = oldAffection + delta.affection;

    const int newHunger = clampValue(rawHunger, 0, 100);
    const int newEnergy = clampValue(rawEnergy, 0, 100);
    const int newMood = clampValue(rawMood, 0, 100);
    const int newHealth = clampValue(rawHealth, 0, 100);
    const int newCleanliness = clampValue(rawCleanliness, 0, 100);
    const int newAffection = clampValue(rawAffection, 0, 100);

    int newExp = oldExp + delta.exp;
    int newLevel = oldLevel;
    int levelsGained = 0;
    while (newLevel < 99 && newExp >= xpToNext(newLevel)) {
        newExp -= xpToNext(newLevel);
        ++newLevel;
        ++levelsGained;
    }
    const int newCoins = oldCoins + delta.coins + levelsGained * 5;

    companion.vitals.hunger = newHunger;
    companion.vitals.energy = newEnergy;
    companion.vitals.mood = newMood;
    companion.vitals.health = newHealth;
    companion.vitals.cleanliness = newCleanliness;
    companion.vitals.affection = newAffection;
    companion.growth.level = newLevel;
    companion.growth.exp = newExp;
    companion.growth.coins = newCoins;
    companion.phase = phase;
    companion.lastPhase = phase;
    ++companion.round;

    if (automatic) {
        ++companion.tally.autoTurns;
    } else if (itemEffect == 0) {
        if (phase == PetPhase::Eating) ++companion.tally.feeds;
        else if (phase == PetPhase::Frolicking) ++companion.tally.plays;
        else if (phase == PetPhase::Sleeping) ++companion.tally.rests;
    }
    if (itemEffect != 0) ++companion.tally.itemUses;
    ++companion.tally.stateHits[static_cast<int>(phase)];
    companion.tally.coinsEarned += delta.coins + levelsGained * 5;

    vector<string> limits;
    if (rawHunger < 0) limits.push_back("饥饿触底 0");
    else if (rawHunger > 100) limits.push_back("饥饿触顶 100");
    if (rawEnergy < 0) limits.push_back("精力触底 0");
    else if (rawEnergy > 100) limits.push_back("精力触顶 100");
    if (rawMood < 0) limits.push_back("情绪触底 0");
    else if (rawMood > 100) limits.push_back("情绪触顶 100");
    if (rawHealth < 0) limits.push_back("健康触底 0");
    else if (rawHealth > 100) limits.push_back("健康触顶 100");
    if (rawCleanliness < 0) limits.push_back("清洁触底 0");
    else if (rawCleanliness > 100) limits.push_back("清洁触顶 100");
    if (rawAffection < 0) limits.push_back("亲密度触底 0");
    else if (rawAffection > 100) limits.push_back("亲密度触顶 100");

    string limitNote;
    if (!limits.empty()) {
        limitNote = "触界：";
        for (size_t i = 0; i < limits.size(); ++i) {
            if (i > 0) limitNote += "、";
            limitNote += limits[i];
        }
    }

    ostringstream entry;
    entry << "[第 " << companion.round << " 回合] "
          << (automatic ? "自动选择" : "用户操作") << " -> "
          << phaseLabel(phase) << "；触发：" << reason
          << "；属性：饥饿 " << oldHunger << "->" << newHunger
          << "，精力 " << oldEnergy << "->" << newEnergy
          << "，情绪 " << oldMood << "->" << newMood
          << "；拓展：健康 " << oldHealth << "->" << newHealth
          << "，清洁 " << oldCleanliness << "->" << newCleanliness
          << "，亲密 " << oldAffection << "->" << newAffection
          << "，等级 " << oldLevel << "->" << newLevel
          << "，经验 " << oldExp << "->" << newExp
          << "，金币 " << oldCoins << "->" << newCoins;
    if (itemEffect != 0) entry << "（使用物品）";
    if (!limitNote.empty()) entry << "；" << limitNote;

    journal.push_back(entry.str());
    if (journal.size() > 200) {
        journal.erase(journal.begin(), journal.begin() + (journal.size() - 200));
    }

    cout << "\n【第 " << companion.round << " 回合】"
         << (automatic ? "（自动行为）" : "（用户操作）") << "\n";
    cout << "行为：" << phaseLabel(phase) << "\n";
    cout << "触发原因：" << reason << "\n";
    cout << "属性变化：饥饿 " << oldHunger << " -> " << newHunger
         << "，精力 " << oldEnergy << " -> " << newEnergy
         << "，情绪 " << oldMood << " -> " << newMood << "\n";
    cout << "拓展属性：健康 " << oldHealth << " -> " << newHealth
         << "，清洁 " << oldCleanliness << " -> " << newCleanliness
         << "，亲密度 " << oldAffection << " -> " << newAffection << "\n";
    cout << "成长信息：等级 " << oldLevel << " -> " << newLevel
         << "，经验 " << oldExp << " -> " << newExp
         << "/" << xpToNext(newLevel)
         << "，金币 " << oldCoins << " -> " << newCoins << "\n";
    if (levelsGained > 0) {
        cout << "升级成功！宠物升到了 Lv." << newLevel
             << "，额外获得 " << (levelsGained * 5) << " 金币。\n";
    }
    if (!limitNote.empty()) cout << limitNote << "\n";

    for (size_t i = 0; i < badges.size(); ++i) {
        bool now = badgeEarned(badges[i].id);
        if (!wasEarned[i] && now) {
            cout << "★ 新成就解锁：【" << badges[i].name
                 << "】—— " << badges[i].hint << "\n";
        }
    }

    companion.phase = PetPhase::Resting;

    if (!saveArchive()) {
        cout << "提示：本回合自动保存失败，请检查存档路径是否可写。\n";
    } else {
        cout << "（本回合结果已自动保存）\n";
    }
}


// 七、菜单基本操作

void StarPetApp::drawMenu() const {
    cout << "\n*******************************************************\n";
    cout << "                  虚 拟 宠 物 系 统\n";
    cout << "********************************************************\n";
    cout << "宠物：" << companion.name
         << "    回合：" << companion.round
         << "    当前状态：" << phaseLabel(companion.phase)
         << "    最近行为：" << phaseLabel(companion.lastPhase) << "\n";
    cout << "饥饿：" << companion.vitals.hunger << "/100 " << barText(companion.vitals.hunger)
         << "    精力：" << companion.vitals.energy << "/100 " << barText(companion.vitals.energy) << "\n";
    cout << "情绪：" << companion.vitals.mood << "/100 " << barText(companion.vitals.mood)
         << "    健康：" << companion.vitals.health << "/100 " << barText(companion.vitals.health) << "\n";
    cout << "清洁：" << companion.vitals.cleanliness << "/100 " << barText(companion.vitals.cleanliness)
         << "    亲密度：" << companion.vitals.affection << "/100 " << barText(companion.vitals.affection) << "\n";
    cout << "等级：Lv." << companion.growth.level
         << "（经验 " << companion.growth.exp << "/" << xpToNext(companion.growth.level) << "）"
         << "    金币：" << companion.growth.coins
         << "    行为模式：" << policyLabel(policy) << "\n";
    cout << "库存：普通粮 " << companion.bag.normalFood
         << "，营养餐 " << companion.bag.premiumFood
         << "，零食 " << companion.bag.snack
         << "，玩具 " << companion.bag.toy
         << "，药品 " << companion.bag.medicine
         << "，清洁用品 " << companion.bag.soap << "\n";
    cout << "操作选项：\n";
    cout << "  1. 投喂\n";
    cout << "  2. 陪玩\n";
    cout << "  3. 休息\n";
    cout << "  4. 交给宠物自己决定\n";
    cout << "  5. 查看宠物档案与行为日志\n";
    cout << "  6. 查看统计报表\n";
    cout << "  7. 修改宠物名字\n";
    cout << "  8. 切换行为决策方式\n";
    cout << "  9. 重新领养宠物\n";
    cout << " 10. 宠物小卖部\n";
    cout << " 11. 打开随身背包\n";
    cout << " 12. 行为评分推演\n";
    cout << " 13. 成就勋章墙\n";
    cout << " 14. 导出 CSV 报告\n";
    cout << " 15. 规则手册\n";
    cout << "  0. 保存并退出\n";
}

void StarPetApp::actFeed() {
    runRound(PetPhase::Eating, false, "用户选择喂食");
}

void StarPetApp::actPlay() {
    runRound(PetPhase::Frolicking, false, "用户选择玩耍");
}

void StarPetApp::actRest() {
    runRound(PetPhase::Sleeping, false, "用户选择休息");
}

void StarPetApp::actAuto() {
    string reason;
    PetPhase phase = pickAuto(reason);
    runRound(phase, true, reason);
}

void StarPetApp::printProfile() const {
    cout << "\n---------------- 宠物状态 ----------------\n";
    cout << "名字：" << companion.name << "\n";
    cout << "回合数：" << companion.round
         << "    当前状态：" << phaseLabel(companion.phase)
         << "    最近行为：" << phaseLabel(companion.lastPhase) << "\n";
    cout << "饥饿：" << companion.vitals.hunger << "/100 " << barText(companion.vitals.hunger) << "\n";
    cout << "精力：" << companion.vitals.energy << "/100 " << barText(companion.vitals.energy) << "\n";
    cout << "情绪：" << companion.vitals.mood << "/100 " << barText(companion.vitals.mood) << "\n";
    cout << "健康：" << companion.vitals.health << "/100 " << barText(companion.vitals.health) << "\n";
    cout << "清洁：" << companion.vitals.cleanliness << "/100 " << barText(companion.vitals.cleanliness) << "\n";
    cout << "亲密度：" << companion.vitals.affection << "/100 " << barText(companion.vitals.affection) << "\n";
    cout << "等级：Lv." << companion.growth.level
         << "    经验：" << companion.growth.exp << "/" << xpToNext(companion.growth.level)
         << "    金币：" << companion.growth.coins << "\n";
    cout << "背包：普通粮 " << companion.bag.normalFood
         << "，营养餐 " << companion.bag.premiumFood
         << "，零食 " << companion.bag.snack
         << "，玩具 " << companion.bag.toy
         << "，药品 " << companion.bag.medicine
         << "，清洁用品 " << companion.bag.soap << "\n";
    cout << "行为选择模式：" << policyLabel(policy) << "\n";
    cout << "状态触发阈值：精力 <= 25 -> 睡眠；饥饿 >= 65 -> 进食；情绪 <= 30 -> 玩耍\n";

    cout << "\n---------------- 最近行为记录 ----------------\n";
    if (journal.empty()) {
        cout << "暂无行为记录。\n";
        return;
    }
    size_t showCount = journal.size() < 10 ? journal.size() : 10;
    size_t start = journal.size() - showCount;
    if (start > 0) {
        cout << "（共有 " << journal.size() << " 条记录，以下显示最近 "
             << showCount << " 条）\n";
    }
    for (size_t i = start; i < journal.size(); ++i) {
        cout << journal[i] << "\n";
    }
}

void StarPetApp::printStatistics() const {
    cout << "\n---------------- 统计信息 ----------------\n";
    cout << "总回合数：" << companion.round << "\n";
    cout << "用户操作次数：喂食 " << companion.tally.feeds
         << "，玩耍 " << companion.tally.plays
         << "，休息 " << companion.tally.rests << "\n";
    cout << "自动行为回合数：" << companion.tally.autoTurns << "\n";
    cout << "背包物品使用次数：" << companion.tally.itemUses
         << "    商店购买件数：" << companion.tally.shopBuys << "\n";
    cout << "累计获得金币：" << companion.tally.coinsEarned
         << "    累计消费金币：" << companion.tally.coinsSpent
         << "    当前金币：" << companion.growth.coins << "\n";
    cout << "各状态出现次数：\n";
    cout << "  空闲：" << companion.tally.stateHits[0]
         << "    进食：" << companion.tally.stateHits[1]
         << "    玩耍：" << companion.tally.stateHits[2]
         << "    睡眠：" << companion.tally.stateHits[3] << "\n";
    cout << "各状态占比：\n";
    cout << "  空闲：" << percentOf(companion.tally.stateHits[0], companion.round)
         << "    进食：" << percentOf(companion.tally.stateHits[1], companion.round)
         << "    玩耍：" << percentOf(companion.tally.stateHits[2], companion.round)
         << "    睡眠：" << percentOf(companion.tally.stateHits[3], companion.round) << "\n";
    cout << "当前属性：饥饿 " << companion.vitals.hunger
         << "，精力 " << companion.vitals.energy
         << "，情绪 " << companion.vitals.mood
         << "，健康 " << companion.vitals.health
         << "，清洁 " << companion.vitals.cleanliness
         << "，亲密度 " << companion.vitals.affection << "\n";
    cout << "当前等级：Lv." << companion.growth.level
         << "，经验 " << companion.growth.exp << "/" << xpToNext(companion.growth.level) << "\n";
}

void StarPetApp::renameCurrent() {
    cout << "\n当前宠物名字：" << companion.name << "\n";
    cout << "请输入新名字（输入 0 取消）：";
    string line;
    if (!readLineSafe(line)) return;
    line = trimCopy(line);
    if (line == "0") {
        cout << "已取消修改。\n";
        return;
    }
    string error;
    if (!validName(line, error)) {
        cout << error << "\n";
        return;
    }
    companion.name = line;
    cout << "名字已修改为「" << companion.name << "」。\n";
    if (!saveArchive()) cout << "提示：保存失败。\n";
}

void StarPetApp::togglePolicy() {
    policy = (policy == PolicyMode::RuleFirst)
             ? PolicyMode::ScoreFirst
             : PolicyMode::RuleFirst;
    cout << "\n行为选择模式已切换为：" << policyLabel(policy) << "\n";
    if (policy == PolicyMode::RuleFirst) {
        cout << "优先规则：睡眠 > 进食 > 玩耍 > 空闲。\n"
             << "触发阈值：精力 <= 25、饥饿 >= 65、情绪 <= 30。\n"
             << "同时满足多个条件时，严格按上述优先级选择。\n";
    } else {
        cout << "评分选择（拓展）：每回合计算四种行为的得分并取最高分，\n"
             << "得分相同则按 睡眠 > 进食 > 玩耍 > 空闲 的顺序选择。\n";
    }
    if (!saveArchive()) cout << "提示：保存失败。\n";
}

void StarPetApp::reAdopt() {
    cout << "\n重新领养会清空当前宠物的属性、统计和行为记录，确认吗？(y/n)：";
    string answer;
    if (!readLineSafe(answer)) return;
    answer = trimCopy(answer);
    if (answer != "y" && answer != "Y") {
        cout << "已取消重新领养。\n";
        return;
    }
    if (!askForNewPet()) {
        cout << "已取消重新领养。\n";
        return;
    }
    if (!saveArchive()) {
        cout << "提示：初始存档保存失败，请检查存档路径是否可写。\n";
    } else {
        cout << "新宠物已保存。\n";
    }
}

// 八、拓展模块

void StarPetApp::visitShop() {
    const vector<ShopItem>& items = shopCatalog();
    while (true) {
        cout << "\n---------------- 宠物商店 ----------------\n";
        cout << "当前金币：" << companion.growth.coins << "\n";
        for (size_t i = 0; i < items.size(); ++i) {
            cout << "  " << items[i].id << ". "
                 << items[i].name
                 << "（" << items[i].price << " 金币/件）"
                 << "  " << items[i].note << "\n";
        }
        cout << "  0. 返回主菜单\n";

        int choice = 0;
        if (!askIntRange("请选择商品编号（0 返回）：", 0, 6, choice)) return;
        if (choice == 0) return;

        int quantity = 0;
        if (!askIntRange("请输入购买数量（1-50，0 取消）：", 0, 50, quantity)) return;
        if (quantity == 0) {
            cout << "已取消购买。\n";
            continue;
        }

        const ShopItem& item = items[static_cast<size_t>(choice - 1)];
        long long totalCost = 1LL * item.price * quantity;
        if (totalCost > companion.growth.coins) {
            cout << "金币不足：需要 " << totalCost
                 << " 金币，当前只有 " << companion.growth.coins << " 金币。\n";
            continue;
        }

        companion.growth.coins -= static_cast<int>(totalCost);
        companion.tally.shopBuys += quantity;
        companion.tally.coinsSpent += static_cast<int>(totalCost);

        switch (item.id) {
            case 1: companion.bag.normalFood += quantity; break;
            case 2: companion.bag.premiumFood += quantity; break;
            case 3: companion.bag.snack += quantity; break;
            case 4: companion.bag.toy += quantity; break;
            case 5: companion.bag.medicine += quantity; break;
            case 6: companion.bag.soap += quantity; break;
            default: break;
        }

        cout << "购买成功：" << item.name << " x " << quantity
             << "，花费 " << totalCost << " 金币，剩余金币 "
             << companion.growth.coins << "。\n";
        if (!saveArchive()) {
            cout << "提示：存档保存失败，请检查存档路径是否可写。\n";
        }
    }
}

void StarPetApp::visitBag() {
    while (true) {
        cout << "\n---------------- 背包 ----------------\n";
        cout << "  1. 普通粮 x" << companion.bag.normalFood
             << "    饥饿额外 -20，情绪 +3，健康 +2\n";
        cout << "  2. 营养餐 x" << companion.bag.premiumFood
             << "    饥饿额外 -40，精力 +5，情绪 +6，健康 +5\n";
        cout << "  3. 零食 x" << companion.bag.snack
             << "    饥饿额外 -10，情绪 +12，健康 -1\n";
        cout << "  4. 玩具 x" << companion.bag.toy
             << "    可重复使用：精力 -15，情绪 +30，亲密度 +5\n";
        cout << "  5. 药品 x" << companion.bag.medicine
             << "    健康 +30，以睡眠方式休养\n";
        cout << "  6. 清洁用品 x" << companion.bag.soap
             << "    清洁 +40，情绪 +3（以空闲方式护理）\n";
        cout << "  0. 返回主菜单\n";

        int choice = 0;
        if (!askIntRange("请选择要使用的物品（0 返回）：", 0, 6, choice)) return;
        if (choice == 0) return;
        consumeItem(choice);
    }
}

void StarPetApp::consumeItem(int itemId) {
    switch (itemId) {
        case 1:
            if (companion.bag.normalFood <= 0) {
                cout << "普通粮不足，请先到商店购买。\n";
                return;
            }
            --companion.bag.normalFood;
            runRound(PetPhase::Eating, false, "使用背包物品：普通粮", 1);
            break;
        case 2:
            if (companion.bag.premiumFood <= 0) {
                cout << "营养餐不足，请先到商店购买。\n";
                return;
            }
            --companion.bag.premiumFood;
            runRound(PetPhase::Eating, false, "使用背包物品：营养餐", 2);
            break;
        case 3:
            if (companion.bag.snack <= 0) {
                cout << "零食不足，请先到商店购买。\n";
                return;
            }
            --companion.bag.snack;
            runRound(PetPhase::Eating, false, "使用背包物品：零食", 3);
            break;
        case 4:
            if (companion.bag.toy <= 0) {
                cout << "还没有玩具，请先到商店购买。\n";
                return;
            }
            runRound(PetPhase::Frolicking, false, "使用背包物品：玩具（可重复使用）", 4);
            break;
        case 5:
            if (companion.bag.medicine <= 0) {
                cout << "药品不足，请先到商店购买。\n";
                return;
            }
            --companion.bag.medicine;
            runRound(PetPhase::Sleeping, false, "使用背包物品：药品（休养恢复健康）", 5);
            break;
        case 6:
            if (companion.bag.soap <= 0) {
                cout << "清洁用品不足，请先到商店购买。\n";
                return;
            }
            --companion.bag.soap;
            runRound(PetPhase::Resting, false, "使用背包物品：清洁用品（护理清洁）", 6);
            break;
        default:
            cout << "无效的物品编号。\n";
            break;
    }
}

void StarPetApp::previewPolicy() const {
    string ruleReason;
    string scoreReason;
    int scores[4] = {0, 0, 0, 0};
    PetPhase rulePhase = pickByRule(ruleReason);
    PetPhase scorePhase = pickByScore(scoreReason, scores);

    cout << "\n---------------- 行为评分预览 ----------------\n";
    cout << "当前核心属性：饥饿 " << companion.vitals.hunger
         << "，精力 " << companion.vitals.energy
         << "，情绪 " << companion.vitals.mood << "\n";
    cout << "阈值命中情况：\n";
    cout << "  精力 <= 25（睡眠）：" << (companion.vitals.energy <= 25 ? "是" : "否") << "\n";
    cout << "  饥饿 >= 65（进食）：" << (companion.vitals.hunger >= 65 ? "是" : "否") << "\n";
    cout << "  情绪 <= 30（玩耍）：" << (companion.vitals.mood <= 30 ? "是" : "否") << "\n";

    cout << "\n优先规则模式预测：行为 = " << phaseLabel(rulePhase) << "\n";
    cout << "  原因：" << ruleReason << "\n";
    cout << "\n评分选择模式预测：行为 = " << phaseLabel(scorePhase) << "\n";
    cout << "  原因：" << scoreReason << "\n";
    cout << "  评分明细：\n";
    const char* names[4] = {"睡眠", "进食", "玩耍", "空闲"};
    const int scale = 150;
    for (int i = 0; i < 4; ++i) {
        int normalized = clampValue(scores[i] * 100 / scale, 0, 100);
        cout << "    " << setw(4) << names[i]
             << "：" << setw(3) << scores[i] << "  "
             << barText(normalized) << "\n";
    }

    cout << "\n当前自动行为模式：" << policyLabel(policy) << "\n";
    cout << "当前模式下实际会选择："
         << phaseLabel(policy == PolicyMode::RuleFirst ? rulePhase : scorePhase)
         << "\n";
    cout << "提示：本页面只用于预测和比较，不消耗回合、不改变宠物属性。\n";
}

bool StarPetApp::badgeEarned(int id) const {
    switch (id) {
        case 1:
            return companion.round >= 1;
        case 2:
            return companion.tally.feeds >= 1;
        case 3:
            return companion.tally.feeds >= 10;
        case 4:
            return companion.tally.plays >= 10;
        case 5:
            return companion.tally.rests >= 5;
        case 6:
            return companion.tally.autoTurns >= 1;
        case 7:
            return companion.tally.stateHits[0] > 0 &&
                   companion.tally.stateHits[1] > 0 &&
                   companion.tally.stateHits[2] > 0 &&
                   companion.tally.stateHits[3] > 0;
        case 8:
            return companion.growth.level >= 2;
        case 9:
            return companion.round >= 1 && companion.vitals.health >= 100;
        case 10:
            return companion.vitals.cleanliness >= 95;
        case 11:
            return companion.vitals.affection >= 50;
        case 12:
            return companion.growth.coins >= 100;
        case 13:
            return companion.growth.level >= 5;
        default:
            return false;
    }
}

int StarPetApp::earnedBadgeCount() const {
    const vector<BadgeInfo>& badges = badgeCatalog();
    int count = 0;
    for (size_t i = 0; i < badges.size(); ++i) {
        if (badgeEarned(badges[i].id)) ++count;
    }
    return count;
}

void StarPetApp::printBadgeWall() const {
    const vector<BadgeInfo>& badges = badgeCatalog();
    int earned = earnedBadgeCount();
    cout << "\n---------------- 成就系统 ----------------\n";
    cout << "已解锁：" << earned << " / " << badges.size() << "\n";
    cout << "------------------------------------------------------------\n";
    for (size_t i = 0; i < badges.size(); ++i) {
        bool ok = badgeEarned(badges[i].id);
        cout << (ok ? "  [已达成] " : "  [未达成] ")
             << setw(2) << badges[i].id << ". "
             << badges[i].name << "\n";
        cout << "           条件：" << badges[i].hint << "\n";
    }
    cout << "------------------------------------------------------------\n";
    cout << "提示：成就依据累计操作和当前属性自动计算，不需要手动领取。\n";
}

void StarPetApp::exportCsv() const {
    const string reportFile = "pet_report.csv";
    const string historyFile = "pet_history.csv";

    ofstream report(reportFile.c_str(), ios::out | ios::trunc | ios::binary);
    if (!report) {
        cout << "导出失败：无法写入 " << reportFile << "\n";
        return;
    }
    report << "\xEF\xBB\xBF";
    report << "字段,值\n";
    report << "宠物名字," << csvQuote(companion.name) << "\n";
    report << "回合数," << companion.round << "\n";
    report << "饥饿," << companion.vitals.hunger << "\n";
    report << "精力," << companion.vitals.energy << "\n";
    report << "情绪," << companion.vitals.mood << "\n";
    report << "健康," << companion.vitals.health << "\n";
    report << "清洁," << companion.vitals.cleanliness << "\n";
    report << "亲密度," << companion.vitals.affection << "\n";
    report << "等级," << companion.growth.level << "\n";
    report << "经验," << companion.growth.exp << "\n";
    report << "金币," << companion.growth.coins << "\n";
    report << "普通粮," << companion.bag.normalFood << "\n";
    report << "营养餐," << companion.bag.premiumFood << "\n";
    report << "零食," << companion.bag.snack << "\n";
    report << "玩具," << companion.bag.toy << "\n";
    report << "药品," << companion.bag.medicine << "\n";
    report << "清洁用品," << companion.bag.soap << "\n";
    report << "当前状态," << phaseLabel(companion.phase) << "\n";
    report << "最近行为," << phaseLabel(companion.lastPhase) << "\n";
    report << "行为选择模式," << policyLabel(policy) << "\n";
    report << "喂食次数," << companion.tally.feeds << "\n";
    report << "玩耍次数," << companion.tally.plays << "\n";
    report << "休息次数," << companion.tally.rests << "\n";
    report << "自动行为回合," << companion.tally.autoTurns << "\n";
    report << "状态次数-空闲," << companion.tally.stateHits[0] << "\n";
    report << "状态次数-进食," << companion.tally.stateHits[1] << "\n";
    report << "状态次数-玩耍," << companion.tally.stateHits[2] << "\n";
    report << "状态次数-睡眠," << companion.tally.stateHits[3] << "\n";
    report << "物品使用次数," << companion.tally.itemUses << "\n";
    report << "商店购买件数," << companion.tally.shopBuys << "\n";
    report << "累计获得金币," << companion.tally.coinsEarned << "\n";
    report << "累计消费金币," << companion.tally.coinsSpent << "\n";
    report << "已解锁成就数," << earnedBadgeCount() << "\n";
    report << "行为记录条数," << journal.size() << "\n";
    report.close();

    ofstream hist(historyFile.c_str(), ios::out | ios::trunc | ios::binary);
    if (!hist) {
        cout << "导出失败：无法写入 " << historyFile << "\n";
        return;
    }
    hist << "\xEF\xBB\xBF";
    hist << "序号,行为记录\n";
    for (size_t i = 0; i < journal.size(); ++i) {
        hist << (i + 1) << "," << csvQuote(journal[i]) << "\n";
    }
    hist.close();

    cout << "\n导出成功：\n";
    cout << "  宠物报告：" << reportFile << "\n";
    cout << "  行为记录：" << historyFile << "\n";
    cout << "文件位于程序当前工作目录，可用 Excel 或文本编辑器打开。\n";
}

void StarPetApp::printGuide() const {
    cout << "\n==================== 规则说明与帮助 ====================\n";
    cout << "一、核心属性：\n";
    cout << "  饥饿：0~100，越大越饿；\n";
    cout << "  精力：0~100，越大越有精神；\n";
    cout << "  情绪：0~100，越大越开心。\n";
    cout << "\n二、拓展属性：\n";
    cout << "  健康：0~100，长期饥饿、疲惫或脏乱会下降；\n";
    cout << "  清洁：0~100，每回合自然下降，可用清洁用品恢复；\n";
    cout << "  亲密度：0~100，玩耍和玩具可以提升；\n";
    cout << "  等级/经验：完成回合获得经验，升级会奖励金币；\n";
    cout << "  金币：用于宠物商店购买物品。\n";
    cout << "\n三、状态与转换：\n";
    cout << "  状态共四种：空闲(Idle)、进食(Eating)、玩耍(Playing)、睡眠(Sleeping)。\n";
    cout << "  每个回合只执行一个行为，回合结束后自动回到空闲状态。\n";
    cout << "\n  空闲 --用户喂食 / 自动判定为进食--> 进食 --回合结束--> 空闲\n";
    cout << "  空闲 --用户玩耍 / 自动判定为玩耍--> 玩耍 --回合结束--> 空闲\n";
    cout << "  空闲 --用户休息 / 自动判定为睡眠--> 睡眠 --回合结束--> 空闲\n";
    cout << "\n四、优先规则（基础）：\n";
    cout << "  固定优先级：睡眠 > 进食 > 玩耍 > 空闲。\n";
    cout << "  1. 精力 <= 25，选择睡眠；\n";
    cout << "  2. 否则若饥饿 >= 65，选择进食；\n";
    cout << "  3. 否则若情绪 <= 30，选择玩耍；\n";
    cout << "  4. 否则进入空闲。\n";
    cout << "  当宠物又饿又困（饥饿 >= 65 且精力 <= 25）时，会优先睡眠。\n";
    cout << "\n五、评分选择（拓展）：\n";
    cout << "  睡眠得分 = (100 - 精力) + (精力 <= 25 ? 40 : 0)\n";
    cout << "  进食得分 = 饥饿 + (饥饿 >= 65 ? 40 : 0)\n";
    cout << "  玩耍得分 = (100 - 情绪) + (情绪 <= 30 ? 40 : 0) + (精力 >= 40 ? 10 : 0)\n";
    cout << "  空闲得分 = 20\n";
    cout << "  选择得分最高者；同分按 睡眠 > 进食 > 玩耍 > 空闲 处理。\n";
    cout << "\n六、每回合核心属性变化（含基础漂移）：\n";
    cout << "  基础漂移：饥饿 +6，精力 -4，情绪 -3；\n";
    cout << "  进食：饥饿 -24，精力 -4，情绪 +2；\n";
    cout << "  玩耍：饥饿 +14，精力 -24，情绪 +19；\n";
    cout << "  睡眠：饥饿 +6，精力 +26，情绪 +0；\n";
    cout << "  空闲：饥饿 +6，精力 -4，情绪 -3。\n";
    cout << "  所有属性计算后均截断到 0~100，并在输出中提示触底或触顶。\n";
    cout << "\n七、物品与商店：\n";
    cout << "  菜单 10 进入商店，用金币购买普通粮、营养餐、零食、玩具、药品、清洁用品；\n";
    cout << "  菜单 11 打开背包并使用物品，不同物品有不同属性效果；\n";
    cout << "  玩具可重复使用，其余消耗品使用后数量减 1；\n";
    cout << "  使用物品会消耗一个回合，并计入“物品使用次数”。\n";
    cout << "\n八、存档与导出：\n";
    cout << "  每完成一个回合会自动保存，退出时也会再次保存；\n";
    cout << "  启动时自动读取同一存档文件，可以继续上次进度；\n";
    cout << "  菜单 14 会导出 pet_report.csv 和 pet_history.csv；\n";
    cout << "  支持读取旧版 PET_SAVE_V1 存档，并保存为新版 PET_SAVE_V2。\n";
    cout << "\n九、测试建议：\n";
    cout << "  1. 连续喂食 3 次，观察饥饿值在 0 处被截断；\n";
    cout << "  2. 玩耍 2 次后选择菜单 4，观察又饿又困时优先睡眠；\n";
    cout << "  3. 休息到精力 100，观察触顶提示；\n";
    cout << "  4. 切换评分模式，用菜单 12 对比两种模式的预测；\n";
    cout << "  5. 退出后重新启动，检查属性、统计与行为记录是否恢复。\n";
    cout << "========================================================\n";
}

// 九、主循环与入口

void StarPetApp::launch() {
    cout << "============================================================\n";
    cout << "                  虚 拟 宠 物 系 统\n";
    cout << "           有限状态机（FSM）与行为选择\n";
    cout << "============================================================\n";

    if (restoreArchive()) {
        cout << "已从存档文件 " << saveFile << " 读取宠物「" << companion.name
             << "」，当前第 " << companion.round << " 回合。\n";
    } else if (fileError == "未找到存档文件") {
        cout << "未找到存档文件 " << saveFile << "，请先创建一只宠物。\n";
        if (!askForNewPet()) {
            cout << "未创建宠物，程序退出。\n";
            return;
        }
        if (!saveArchive()) {
            cout << "提示：初始存档保存失败，请检查当前目录是否可写。\n";
        }
    } else {
        cout << "存档读取失败：" << fileError << "\n";
        cout << "是否清空损坏的存档并重新创建宠物？(y/n)：";
        string answer;
        if (!readLineSafe(answer)) return;
        answer = trimCopy(answer);
        if (answer != "y" && answer != "Y") {
            cout << "程序退出。\n";
            return;
        }
        if (!askForNewPet()) {
            cout << "未创建宠物，程序退出。\n";
            return;
        }
        if (!saveArchive()) {
            cout << "提示：初始存档保存失败，请检查当前目录是否可写。\n";
        }
    }

    while (true) {
        drawMenu();
        cout << "请选择操作（0-15）：";

        string line;
        if (!readLineSafe(line)) {
            saveArchive();
            cout << "\n输入结束，已保存并退出。\n";
            return;
        }
        line = trimCopy(line);
        if (line.empty()) {
            cout << "输入为空，请重新选择。\n";
            continue;
        }

        int choice = -1;
        {
            stringstream ss(line);
            int value = 0;
            char extra = 0;
            if ((ss >> value) && !(ss >> extra)) {
                choice = value;
            }
        }
        if (choice < 0 || choice > 15) {
            cout << "输入无效，请输入 0 到 15 之间的整数。\n";
            continue;
        }

        switch (choice) {
            case 1: actFeed(); break;
            case 2: actPlay(); break;
            case 3: actRest(); break;
            case 4: actAuto(); break;
            case 5: printProfile(); break;
            case 6: printStatistics(); break;
            case 7: renameCurrent(); break;
            case 8: togglePolicy(); break;
            case 9: reAdopt(); break;
            case 10: visitShop(); break;
            case 11: visitBag(); break;
            case 12: previewPolicy(); break;
            case 13: printBadgeWall(); break;
            case 14: exportCsv(); break;
            case 15: printGuide(); break;
            case 0:
                if (!saveArchive()) {
                    cout << "保存失败，请检查当前目录是否可写。\n";
                } else {
                    cout << "已保存存档，再见！\n";
                }
                return;
        }
    }
}
}

int main(int argc, char* argv[]) {
#ifdef _WIN32
    SetConsoleOutputCP(65001);
    SetConsoleCP(65001);
#endif

    string savePath = "pet_save.txt";
    if (argc >= 2 && argv[1] != NULL && argv[1][0] != '\0') {
        savePath = argv[1];
    }

    starpet::StarPetApp app(savePath);
    app.launch();
    return 0;
}
