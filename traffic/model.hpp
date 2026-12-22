#pragma once

#include <algorithm>
#include <functional>
#include <iomanip>
#include <limits>
#include <map>
#include <queue>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace traffic {

// 一次查询固定一种交通工具。查询目标决定优先队列先处理哪条路线。
enum class Mode { Train, Plane };
enum class Goal { Fastest, Cheapest, Transfers };
constexpr int day = 24 * 60;  // 一天 1440 分钟

// 把 HH:MM 转成从当天零点起算的分钟数，例如 07:30 对应 450。
inline int parseClock(const std::string& s) {
    if (s.size() != 5 || s[2] != ':' ||
        s.substr(0, 2).find_first_not_of("0123456789") != std::string::npos ||
        s.find_first_not_of("0123456789", 3) != std::string::npos)
        throw std::invalid_argument("时刻必须写成 HH:MM，例如 07:05");
    int hour = std::stoi(s.substr(0, 2)), minute = std::stoi(s.substr(3));
    if (hour >= 24 || minute >= 60)
        throw std::invalid_argument("时刻超出 00:00 至 23:59 的范围");
    return hour * 60 + minute;
}

// 实际行程可以跨天。整除得到经过的天数，取余得到当天的时刻。
inline std::string clockText(long long time) {
    std::ostringstream out;
    if (time / day == 1) out << "次日 ";
    if (time / day >= 2) out << "第" << time / day + 1 << "天 ";
    out << std::setfill('0') << std::setw(2) << time % day / 60
        << ':' << std::setw(2) << time % 60;
    return out.str();
}

// 直接把十进制字符串补齐到“分”，避免浮点数乘以 100 的舍入误差。
inline long long parsePrice(const std::string& price) {
    auto dot = price.find('.');
    std::string yuan = price.substr(0, dot);
    std::string fraction = dot == std::string::npos ? "" : price.substr(dot + 1);
    if (yuan.empty() || (dot != std::string::npos && fraction.empty()) ||
        fraction.size() > 2 || (yuan + fraction).find_first_not_of("0123456789") != std::string::npos)
        throw std::invalid_argument("票价应为非负金额，最多两位小数");
    fraction.resize(2, '0');  // 例如 12.5 元，拼接 "12" 和 "50" 得到 1250 分
    try {
        return std::stoll(yuan + fraction);
    } catch (const std::out_of_range&) {
        throw std::invalid_argument("票价过大");
    }
}

// 计算时用整数分，显示和写文件时还原成两位小数的元。
inline std::string priceText(long long cents) {
    std::ostringstream out;
    out << cents / 100 << '.' << std::setfill('0') << std::setw(2) << cents % 100;
    return out.str();
}

// 邻接表中的一条有向边，表示每天重复开行的一段车程或航程。
struct Edge {
    Mode mode;                // 火车或飞机
    std::string id, number;   // ID 唯一标识路段，同一班次号可以经过多段
    std::string from, to;     // 起点城市和终点城市
    int depart, arrive;       // 时刻表上的出发、到达时刻，范围为 0 到 1439
    long long cents;          // 本段票价，单位为分

    // 例如 23:00 到次日 01:00，加一天再取余得到 120 分钟。
    int duration() const { return (arrive - depart + day) % day; }
};

// 实际乘坐的一段。这里的出发、到达时间从第一天零点起算，能区分今天和明天。
struct Leg {
    Edge edge;
    long long departure, arrival, wait;  // 实际出发、实际到达、上车前等待的分钟数
    bool transfer;                      // 是否更换了班次
};

// 整条行程。总耗时包括第一次候车、途中等待和各段运行时间。
struct Route {
    long long start, arrival, cents, wait;
    int transfers;
    std::vector<Leg> legs;  // 按乘车顺序排列

    long long duration() const { return arrival - start; }
};

class Network {
    using Graph = std::map<std::string, std::vector<Edge>>;
    Graph adj;  // 城市 -> 从该城出发的全部路段，允许平行边
    std::map<std::string, std::string> origin;  // 记录 ID -> 起点
    std::size_t nextId = 1;

    // 文件用空白分隔字段，因此名称中不能再含空白。
    static void checkName(const std::string& s) {
        if (s.empty() || s.find_first_of(" \t\r\n\f\v") != std::string::npos)
            throw std::invalid_argument("城市、班次号、记录 ID 不能为空或含空白");
    }

    // 先确认城市存在，避免查询时意外创建新的城市。
    void requireCity(const std::string& city) const {
        if (!adj.count(city)) throw std::invalid_argument("没有城市：" + city);
    }

public:
    // 菜单可以查看时刻表和路段数量，修改统一走下面的增删函数。
    const Graph& graph() const { return adj; }
    std::size_t count() const { return origin.size(); }

    void addCity(const std::string& city) {
        checkName(city);
        if (adj.count(city)) throw std::invalid_argument("城市已存在：" + city);
        adj[city] = {};  // 新城市还没有出发的班次，邻接表为空
    }

    void removeCity(const std::string& city) {
        requireCity(city);
        // 遍历所有城市，同时清理进出该城的路段和对应 ID。
        for (auto& cityEdges : adj) {
            auto& edges = cityEdges.second;
            auto removed = std::remove_if(edges.begin(), edges.end(), [&](const Edge& e) {
                if (e.from != city && e.to != city) return false;
                origin.erase(e.id);
                return true;
            });
            // remove_if 把保留的边移到前面，erase 才真正缩短数组。
            edges.erase(removed, edges.end());
        }
        adj.erase(city);
    }

    // 添加单向路段。先检查两端城市和时刻，再写入起点的出边表。
    std::string add(Mode mode, const std::string& number,
                    const std::string& from, const std::string& to,
                    const std::string& depart, const std::string& arrive,
                    const std::string& price, std::string id = "") {
        requireCity(from);
        requireCity(to);
        if (from == to) throw std::invalid_argument("路段起终点不能相同");
        checkName(number);
        int d = parseClock(depart), a = parseClock(arrive);
        if (d == a) throw std::invalid_argument("单段起止时刻不能相同");
        long long cents = parsePrice(price);
        auto& edges = adj.at(from);
        // 相同起终点可以有多趟车，但同一班次同一时刻的路段不能重复录入。
        for (const auto& e : edges) {
            if (e.mode == mode && e.number == number && e.to == to && e.depart == d)
                throw std::invalid_argument("此班次的同一发车路段已存在");
        }
        // 未指定 ID 时按 s1、s2……编号，跳过已经被占用的编号。
        if (id.empty()) {
            do { id = "s" + std::to_string(nextId++); } while (origin.count(id));
        }
        checkName(id);
        if (origin.count(id)) throw std::invalid_argument("记录 ID 重复：" + id);
        edges.push_back({mode, id, number, from, to, d, a, cents});
        origin[id] = from;
        return id;
    }

    // 先按 ID 找到出发城市，再删除这一段，保留同一班次的其他路段。
    void remove(const std::string& id) {
        auto it = origin.find(id);
        if (it == origin.end()) throw std::invalid_argument("没有路段：" + id);
        auto& edges = adj.at(it->second);
        auto pos = std::find_if(edges.begin(), edges.end(),
                                [&](const Edge& e) { return e.id == id; });
        edges.erase(pos);
        origin.erase(it);
    }

    // 找到路线时把行程写入 result 并返回 true，不可达时返回 false。
    bool query(const std::string& from, const std::string& to, Mode mode,
               Goal goal, const std::string& time, Route& result) const;

    // 键盘录入和文件导入共用一套路段语法。
    std::string readEdge(Mode mode, std::istream& in) {
        std::string number, from, to, depart, arrive, price, id, extra;
        if (!(in >> number >> from >> to >> depart >> arrive >> price))
            throw std::invalid_argument("缺少字段：班次号 起点 终点 出发 到达 票价 [ID]");
        if (in >> id >> extra) throw std::invalid_argument("路段字段过多");
        return add(mode, number, from, to, depart, arrive, price, id);
    }

    void load(std::istream& in);
    void save(std::ostream& out) const;
    static Network example();
};

// Dijkstra 算法。每次从候选路线中取出最优的一条，再尝试向下一站延伸。
inline bool Network::query(const std::string& from, const std::string& to, Mode mode,
                           Goal goal, const std::string& time, Route& result) const {
    requireCity(from);
    requireCity(to);
    int start = parseClock(time);

    // 1. 到同一城市的两趟车要分开记录。晚到的那趟可能原车继续开往终点，
    //    如果只保留最早到达该城市的车，就可能漏掉零换乘路线。
    using State = std::pair<std::string, std::string>;  // 城市、上一班次
    // 用比合法票价上限多 1 的值代表“超限”。票价非负，超限后不可能降回来。
    using Cost = unsigned long long;
    constexpr Cost overLimit = Cost(std::numeric_limits<long long>::max()) + 1;
    // 每个状态只保存当前最优记录和它的来路，无须复制整条路径。
    struct Label {
        long long arrival;  // 到达当前城市的绝对分钟数
        Cost cents;         // 到这里为止花了多少钱
        int transfers;      // 到这里为止换了几次车
        State previous;     // 上一个状态，用于从终点倒推
        Leg leg;  // 从 previous 到达当前状态的最后一段
    };
    // 2. pair 先比较第一项，相等时比较第二项。因此同价或同换乘次数时选早到的。
    using Rank = std::pair<Cost, long long>;
    auto rank = [goal](const Label& label) -> Rank {
        Cost first = label.arrival;
        if (goal == Goal::Cheapest) first = label.cents;
        if (goal == Goal::Transfers) first = label.transfers;
        return {first, label.arrival};  // 主目标相同时优先早到
    };

    // 3. 小根堆存放待处理的路线。起点没有上一班车，初始花费和换乘次数均为 0。
    using Item = std::pair<Rank, State>;
    std::priority_queue<Item, std::vector<Item>, std::greater<Item>> pending;
    std::map<State, Label> best;
    State source{from, ""};
    best[source] = {start, 0, 0, {}, {}};
    pending.push({rank(best.at(source)), source});

    while (!pending.empty()) {
        // 先复制堆顶再弹出。旧记录可能仍在堆中，取出后与最新排名核对。
        Rank key = pending.top().first;
        State state = pending.top().second;
        pending.pop();
        const auto& current = best.at(state);
        if (key != rank(current)) continue;  // 后来找到更好的走法，此堆项已过期

        // 4. 第一次弹出有效的终点记录就得到了最优解。此时再还原整条路线。
        if (state.first == to) {
            if (current.cents == overLimit)
                throw std::overflow_error("最优行程的累计票价超过可表示范围");
            result = {start, current.arrival, static_cast<long long>(current.cents),
                      0, current.transfers, {}};
            // 从终点沿前驱走回起点，同时累加等待时间。同城查询会直接跳过循环。
            while (state != source) {
                const auto& step = best.at(state);
                result.legs.push_back(step.leg);
                result.wait += step.leg.wait;
                state = step.previous;
            }
            std::reverse(result.legs.begin(), result.legs.end());  // 恢复乘坐顺序
            return true;
        }

        // 5. 逐条检查当前城市的出边，计算能赶上的最近一班。
        for (const auto& e : adj.at(state.first)) {
            if (e.mode != mode) continue;  // 全程只乘一种交通工具
            // 恰好赶上时等待 0 分钟。若今天已经发车，就等到明天同一时刻。
            long long wait = (e.depart - current.arrival % day + day) % day;
            long long departure = current.arrival + wait;
            long long arrival = departure + e.duration();
            // 首次上车和同号经停都不算换乘。
            bool transfer = !state.second.empty() && state.second != e.number;
            // 两项之和至多为 unsigned long long 的最大值，不会回绕。
            Cost cost = std::min(overLimit, current.cents + Cost(e.cents));
            Label next{arrival, cost, current.transfers + transfer,
                       state, {e, departure, arrival, wait, transfer}};

            // 6. 松弛：第一次到达或找到了更优路线时，更新最优记录并加入堆。
            State dest{e.to, e.number};
            auto old = best.find(dest);
            if (old == best.end() || rank(next) < rank(old->second)) {
                best[dest] = next;
                pending.push({rank(next), dest});
            }
        }
    }
    return false;  // 已用尽所有候选路线，终点仍不可达
}

// 先读到临时图中，某一行出错时原来的时刻表仍然可用。
inline void Network::load(std::istream& in) {
    Network candidate;
    std::string line;
    int lineNo = 0;
    bool header = false;
    while (std::getline(in, line)) {
        ++lineNo;
        // 兼容 Windows 编辑器保存的 UTF-8 文件头。
        if (lineNo == 1 && line.compare(0, 3, "\xEF\xBB\xBF") == 0) line.erase(0, 3);
        std::istringstream row(line);
        std::string type, value, extra;
        if (!(row >> type)) continue;
        try {
            // 第一行是版本号，随后用 CITY 声明城市，用 TRAIN 或 PLANE 添加路段。
            if (!header) {
                if (type != "TRAFFIC" || !(row >> value) || value != "1" || row >> extra)
                    throw std::invalid_argument("首行应为 TRAFFIC 1");
                header = true;
            } else if (type == "CITY") {
                if (!(row >> value) || row >> extra)
                    throw std::invalid_argument("CITY 后只写一个城市名");
                candidate.addCity(value);
            } else if (type == "TRAIN" || type == "PLANE") {
                candidate.readEdge(type == "TRAIN" ? Mode::Train : Mode::Plane, row);
            } else {
                throw std::invalid_argument("未知的记录类型：" + type);
            }
        } catch (const std::invalid_argument& e) {
            throw std::invalid_argument("第 " + std::to_string(lineNo) + " 行：" + e.what());
        }
    }
    if (in.bad() || !in.eof()) throw std::runtime_error("无法读取时刻表");
    if (!header) throw std::invalid_argument("空文件，缺少 TRAFFIC 1");
    *this = std::move(candidate);  // 所有行都通过校验后，才替换原图
}

// 先写城市再写路段，保证下次导入路段时两端城市已经存在。
inline void Network::save(std::ostream& out) const {
    out << "TRAFFIC 1\n";
    for (const auto& city : adj) out << "CITY " << city.first << '\n';
    for (const auto& city : adj) {
        for (const auto& e : city.second) {
            out << (e.mode == Mode::Train ? "TRAIN " : "PLANE ")
                << e.number << ' ' << e.from << ' ' << e.to << ' '
                << clockText(e.depart) << ' ' << clockText(e.arrive) << ' '
                << priceText(e.cents) << ' ' << e.id << '\n';
        }
    }
    if (!out) throw std::runtime_error("写入时刻表失败");
}

// 内置一份教学数据，保证从任意工作目录启动都可以演示。
inline Network Network::example() {
    std::istringstream input(R"(TRAFFIC 1
CITY 北京
CITY 上海
CITY 天津
CITY 徐州
CITY 济南
CITY 南京
CITY 广州
CITY 武汉
TRAIN G11 北京 济南 07:10 08:40 190 s1
TRAIN G13 济南 上海 09:00 11:40 370 s2
TRAIN K21 北京 南京 21:00 06:00 110 s3
TRAIN K23 南京 上海 06:30 09:00 40 s4
TRAIN D31 北京 天津 08:00 08:40 50 s5
TRAIN D31 天津 徐州 08:50 11:45 180 s6
TRAIN D31 徐州 上海 12:00 14:20 160 s7
TRAIN G32 上海 南京 14:00 15:15 135 s8
TRAIN G32 南京 北京 15:30 19:40 425 s9
TRAIN G41 上海 武汉 12:30 17:00 310 s10
TRAIN G43 武汉 广州 17:30 21:50 360 s11
TRAIN G44 广州 北京 08:00 16:00 860 s12
PLANE CA101 北京 上海 08:00 10:10 990 s13
PLANE CZ201 北京 武汉 08:30 10:40 360 s14
PLANE MU203 武汉 上海 12:00 13:35 280 s15
PLANE CA102 上海 北京 18:10 20:35 780 s16
PLANE CZ305 上海 广州 15:30 18:00 730 s17
PLANE CZ306 广州 北京 20:00 23:10 850 s18
)");
    Network g;
    g.load(input);
    return g;
}

}  // namespace traffic
