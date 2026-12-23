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
constexpr int minutesPerDay = 24 * 60;  // 一天 1440 分钟

// 把 HH:MM 转成从当天零点起算的分钟数，例如 07:30 对应 450。
inline int parseClock(const std::string& text) {
    // 先检查长度和冒号，防止截取到不存在的位置。
    if (text.size() != 5 || text[2] != ':')
        throw std::invalid_argument("时刻必须写成 HH:MM，例如 07:05");
    // 小时和分钟各占两位，只接受数字。
    const std::string digits = text.substr(0, 2) + text.substr(3);
    if (digits.find_first_not_of("0123456789") != std::string::npos)
        throw std::invalid_argument("时刻必须写成 HH:MM，例如 07:05");

    // 分别读出小时和分钟，校验范围后统一换算为分钟。
    const int hour = std::stoi(text.substr(0, 2));
    const int minute = std::stoi(text.substr(3));
    if (hour >= 24 || minute >= 60)
        throw std::invalid_argument("时刻超出 00:00 至 23:59 的范围");
    return hour * 60 + minute;
}

// 实际行程可以跨天。整除得到经过的天数，取余得到当天的时刻。
inline std::string clockText(long long time) {
    std::ostringstream out;
    const auto elapsedDays = time / minutesPerDay;  // 已经走过几个完整的 24 小时
    if (elapsedDays == 1) out << "次日 ";
    if (elapsedDays >= 2) out << "第" << elapsedDays + 1 << "天 ";
    // 不足两位时补零，例如 8 点 5 分显示为 08:05。
    out << std::setfill('0') << std::setw(2) << time % minutesPerDay / 60
        << ':' << std::setw(2) << time % 60;
    return out.str();
}

// 直接把十进制字符串补齐到“分”，避免浮点数乘以 100 的舍入误差。
inline long long parsePrice(const std::string& price) {
    // 按小数点拆成整数部分和小数部分。没有小数点就按整元处理。
    const auto dot = price.find('.');  // 没有小数点时返回 string::npos
    std::string yuan = price.substr(0, dot);
    std::string fraction = dot == std::string::npos ? "" : price.substr(dot + 1);
    // 拒绝负数、空金额、小数点后没有数字或超过两位小数的输入。
    if (yuan.empty() || (dot != std::string::npos && fraction.empty()) ||
        fraction.size() > 2 || (yuan + fraction).find_first_not_of("0123456789") != std::string::npos)
        throw std::invalid_argument("票价应为非负金额，最多两位小数");
    fraction.resize(2, '0');  // 例如 12.5 元，拼接 "12" 和 "50" 得到 1250 分
    try {
        // 把拼好的数字串一次性读成整数分。
        return std::stoll(yuan + fraction);
    } catch (const std::out_of_range&) {
        throw std::invalid_argument("票价过大");
    }
}

// 计算时用整数分，显示和写文件时还原成两位小数的元。
inline std::string priceText(long long cents) {
    std::ostringstream out;
    // 整除得到元，余数是分。5 分要显示为 0.05 元。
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
    int duration() const { return (arrive - depart + minutesPerDay) % minutesPerDay; }
};

// 实际乘坐的一段。这里的出发、到达时间从第一天零点起算，能区分今天和明天。
struct Leg {
    Edge edge;  // 本段使用的时刻表记录，包含班次、起终点和票价
    long long departure, arrival, wait;  // 实际出发、实际到达、上车前等待的分钟数
    bool transfer;                      // 是否更换了班次
};

// 整条行程。总耗时包括第一次候车、途中等待和各段运行时间。
struct Route {
    long long start;     // 最早允许出发的时刻
    long long arrival;   // 抵达终点的实际时刻
    long long cents;     // 全程票价（分）
    long long wait;      // 全程等待（分钟），包括首次候车和同号经停
    int transfers;       // 班次号改变了几次
    std::vector<Leg> legs;  // 按乘车顺序排列

    // 用绝对时刻相减，跨夜也能得到完整耗时。
    long long duration() const { return arrival - start; }
};

class Network {
    using Graph = std::map<std::string, std::vector<Edge>>;
    Graph outgoing;  // 城市 -> 从该城出发的全部路段，允许平行边
    std::map<std::string, std::string> originById;  // 记录 ID -> 起点
    std::size_t nextId = 1;  // 自动生成路段编号 s1、s2……

    // 文件用空白分隔字段，因此名称中不能再含空白。
    static void checkName(const std::string& name) {
        if (name.empty() || name.find_first_of(" \t\r\n\f\v") != std::string::npos)
            throw std::invalid_argument("城市、班次号、记录 ID 不能为空或含空白");
    }

    // 先确认城市存在，避免查询时意外创建新的城市。
    void requireCity(const std::string& city) const {
        if (!outgoing.count(city)) throw std::invalid_argument("没有城市：" + city);
    }

public:
    // 菜单可以查看时刻表和路段数量，修改统一走下面的增删函数。
    const Graph& graph() const { return outgoing; }
    // 每条路段只有一个 ID，所以索引的大小就是路段总数。
    std::size_t count() const { return originById.size(); }

    // 新增孤立城市。名称合法且未被占用时才创建出边表。
    void addCity(const std::string& city) {
        checkName(city);
        if (outgoing.count(city)) throw std::invalid_argument("城市已存在：" + city);
        outgoing[city] = {};  // 新城市还没有出发的班次，邻接表为空
    }

    // 删除城市时也要删除所有相关路段，包括从别处开来的车。
    void removeCity(const std::string& city) {
        requireCity(city);
        // 逐个城市检查出边。留下的路段按原顺序放回，避免边遍历边删除。
        for (auto& cityEntry : outgoing) {
            std::vector<Edge> remaining;
            for (const Edge& service : cityEntry.second) {
                if (service.from == city || service.to == city) {
                    originById.erase(service.id);  // 同步清掉路段 ID
                } else {
                    remaining.push_back(service);
                }
            }
            cityEntry.second.swap(remaining);  // 用保留的路段替换原表
        }
        outgoing.erase(city);  // 所有进出边都处理完，再删除城市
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
        // 统一转换单位，单段旅程必须大于 0 且短于一天。
        const int departureTime = parseClock(depart);
        const int arrivalTime = parseClock(arrive);
        if (departureTime == arrivalTime) throw std::invalid_argument("单段起止时刻不能相同");
        const long long cents = parsePrice(price);  // 本段价格，单位为分
        auto& edges = outgoing.at(from);  // 引用起点的出边表，修改会保留
        // 相同起终点可以有多趟车，但同一班次同一时刻的路段不能重复录入。
        for (const Edge& service : edges) {
            if (service.mode == mode && service.number == number &&
                service.to == to && service.depart == departureTime)
                throw std::invalid_argument("此班次的同一发车路段已存在");
        }
        // 未指定 ID 时按 s1、s2……编号，跳过已经被占用的编号。
        if (id.empty()) {
            do { id = "s" + std::to_string(nextId++); } while (originById.count(id));
        }
        checkName(id);
        if (originById.count(id)) throw std::invalid_argument("记录 ID 重复：" + id);
        // 出边表供查询使用，ID 索引供按编号删除使用。
        edges.push_back({mode, id, number, from, to, departureTime, arrivalTime, cents});
        originById[id] = from;
        return id;
    }

    // 先按 ID 找到出发城市，再删除这一段，保留同一班次的其他路段。
    void remove(const std::string& id) {
        const auto origin = originById.find(id);
        if (origin == originById.end()) throw std::invalid_argument("没有路段：" + id);
        // 只搜索这个起点的出边。删除后迭代器失效，所以立即返回。
        auto& edges = outgoing.at(origin->second);
        for (auto position = edges.begin(); position != edges.end(); ++position) {
            if (position->id == id) {
                edges.erase(position);
                originById.erase(origin);
                return;
            }
        }
    }

    // 找到路线时把行程写入 result 并返回 true，不可达时返回 false。
    bool query(const std::string& from, const std::string& to, Mode mode,
               Goal goal, const std::string& time, Route& result) const;

    // 键盘录入和文件导入共用一套路段语法。
    std::string readEdge(Mode mode, std::istream& in) {
        std::string number, from, to, depart, arrive, price, id, extra;
        // 先读六个必填字段，再尝试读取可选的路段 ID。
        if (!(in >> number >> from >> to >> depart >> arrive >> price))
            throw std::invalid_argument("缺少字段：班次号 起点 终点 出发 到达 票价 [ID]");
        if (in >> id >> extra) throw std::invalid_argument("路段字段过多");
        // 最多七个字段。把合法输入交给 add 统一检查并存入图中。
        return add(mode, number, from, to, depart, arrive, price, id);
    }

    // 下面三项分别对应导入、导出和首次启动，实现在算法之后。
    void load(std::istream& in);
    void save(std::ostream& out) const;
    static Network example();
};

// -------------------- Dijkstra 用到的三种数据 --------------------
// ① 状态回答“人在哪里，刚才坐的哪趟车”。同城不同班次必须分开记录。
// 例如到乙后要坐 B，之前坐 A 的人要换车，之前坐 B 的人却不必换。
struct State {
    std::string city;         // 当前位置
    std::string lastService;  // 上一班次号，只有起点为空

    // map 需要稳定的键顺序。先按城市、再按班次排列，与票价高低无关。
    bool operator<(const State& other) const {
        if (city != other.city) return city < other.city;
        return lastService < other.lastService;
    }
};

// 非负票价用更宽的正数范围暂存。超过 long long 上限时保留一个标记，
// 避免加法溢出后把昂贵路线误认为最便宜。只有最终选中它才需要报错。
using Fare = unsigned long long;
constexpr Fare fareLimitExceeded = static_cast<Fare>(std::numeric_limits<long long>::max()) + 1;

// ② 一条记录回答“怎样到这里，花费多少”。每个状态只保留当前最好的一条。
struct RouteRecord {
    long long arrival;  // 从第一天零点起算的到达分钟数，跨天也能比较
    Fare totalFare;     // 从起点到此处的总票价，单位为分
    int transfers;      // 已更换班次的次数
    State previous;     // 前驱状态，回溯时用它寻找上一站
    Leg lastLeg;        // 从前驱到这里实际乘坐的那一段
};

// ③ 排名决定堆顶是谁。pair 先比第一项，再比第二项，两项都是越小越好。
using Rank = std::pair<Fare, long long>;

// 给定一条记录和本次查询目标，返回“主要代价、到达时刻”。
inline Rank routeRank(const RouteRecord& record, Goal goal) {
    // 最快比较绝对到达时刻。所有方案的起始时刻相同，早到就等于耗时短。
    Fare primaryCost = static_cast<Fare>(record.arrival);
    if (goal == Goal::Cheapest) primaryCost = record.totalFare;
    if (goal == Goal::Transfers) primaryCost = record.transfers;
    // 同价或同换乘次数时，选较早到达的走法。
    return {primaryCost, record.arrival};
}

// 堆中只存入队时的排名和状态。完整路线记录留在 best 中。
struct Candidate {
    Rank rank;    // 当时的排名，用它识别过期候选
    State state;  // 这条候选路线到达的城市和班次

    // 配合 std::greater 组成小根堆。排名相同就按状态顺序取出。
    bool operator>(const Candidate& other) const {
        if (rank != other.rank) return rank > other.rank;
        return other.state < state;
    }
};

// 试乘一条出边，算出到达下一站的记录。这里只做计算，是否采用由松弛决定。
inline RouteRecord takeService(const State& currentState, const RouteRecord& current,
                               const Edge& service) {
    // 1. 时刻表每天重复。只在算等待时取余，不能丢掉已经过去的天数。
    const int minuteOfDay = static_cast<int>(current.arrival % minutesPerDay);
    int waitMinutes = service.depart - minuteOfDay;
    if (waitMinutes < 0) waitMinutes += minutesPerDay;  // 错过今天，改坐明天
    // 恰好赶上则等待为 0。例如 08:40 到站，09:00 发车，等待 20 分钟。
    const long long departure = current.arrival + waitMinutes;
    const long long arrival = departure + service.duration();

    // 2. 第一次上车不算换乘。连续乘 D31 的三段也只算同一班车。
    const bool changesService = !currentState.lastService.empty()
                             && currentState.lastService != service.number;
    int transferCount = current.transfers;
    if (changesService) ++transferCount;

    // 3. 累计票价。两个加数之和最多等于 unsigned long long 的上限。
    Fare totalFare = current.totalFare + static_cast<Fare>(service.cents);
    if (totalFare > fareLimitExceeded) totalFare = fareLimitExceeded;

    // 4. 记下“从哪个状态来、坐的哪一段”，以后能沿这条线索倒推。
    Leg actualLeg{service, departure, arrival, waitMinutes, changesService};
    return {arrival, totalFare, transferCount, currentState, actualLeg};
}

// 已经确定终点后，沿前驱还原行程。best 只读，倒退的是局部变量 state。
inline Route buildRoute(const std::map<State, RouteRecord>& best, State state, int startTime) {
    // 1. 终点记录里已经有总价、到达时刻和换乘次数。
    const RouteRecord& destination = best.at(state);
    if (destination.totalFare == fareLimitExceeded) {
        throw std::overflow_error("最优行程的累计票价超过可表示范围");
    }
    Route route{};
    route.start = startTime;
    route.arrival = destination.arrival;
    route.cents = static_cast<long long>(destination.totalFare);
    route.transfers = destination.transfers;

    // 2. 起点没有上一班次。同城查询直接跳过，行程为空、等待为 0。
    while (!state.lastService.empty()) {
        const RouteRecord& step = best.at(state);
        route.legs.push_back(step.lastLeg);  // 先拿到最后一段
        route.wait += step.lastLeg.wait;     // 累加候车、经停和换乘等待
        state = step.previous;               // 退回上一站
    }

    // 3. 倒推得到 G13、G11，翻转才是乘客真正的上车顺序 G11、G13。
    std::reverse(route.legs.begin(), route.legs.end());
    return route;
}

// -------------------- 核心算法：先读这个循环，再读上面的辅助函数 --------------------
// 在指定交通工具下，从 from 出发到 to，按 goal 寻找最优路线。
// time 是能出发的最早时刻。成功时写入 result，不可达时返回 false。
inline bool Network::query(const std::string& from, const std::string& to, Mode mode,
                           Goal goal, const std::string& time, Route& result) const {
    // 第 1 步：初始化。先确认城市存在，再把起点放进小根堆。
    requireCity(from);
    requireCity(to);
    const int startTime = parseClock(time);
    const State source{from, ""};  // 尚未上车，上一班次为空
    std::map<State, RouteRecord> best;  // 查不到的状态相当于距离为无穷大
    std::priority_queue<Candidate, std::vector<Candidate>, std::greater<Candidate>> pending;
    best[source] = {startTime, 0, 0, {}, {}};  // 已花 0 分，换乘 0 次，没有前驱
    pending.push({routeRank(best.at(source), goal), source});

    while (!pending.empty()) {
        // 第 2 步：从所有候选中取出累计代价最小的状态。先复制再弹出。
        const Candidate candidate = pending.top();
        pending.pop();
        const State& currentState = candidate.state;
        const RouteRecord& current = best.at(currentState);

        // 改进路线时会重新入堆，旧条目还在。遇到旧排名就跳过。
        if (candidate.rank != routeRank(current, goal)) continue;

        // 第 3 步：有效的终点出堆才能停。第一次发现终点时仍可能有捷径。
        // 例如直飞上海 990 元先入堆，之后经武汉只花 360 + 280 = 640 元。
        if (currentState.city == to) {
            result = buildRoute(best, currentState, startTime);
            return true;
        }

        // 第 4 步：遍历当前城市的出边，只考虑本次选择的交通工具。
        for (const Edge& service : outgoing.at(currentState.city)) {
            if (service.mode != mode) continue;
            const State nextState{service.to, service.number};
            const RouteRecord next = takeService(currentState, current, service);
            const Rank newRank = routeRank(next, goal);

            // 第 5 步：松弛。若首次到达，或新走法严格更优，才替换记录。
            // 两边都指向同一个 nextState 才能比较。排名相等时保留原来的前驱。
            const auto old = best.find(nextState);
            if (old == best.end() || newRank < routeRank(old->second, goal)) {
                best[nextState] = next;              // 连同前驱和乘车段一起更新
                pending.push({newRank, nextState});  // 以后从这里继续搜索
            }
        }
    }
    // 第 6 步：堆空了也没取到终点，说明没有符合条件的路线。
    return false;
}

// 先读到临时图中，某一行出错时原来的时刻表仍然可用。
inline void Network::load(std::istream& in) {
    Network candidate;     // 暂存新图，失败时不影响原图
    std::string line;      // 每次读取一整行
    int lineNo = 0;        // 用于提示哪行写错了
    bool header = false;   // 是否读过版本声明 TRAFFIC 1
    while (std::getline(in, line)) {
        ++lineNo;
        // 兼容 Windows 编辑器保存的 UTF-8 文件头。
        if (lineNo == 1 && line.compare(0, 3, "\xEF\xBB\xBF") == 0) line.erase(0, 3);
        std::istringstream row(line);
        std::string type, value, extra;  // 记录类型、版本或城市名、多余字段
        if (!(row >> type)) continue;  // 略过空行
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
                // 把剩余字段按键盘录入时的相同顺序解析。
                candidate.readEdge(type == "TRAIN" ? Mode::Train : Mode::Plane, row);
            } else {
                throw std::invalid_argument("未知的记录类型：" + type);
            }
        } catch (const std::invalid_argument& error) {
            throw std::invalid_argument("第 " + std::to_string(lineNo) + " 行：" + error.what());
        }
    }
    // 区分正常读到末尾和磁盘读取失败。
    if (in.bad() || !in.eof()) throw std::runtime_error("无法读取时刻表");
    if (!header) throw std::invalid_argument("空文件，缺少 TRAFFIC 1");
    *this = std::move(candidate);  // 所有行都通过校验后，才替换原图
}

// 先写城市再写路段，保证下次导入路段时两端城市已经存在。
inline void Network::save(std::ostream& out) const {
    out << "TRAFFIC 1\n";
    for (const auto& city : outgoing) out << "CITY " << city.first << '\n';
    // 固定时刻表只写钟面时间，次日标记在查询时再计算。
    for (const auto& city : outgoing) {
        for (const Edge& service : city.second) {
            out << (service.mode == Mode::Train ? "TRAIN " : "PLANE ")
                << service.number << ' ' << service.from << ' ' << service.to << ' '
                << clockText(service.depart) << ' ' << clockText(service.arrive) << ' '
                << priceText(service.cents) << ' ' << service.id << '\n';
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
    // 内置文本也走导入流程，保证两种数据来源遵循相同的规则。
    Network network;
    network.load(input);
    return network;
}

}  // namespace traffic
