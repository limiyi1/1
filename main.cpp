// ============================================================
// 高级语言程序设计综合实验大作业 —— 05 虚拟宠物系统
// 核心方法：有限状态机（FSM）+ 行为选择 + 文件存档
//
// 编译环境：C++11 及以上（Windows 下 Dev-C++ / MSYS2 g++ 均可）
// 示例：g++ -std=c++11 -finput-charset=UTF-8 -fexec-charset=UTF-8 main.cpp -o virtual_pet
// 运行：virtual_pet             （默认读写当前目录下的 pet_save.txt）
//       virtual_pet my_save.txt （可选：指定存档文件名）
// ============================================================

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

#ifdef _WIN32
#include <windows.h>
#endif

using namespace std;

// -------------------- 枚举与数据结构 --------------------

enum class PetState {
    Idle = 0,      // 空闲
    Eating = 1,    // 进食
    Playing = 2,   // 玩耍
    Sleeping = 3   // 睡眠
};

enum class SelectMode {
    Priority,   // 优先规则模式（基础要求）
    Scoring     // 评分选择模式（拓展功能）
};

struct Stats {
    int feeds = 0;          // 成功喂食次数
    int plays = 0;          // 玩耍次数
    int rests = 0;          // 休息次数
    int autoTurns = 0;      // 自动行为回合数
    int stateCount[4] = {0, 0, 0, 0}; // 各状态出现次数：空闲/进食/玩耍/睡眠
};

struct Pet {
    string name = "未命名";
    int hunger = 40;   // 饥饿值，0~100，越大越饿
    int energy = 70;   // 精力值，0~100，越大越有精神
    int mood = 60;     // 情绪值，0~100，越大越开心

    PetState state = PetState::Idle;          // 当前状态（回合结束后回到空闲）
    PetState lastBehavior = PetState::Idle;   // 最近一次执行的行为
    int round = 0;                            // 已经进行的回合数
    Stats stats;
};

// -------------------- 通用辅助函数 --------------------

static string trim(const string& s) {
    size_t a = 0, b = s.size();
    while (a < b && isspace(static_cast<unsigned char>(s[a]))) ++a;
    while (b > a && isspace(static_cast<unsigned char>(s[b - 1]))) --b;
    return s.substr(a, b - a);
}

static int clampInt(int value, int low, int high) {
    if (value < low) return low;
    if (value > high) return high;
    return value;
}

static string stateDisplay(PetState state) {
    switch (state) {
        case PetState::Idle:     return "空闲";
        case PetState::Eating:   return "进食";
        case PetState::Playing:  return "玩耍";
        case PetState::Sleeping: return "睡眠";
    }
    return "未知";
}

static string stateKey(PetState state) {
    switch (state) {
        case PetState::Idle:     return "Idle";
        case PetState::Eating:   return "Eating";
        case PetState::Playing:  return "Playing";
        case PetState::Sleeping: return "Sleeping";
    }
    return "Idle";
}

static bool parseState(const string& key, PetState& state) {
    if (key == "Idle")     { state = PetState::Idle;     return true; }
    if (key == "Eating")   { state = PetState::Eating;   return true; }
    if (key == "Playing")  { state = PetState::Playing;  return true; }
    if (key == "Sleeping") { state = PetState::Sleeping; return true; }
    return false;
}

static string modeDisplay(SelectMode mode) {
    return mode == SelectMode::Priority ? "优先规则" : "评分选择";
}

static string modeKey(SelectMode mode) {
    return mode == SelectMode::Priority ? "Priority" : "Scoring";
}

static bool parseMode(const string& key, SelectMode& mode) {
    if (key == "Priority") { mode = SelectMode::Priority; return true; }
    if (key == "Scoring")  { mode = SelectMode::Scoring;  return true; }
    return false;
}

static string makeBar(int value) {
    value = clampInt(value, 0, 100);
    int filled = value / 5; // 20 格，每格代表 5
    return "[" + string(filled, '#') + string(20 - filled, '-') + "]";
}

static bool readLine(string& line) {
    if (!getline(cin, line)) return false;
    if (!line.empty() && line.back() == '\r') line.pop_back();
    return true;
}

static bool validPetName(const string& name, string& error) {
    if (name.empty()) {
        error = "名字不能为空，请重新输入。";
        return false;
    }
    if (name.size() > 60) {
        error = "名字太长，请控制在约 20 个汉字以内。";
        return false;
    }
    if (name.find('=') != string::npos) {
        error = "名字中不能包含 = 字符。";
        return false;
    }
    return true;
}

// -------------------- 宠物系统类 --------------------

class PetSystem {
public:
    explicit PetSystem(const string& savePath) : filePath(savePath) {}

    void run();

private:
    string filePath;
    bool hasPet = false;
    Pet pet;
    SelectMode mode = SelectMode::Priority;
    vector<string> history;      // 行为记录，最多保存 200 条
    string loadError;

    // 文件读写
    bool loadPet();
    bool savePet();

    // 宠物与回合
    void initPet(const string& name);
    bool promptCreatePet();
    PetState decideAutoBehavior(string& reason) const;
    void executeTurn(PetState behavior, bool autoChosen, const string& reason);

    // 菜单功能
    void printMenu() const;
    void feed();
    void play();
    void rest();
    void freeTurn();
    void showStatusAndHistory() const;
    void showStats() const;
    void renamePet();
    void toggleMode();
    void readoptPet();
};

// -------------------- 文件读写 --------------------

bool PetSystem::loadPet() {
    ifstream fin(filePath.c_str());
    if (!fin) {
        loadError = "未找到存档文件";
        return false;
    }

    string line;
    bool sawHeader = false;
    map<string, string> kv;
    vector<string> logLines;

    while (getline(fin, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        // 兼容记事本可能添加的 UTF-8 BOM
        if (line.size() >= 3 &&
            static_cast<unsigned char>(line[0]) == 0xEF &&
            static_cast<unsigned char>(line[1]) == 0xBB &&
            static_cast<unsigned char>(line[2]) == 0xBF) {
            line.erase(0, 3);
        }
        if (line.empty()) continue;

        if (line == "PET_SAVE_V1") {
            sawHeader = true;
            continue;
        }
        if (line.rfind("log=", 0) == 0) {
            logLines.push_back(line.substr(4));
            continue;
        }

        size_t pos = line.find('=');
        if (pos == string::npos) {
            loadError = "存档格式错误：存在无法解析的行";
            return false;
        }
        kv[line.substr(0, pos)] = line.substr(pos + 1);
    }

    if (!sawHeader) {
        loadError = "存档缺少版本标记 PET_SAVE_V1";
        return false;
    }

    auto get = [&](const string& key, string& out) -> bool {
        map<string, string>::const_iterator it = kv.find(key);
        if (it == kv.end()) {
            loadError = "存档缺少字段：" + key;
            return false;
        }
        out = it->second;
        return true;
    };
    auto getInt = [&](const string& key, int& out) -> bool {
        string s;
        if (!get(key, s)) return false;
        try {
            size_t idx = 0;
            int value = stoi(s, &idx);
            if (idx != s.size()) {
                loadError = "字段不是合法整数：" + key;
                return false;
            }
            out = value;
        } catch (...) {
            loadError = "字段不是合法整数：" + key;
            return false;
        }
        return true;
    };

    string name, stateStr, lastStr, modeStr;
    int hunger, energy, mood, round;
    int feeds, plays, rests, autos;
    int sIdle, sEating, sPlaying, sSleeping;

    if (!get("name", name) ||
        !getInt("hunger", hunger) ||
        !getInt("energy", energy) ||
        !getInt("mood", mood) ||
        !get("state", stateStr) ||
        !get("lastBehavior", lastStr) ||
        !getInt("round", round) ||
        !getInt("feeds", feeds) ||
        !getInt("plays", plays) ||
        !getInt("rests", rests) ||
        !getInt("autos", autos) ||
        !getInt("stateIdle", sIdle) ||
        !getInt("stateEating", sEating) ||
        !getInt("statePlaying", sPlaying) ||
        !getInt("stateSleeping", sSleeping) ||
        !get("mode", modeStr)) {
        return false;
    }

    PetState state, lastBehavior;
    SelectMode loadedMode;
    if (!parseState(stateStr, state) || !parseState(lastStr, lastBehavior)) {
        loadError = "存档中的状态字段无效";
        return false;
    }
    if (!parseMode(modeStr, loadedMode)) {
        loadError = "存档中的行为选择模式无效";
        return false;
    }

    string nameError;
    if (!validPetName(name, nameError)) {
        loadError = "存档中的宠物名字无效：" + nameError;
        return false;
    }
    if (hunger < 0 || hunger > 100 || energy < 0 || energy > 100 ||
        mood < 0 || mood > 100) {
        loadError = "存档中的属性值超出 0~100 范围";
        return false;
    }
    if (round < 0 || feeds < 0 || plays < 0 || rests < 0 || autos < 0 ||
        sIdle < 0 || sEating < 0 || sPlaying < 0 || sSleeping < 0) {
        loadError = "存档中的计数为负数";
        return false;
    }

    Pet loaded;
    loaded.name = name;
    loaded.hunger = hunger;
    loaded.energy = energy;
    loaded.mood = mood;
    loaded.state = state;
    loaded.lastBehavior = lastBehavior;
    loaded.round = round;
    loaded.stats.feeds = feeds;
    loaded.stats.plays = plays;
    loaded.stats.rests = rests;
    loaded.stats.autoTurns = autos;
    loaded.stats.stateCount[0] = sIdle;
    loaded.stats.stateCount[1] = sEating;
    loaded.stats.stateCount[2] = sPlaying;
    loaded.stats.stateCount[3] = sSleeping;

    pet = loaded;
    mode = loadedMode;
    history = logLines;
    if (history.size() > 200) {
        history.erase(history.begin(), history.begin() + (history.size() - 200));
    }
    hasPet = true;
    loadError.clear();
    return true;
}

bool PetSystem::savePet() {
    ofstream fout(filePath.c_str(), ios::out | ios::trunc);
    if (!fout) return false;

    fout << "PET_SAVE_V1\n";
    fout << "name=" << pet.name << "\n";
    fout << "hunger=" << pet.hunger << "\n";
    fout << "energy=" << pet.energy << "\n";
    fout << "mood=" << pet.mood << "\n";
    fout << "state=" << stateKey(pet.state) << "\n";
    fout << "lastBehavior=" << stateKey(pet.lastBehavior) << "\n";
    fout << "round=" << pet.round << "\n";
    fout << "feeds=" << pet.stats.feeds << "\n";
    fout << "plays=" << pet.stats.plays << "\n";
    fout << "rests=" << pet.stats.rests << "\n";
    fout << "autos=" << pet.stats.autoTurns << "\n";
    fout << "stateIdle=" << pet.stats.stateCount[0] << "\n";
    fout << "stateEating=" << pet.stats.stateCount[1] << "\n";
    fout << "statePlaying=" << pet.stats.stateCount[2] << "\n";
    fout << "stateSleeping=" << pet.stats.stateCount[3] << "\n";
    fout << "mode=" << modeKey(mode) << "\n";
    for (size_t i = 0; i < history.size(); ++i) {
        fout << "log=" << history[i] << "\n";
    }

    return fout.good();
}

// -------------------- 宠物与回合处理 --------------------

void PetSystem::initPet(const string& name) {
    pet = Pet();
    pet.name = name;
    pet.hunger = 40;
    pet.energy = 70;
    pet.mood = 60;
    pet.state = PetState::Idle;
    pet.lastBehavior = PetState::Idle;
    pet.round = 0;
    mode = SelectMode::Priority;
    history.clear();
    hasPet = true;
}

bool PetSystem::promptCreatePet() {
    while (true) {
        cout << "\n请输入新宠物的名字（输入 0 取消）：";
        string line;
        if (!readLine(line)) return false;
        line = trim(line);
        if (line == "0") return false;

        string error;
        if (!validPetName(line, error)) {
            cout << error << "\n";
            continue;
        }

        initPet(line);
        cout << "已创建宠物「" << pet.name << "」。"
             << "初始属性：饥饿 40，精力 70，情绪 60。\n";
        return true;
    }
}

// 自动行为选择：根据当前模式和属性决定本回合行为，并返回可读的原因
PetState PetSystem::decideAutoBehavior(string& reason) const {
    if (mode == SelectMode::Priority) {
        // 固定优先级：睡眠 > 进食 > 玩耍 > 空闲
        if (pet.energy <= 25) {
            reason = "优先规则：精力 " + to_string(pet.energy) +
                     " ≤ 25，睡眠优先级最高（睡眠 > 进食 > 玩耍 > 空闲）";
            return PetState::Sleeping;
        }
        if (pet.hunger >= 65) {
            reason = "优先规则：精力尚可，饥饿 " + to_string(pet.hunger) +
                     " ≥ 65，选择进食";
            return PetState::Eating;
        }
        if (pet.mood <= 30) {
            reason = "优先规则：饥饿与精力未触发阈值，情绪 " + to_string(pet.mood) +
                     " ≤ 30，选择玩耍";
            return PetState::Playing;
        }
        reason = "优先规则：饥饿 < 65、精力 > 25、情绪 > 30，未达到触发阈值，进入空闲";
        return PetState::Idle;
    }

    // 评分选择模式（拓展功能）
    int sleepScore = (100 - pet.energy) + (pet.energy <= 25 ? 40 : 0);
    int eatScore   = pet.hunger + (pet.hunger >= 65 ? 40 : 0);
    int playScore  = (100 - pet.mood) + (pet.mood <= 30 ? 40 : 0) +
                     (pet.energy >= 40 ? 10 : 0);
    int idleScore  = 20;

    struct Item {
        PetState state;
        int score;
    };
    // 顺序同时作为同分时的优先级：睡眠 > 进食 > 玩耍 > 空闲
    Item items[4] = {
        {PetState::Sleeping, sleepScore},
        {PetState::Eating,   eatScore},
        {PetState::Playing,  playScore},
        {PetState::Idle,     idleScore}
    };

    int best = 0;
    for (int i = 1; i < 4; ++i) {
        if (items[i].score > items[best].score) best = i;
    }

    ostringstream why;
    why << "评分选择：睡眠 " << sleepScore
        << "，进食 " << eatScore
        << "，玩耍 " << playScore
        << "，空闲 " << idleScore
        << "；选择得分最高项（同分按 睡眠 > 进食 > 玩耍 > 空闲 处理）";
    reason = why.str();
    return items[best].state;
}

void PetSystem::executeTurn(PetState behavior, bool autoChosen, const string& reason) {
    const int oldHunger = pet.hunger;
    const int oldEnergy = pet.energy;
    const int oldMood = pet.mood;

    // 基础漂移：每回合饥饿 +6，精力 -4，情绪 -3
    int dh = 6, de = -4, dm = -3;

    // 行为带来的额外变化
    switch (behavior) {
        case PetState::Eating:
            dh -= 30;   // 进食
            dm += 5;
            break;
        case PetState::Playing:
            dh += 8;    // 玩耍消耗精力、增加饥饿，但提升情绪
            de -= 20;
            dm += 22;
            break;
        case PetState::Sleeping:
            de += 30;   // 睡眠恢复精力
            dm += 3;
            break;
        case PetState::Idle:
            break;
    }

    const int rawHunger = oldHunger + dh;
    const int rawEnergy = oldEnergy + de;
    const int rawMood = oldMood + dm;

    const int newHunger = clampInt(rawHunger, 0, 100);
    const int newEnergy = clampInt(rawEnergy, 0, 100);
    const int newMood = clampInt(rawMood, 0, 100);

    pet.hunger = newHunger;
    pet.energy = newEnergy;
    pet.mood = newMood;

    // 本回合进入对应状态；回合结束后统一回到 Idle
    pet.state = behavior;
    pet.lastBehavior = behavior;
    ++pet.round;

    if (autoChosen) {
        ++pet.stats.autoTurns;
    } else {
        if (behavior == PetState::Eating) ++pet.stats.feeds;
        else if (behavior == PetState::Playing) ++pet.stats.plays;
        else if (behavior == PetState::Sleeping) ++pet.stats.rests;
    }
    ++pet.stats.stateCount[static_cast<int>(behavior)];

    // 记录触界信息，便于观察属性上下限
    vector<string> bounds;
    if (rawHunger < 0) bounds.push_back("饥饿触底 0");
    else if (rawHunger > 100) bounds.push_back("饥饿触顶 100");
    if (rawEnergy < 0) bounds.push_back("精力触底 0");
    else if (rawEnergy > 100) bounds.push_back("精力触顶 100");
    if (rawMood < 0) bounds.push_back("情绪触底 0");
    else if (rawMood > 100) bounds.push_back("情绪触顶 100");

    string boundaryNote;
    if (!bounds.empty()) {
        boundaryNote = "触界：";
        for (size_t i = 0; i < bounds.size(); ++i) {
            if (i > 0) boundaryNote += "、";
            boundaryNote += bounds[i];
        }
    }

    // 写入行为记录（只保留最近 200 条）
    ostringstream record;
    record << "[第 " << pet.round << " 回合] "
           << (autoChosen ? "自动选择" : "用户操作") << " -> "
           << stateDisplay(behavior) << "；触发：" << reason
           << "；属性：饥饿 " << oldHunger << "->" << newHunger
           << "，精力 " << oldEnergy << "->" << newEnergy
           << "，情绪 " << oldMood << "->" << newMood;
    if (!boundaryNote.empty()) record << "；" << boundaryNote;
    history.push_back(record.str());
    if (history.size() > 200) {
        history.erase(history.begin(), history.begin() + (history.size() - 200));
    }

    // 控制台输出当前行为与触发原因
    cout << "\n【第 " << pet.round << " 回合】"
         << (autoChosen ? "（自动行为）" : "（用户操作）") << "\n";
    cout << "行为：" << stateDisplay(behavior) << "\n";
    cout << "触发原因：" << reason << "\n";
    cout << "属性变化：饥饿 " << oldHunger << " -> " << newHunger
         << "，精力 " << oldEnergy << " -> " << newEnergy
         << "，情绪 " << oldMood << " -> " << newMood << "\n";
    if (!boundaryNote.empty()) cout << boundaryNote << "\n";

    // 回合结束，回到空闲状态
    pet.state = PetState::Idle;

    if (!savePet()) {
        cout << "提示：本回合自动保存失败，请检查存档路径是否可写。\n";
    } else {
        cout << "（本回合结果已自动保存）\n";
    }
}

// -------------------- 菜单功能 --------------------

void PetSystem::feed() {
    executeTurn(PetState::Eating, false, "用户选择喂食");
}

void PetSystem::play() {
    executeTurn(PetState::Playing, false, "用户选择玩耍");
}

void PetSystem::rest() {
    executeTurn(PetState::Sleeping, false, "用户选择休息");
}

void PetSystem::freeTurn() {
    string reason;
    PetState behavior = decideAutoBehavior(reason);
    executeTurn(behavior, true, reason);
}

void PetSystem::printMenu() const {
    cout << "\n============================================================\n";
    cout << "                    虚 拟 宠 物 系 统\n";
    cout << "============================================================\n";
    cout << "宠物：" << pet.name
         << "    回合：" << pet.round
         << "    当前状态：" << stateDisplay(pet.state)
         << "    最近行为：" << stateDisplay(pet.lastBehavior) << "\n";
    cout << "饥饿：" << pet.hunger << "/100 " << makeBar(pet.hunger)
         << "    精力：" << pet.energy << "/100 " << makeBar(pet.energy) << "\n";
    cout << "情绪：" << pet.mood << "/100 " << makeBar(pet.mood)
         << "    行为模式：" << modeDisplay(mode) << "\n";
    cout << "------------------------------------------------------------\n";
    cout << "  1. 喂食\n";
    cout << "  2. 玩耍\n";
    cout << "  3. 休息\n";
    cout << "  4. 让宠物自己决定（触发行为选择）\n";
    cout << "  5. 查看状态和行为记录\n";
    cout << "  6. 查看统计信息\n";
    cout << "  7. 修改宠物名字\n";
    cout << "  8. 切换行为选择模式（优先规则 / 评分选择）\n";
    cout << "  9. 重新领养宠物（清空原数据）\n";
    cout << "  0. 保存并退出\n";
}

void PetSystem::showStatusAndHistory() const {
    cout << "\n---------------- 宠物状态 ----------------\n";
    cout << "名字：" << pet.name << "\n";
    cout << "回合数：" << pet.round
         << "    当前状态：" << stateDisplay(pet.state)
         << "    最近行为：" << stateDisplay(pet.lastBehavior) << "\n";
    cout << "饥饿：" << pet.hunger << "/100 " << makeBar(pet.hunger) << "\n";
    cout << "精力：" << pet.energy << "/100 " << makeBar(pet.energy) << "\n";
    cout << "情绪：" << pet.mood << "/100 " << makeBar(pet.mood) << "\n";
    cout << "行为选择模式：" << modeDisplay(mode) << "\n";
    cout << "状态触发阈值：精力 <= 25 -> 睡眠；饥饿 >= 65 -> 进食；情绪 <= 30 -> 玩耍\n";

    cout << "\n---------------- 最近行为记录 ----------------\n";
    if (history.empty()) {
        cout << "暂无行为记录。\n";
        return;
    }
    size_t showCount = history.size() < 10 ? history.size() : 10;
    size_t start = history.size() - showCount;
    if (start > 0) {
        cout << "（共有 " << history.size() << " 条记录，以下显示最近 "
             << showCount << " 条）\n";
    }
    for (size_t i = start; i < history.size(); ++i) {
        cout << history[i] << "\n";
    }
}

void PetSystem::showStats() const {
    cout << "\n---------------- 统计信息 ----------------\n";
    cout << "总回合数：" << pet.round << "\n";
    cout << "用户操作次数：喂食 " << pet.stats.feeds
         << "，玩耍 " << pet.stats.plays
         << "，休息 " << pet.stats.rests << "\n";
    cout << "自动行为回合数：" << pet.stats.autoTurns << "\n";
    cout << "各状态出现次数：\n";
    cout << "  空闲：" << pet.stats.stateCount[0]
         << "    进食：" << pet.stats.stateCount[1]
         << "    玩耍：" << pet.stats.stateCount[2]
         << "    睡眠：" << pet.stats.stateCount[3] << "\n";
    cout << "当前属性：饥饿 " << pet.hunger
         << "，精力 " << pet.energy
         << "，情绪 " << pet.mood << "\n";
}

void PetSystem::renamePet() {
    cout << "\n当前宠物名字：" << pet.name << "\n";
    cout << "请输入新名字（输入 0 取消）：";
    string line;
    if (!readLine(line)) return;
    line = trim(line);
    if (line == "0") {
        cout << "已取消修改。\n";
        return;
    }
    string error;
    if (!validPetName(line, error)) {
        cout << error << "\n";
        return;
    }
    pet.name = line;
    cout << "名字已修改为「" << pet.name << "」。\n";
    if (!savePet()) cout << "提示：保存失败。\n";
}

void PetSystem::toggleMode() {
    mode = (mode == SelectMode::Priority) ? SelectMode::Scoring : SelectMode::Priority;
    cout << "\n行为选择模式已切换为：" << modeDisplay(mode) << "\n";
    if (mode == SelectMode::Priority) {
        cout << "优先规则：睡眠 > 进食 > 玩耍 > 空闲。\n"
             << "触发阈值：精力 <= 25、饥饿 >= 65、情绪 <= 30。\n"
             << "同时满足多个条件时，严格按上述优先级选择。\n";
    } else {
        cout << "评分选择（拓展）：每回合计算四种行为的得分并取最高分，\n"
             << "得分相同则按 睡眠 > 进食 > 玩耍 > 空闲 的顺序选择。\n";
    }
    if (!savePet()) cout << "提示：保存失败。\n";
}

void PetSystem::readoptPet() {
    cout << "\n重新领养会清空当前宠物的属性、统计和行为记录，确认吗？(y/n)：";
    string answer;
    if (!readLine(answer)) return;
    answer = trim(answer);
    if (answer != "y" && answer != "Y") {
        cout << "已取消重新领养。\n";
        return;
    }
    if (!promptCreatePet()) {
        cout << "已取消重新领养。\n";
        return;
    }
    if (!savePet()) {
        cout << "提示：初始存档保存失败，请检查存档路径是否可写。\n";
    } else {
        cout << "新宠物已保存。\n";
    }
}

// -------------------- 主循环 --------------------

void PetSystem::run() {
    cout << "============================================================\n";
    cout << "                  虚 拟 宠 物 系 统\n";
    cout << "           有限状态机（FSM）与行为选择\n";
    cout << "============================================================\n";

    if (loadPet()) {
        cout << "已从存档文件 " << filePath << " 读取宠物「" << pet.name
             << "」，当前第 " << pet.round << " 回合。\n";
    } else if (loadError == "未找到存档文件") {
        cout << "未找到存档文件 " << filePath << "，请先创建一只宠物。\n";
        if (!promptCreatePet()) {
            cout << "未创建宠物，程序退出。\n";
            return;
        }
        if (!savePet()) {
            cout << "提示：初始存档保存失败，请检查当前目录是否可写。\n";
        }
    } else {
        cout << "存档读取失败：" << loadError << "\n";
        cout << "是否清空损坏的存档并重新创建宠物？(y/n)：";
        string answer;
        if (!readLine(answer)) return;
        answer = trim(answer);
        if (answer != "y" && answer != "Y") {
            cout << "程序退出。\n";
            return;
        }
        if (!promptCreatePet()) {
            cout << "未创建宠物，程序退出。\n";
            return;
        }
        if (!savePet()) {
            cout << "提示：初始存档保存失败，请检查当前目录是否可写。\n";
        }
    }

    while (true) {
        printMenu();
        cout << "请选择操作（0-9）：";

        string line;
        if (!readLine(line)) {
            savePet();
            cout << "\n输入结束，已保存并退出。\n";
            return;
        }
        line = trim(line);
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
        if (choice < 0 || choice > 9) {
            cout << "输入无效，请输入 0 到 9 之间的整数。\n";
            continue;
        }

        switch (choice) {
            case 1: feed(); break;
            case 2: play(); break;
            case 3: rest(); break;
            case 4: freeTurn(); break;
            case 5: showStatusAndHistory(); break;
            case 6: showStats(); break;
            case 7: renamePet(); break;
            case 8: toggleMode(); break;
            case 9: readoptPet(); break;
            case 0:
                if (!savePet()) {
                    cout << "保存失败，请检查当前目录是否可写。\n";
                } else {
                    cout << "已保存存档，再见！\n";
                }
                return;
        }
    }
}

// -------------------- 程序入口 --------------------

int main(int argc, char* argv[]) {
#ifdef _WIN32
    // 让 Windows 控制台按 UTF-8 显示中文
    SetConsoleOutputCP(65001);
    SetConsoleCP(65001);
#endif

    string savePath = "pet_save.txt";
    if (argc >= 2 && argv[1] != NULL && argv[1][0] != '\0') {
        savePath = argv[1];
    }

    PetSystem system(savePath);
    system.run();
    return 0;
}
