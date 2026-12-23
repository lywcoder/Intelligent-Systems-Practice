#include "../ui/console.hpp"  // 统一处理 Windows 中文输入和输出
#include "model.hpp"          // 交通图、时刻表和最优路线查询

#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

using namespace traffic;
using std::cout;
using std::string;

namespace {

// 阅读顺序：先看文件末尾的 main，再看 executeMenuChoice 和 queryRoutes。
// 输入流结束时直接退出菜单，即使当前只输入了半条路线。
struct EndOfInput {};

// 全部按行读取。输错一项只取消本次操作，不留下多余字符干扰下一次选择。
string readAnswer(const string& prompt, const string& defaultValue = "") {
    // 1. 显示问题。方括号表示可直接回车接受的答案。
    cout << prompt;
    if (!defaultValue.empty()) cout << " [" << defaultValue << "]";
    cout << "：";
    // 2. 一次读完一行，保留城市间的空格或文件路径里的空格。
    string line;
    if (!readConsoleLine(line)) throw EndOfInput{};
    // 3. 去掉首尾空白。只按回车时采用提示中的默认值。
    const auto first = line.find_first_not_of(" \t\r");  // 首个有效字符的位置
    if (first == string::npos) {
        if (!defaultValue.empty()) return defaultValue;
        throw std::invalid_argument("输入不能为空");
    }
    const auto last = line.find_last_not_of(" \t\r");
    return line.substr(first, last - first + 1);  // 两端都包含，所以长度要加 1
}

// 新增路段和查询路线共用这两个选项。
Mode readTravelMode() {
    string choice = readAnswer("交通工具 (1 火车 / 2 飞机)", "1");
    if (choice == "1") return Mode::Train;
    if (choice == "2") return Mode::Plane;
    throw std::invalid_argument("交通工具只能选 1 或 2");
}

// 把程序内部使用的枚举转换成菜单上的中文名称。
const char* travelModeName(Mode mode) {
    return mode == Mode::Train ? "火车" : "飞机";
}

// 先列出所有城市（包括孤立城市），再按出发城市列出每一条路段。
void printTimetable(const Network& network) {
    cout << "\n城市：";
    // 先读邻接表的键。即使没有出边，城市也会出现。
    for (const auto& cityEntry : network.graph()) {
        cout << cityEntry.first << "  ";
    }
    cout << "\nID  工具  班次  起点 出发 -> 终点 到达  运行时间  票价\n";
    // 按起点分组，再把每条有向边打印成一行，跨夜到达要加上日期。
    for (const auto& cityEntry : network.graph()) {
        const auto& departingServices = cityEntry.second;
        for (const Edge& service : departingServices) {
            cout << service.id << "  " << travelModeName(service.mode) << "  " << service.number << "  "
                 << service.from << ' ' << clockText(service.depart) << " -> "
                 << service.to << ' ' << clockText(service.depart + service.duration())
                 << "  " << service.duration() << " 分钟  " << priceText(service.cents) << " 元\n";
        }
    }
}

// 从邻接表直接画出所有城市的出边。每条箭头代表一条有方向的路段。
void printNetwork(const Network& network) {
    cout << "\n交通网络 | 起点 --班次--> 终点，括号内为路段 ID\n";
    if (network.graph().empty()) cout << "暂无城市。\n";
    for (const auto& city : network.graph()) {
        cout << city.first << '\n';  // 先显示起点，孤立城市也能看见
        const auto& services = city.second;
        if (services.empty()) cout << "  （没有出发班次）\n";
        // 同一对城市之间允许多条边，逐条列出以便按 ID 删除。
        for (const Edge& service : services) {
            cout << "  |-- " << travelModeName(service.mode) << ' ' << service.number
                 << " --> " << service.to << " (" << service.id << ")\n";
        }
    }
}

// 按实际乘坐顺序显示每一段，区分首次候车、换乘和同一班车中途停靠。
void printRoute(const Route& route) {
    if (route.legs.empty()) cout << "起终点相同，无需乘车。\n";
    else {
        // 用回溯得到的乘坐顺序画路线，随后再列每一段的等待和票价。
        cout << "路线：" << route.legs.front().edge.from;
        for (const Leg& leg : route.legs) {
            cout << " --" << leg.edge.number << "--> " << leg.edge.to;
        }
        cout << '\n';
    }
    // 下标从 0 开始，乘客看到的段号从 1 开始。
    for (std::size_t index = 0; index < route.legs.size(); ++index) {
        const Leg& leg = route.legs[index];  // 本次实际乘坐的这一段
        const Edge& service = leg.edge;      // 时刻表上的固定班次

        // 第一段还没有上一班车。以后只有班次号改变才算换乘。
        string action = service.mode == Mode::Plane ? "首次候机" : "首次候车";
        if (index > 0) {
            action = leg.transfer ? "换乘等待" : "原班经停";
        }
        // 时间读实际行程，班次、城市和票价读时刻表。
        cout << "  " << index + 1 << ". " << action << ' ' << leg.wait << " 分钟 | "
             << travelModeName(service.mode) << ' ' << service.number << " (" << service.id << ")  "
             << service.from << ' ' << clockText(leg.departure) << " -> "
             << service.to << ' ' << clockText(leg.arrival) << " | 运行 " << service.duration()
             << " 分钟 | " << priceText(service.cents) << " 元\n";
    }
    // 从总耗时中扣除等待时间，就得到实际在车上或飞机上的时间。
    cout << "合计：" << clockText(route.start) << " 起，" << clockText(route.arrival)
         << " 到达，耗时 " << route.duration() << " 分钟（等待 " << route.wait
         << "，运行 " << route.duration() - route.wait << "），票价 "
         << priceText(route.cents) << " 元，中转 " << route.transfers << " 次。\n";
}

// 一次读入查询条件。对比多个方案时，起终点、交通工具和出发时刻保持不变。
void queryRoutes(const Network& network) {
    // 1. 这些条件在三个方案中不变，只有比较规则会变化。
    string from = readAnswer("起点", "北京");  // 查询起点
    string to = readAnswer("终点", "上海");    // 查询终点
    Mode mode = readTravelMode();            // 火车和飞机不能混搭
    string time = readAnswer("最早可出发时间 HH:MM", "07:00");
    string choice = readAnswer("方案 (1 最快 / 2 最便宜 / 3 最少中转 / 4 全部对比)", "4");
    if (choice.size() != 1 || choice[0] < '1' || choice[0] > '4')
        throw std::invalid_argument("方案应选 1 至 4");

    // 2. 把菜单选项、算法目标、中文标题放在同一行，避免三个数组错位。
    struct Plan {
        string option;   // 用户键入的编号
        Goal goal;       // 小根堆按哪个目标排序
        string title;    // 输出时显示的标题
    };
    const Plan plans[] = {
        {"1", Goal::Fastest, "最快到达"},
        {"2", Goal::Cheapest, "最便宜"},
        {"3", Goal::Transfers, "最少中转"}
    };

    // 3. 选 4 时执行三次独立搜索，其他选项只执行一次。
    for (const Plan& plan : plans) {
        if (choice != "4" && choice != plan.option) continue;
        Route route{};  // query 成功时把完整路线写入这个变量
        if (!network.query(from, to, mode, plan.goal, time, route)) {
            cout << from << " -> " << to << " 没有可达的" << travelModeName(mode) << "路线。\n";
            return;  // 三种决策的可达性相同
        }
        cout << "\n【" << plan.title << "】\n";
        printRoute(route);
    }
}

// Windows 文件接口用宽字符路径，避免中文文件名被当作系统默认编码。
#ifdef _WIN32
std::wstring nativeFilePath(const string& path) {
    // UTF-16 所需的字符数不会超过 UTF-8 字节数。先留足空间。
    int size = static_cast<int>(path.size());
    std::wstring wide(size, L'\0');
    // 转换后按实际写入的字符数缩短字符串。
    int length = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, path.data(), size, &wide[0], size);
    if (!length) throw std::invalid_argument("文件路径不是有效的 UTF-8");
    wide.resize(length);
    return wide;
}
#else
// 其他平台直接保留 UTF-8 文件名。
string nativeFilePath(const string& path) { return path; }
#endif

// 按主菜单选择执行一次操作。通过引用修改同一张图，下次查询立即生效。
void executeMenuChoice(Network& network, const string& choice) {
    // 1、2、9 只读取数据，3 到 6 修改内存里的交通图，7、8 读写文件。
    if (choice == "1") {
        queryRoutes(network);
    } else if (choice == "2") {
        printTimetable(network);
    } else if (choice == "9") {
        printNetwork(network);  // 每次用最新的时刻表重画
    } else if (choice == "3") {
        // 先建立空城市，之后才能给它添加路段。
        network.addCity(readAnswer("新增城市名"));
        cout << "已添加城市。\n";
    } else if (choice == "4") {
        // 城市删除前后的路段数量差，就是连带删除的路段数。
        const auto before = network.count();  // 删除前的路段总数
        network.removeCity(readAnswer("删除城市名（同时删除该城所有进出路段）"));
        cout << "已删除城市及 " << before - network.count() << " 条路段。\n";
    } else if (choice == "5") {
        Mode mode = readTravelMode();
        cout << "示例：G99 北京 上海 10:10 15:05 520.50\n";
        // 把整行当作输入流，键盘和文件使用同一套路段解析逻辑。
        std::istringstream row(readAnswer("班次号 起点 终点 出发 到达 票价 [可选 ID]"));
        string id = network.readEdge(mode, row);
        cout << "已添加路段，ID：" << id << "。\n";
    } else if (choice == "6") {
        // 路段 ID 唯一。按班次号删除可能误删同一趟车的其他站。
        network.remove(readAnswer("要删除的路段 ID（不是班次号）"));
        cout << "已删除该路段。\n";
    } else if (choice == "7") {
        // 默认读取菜单 8 导出的文件。只有整个文件合法时才替换当前时刻表。
        string path = readAnswer("导入文件（成功后替换现有数据）", "timetable.txt");
        // 转换文件名，让 Windows 也能打开含中文的 UTF-8 路径。
        std::ifstream input(nativeFilePath(path).c_str());
        if (!input) throw std::runtime_error("无法打开文件：" + path);
        network.load(input);
        cout << "已导入时刻表。\n";
    } else if (choice == "8") {
        string path = readAnswer("导出文件（同名文件会被覆盖）", "timetable.txt");
        // 先打开文件，成功后才把城市和路段写进去。
        std::ofstream output(nativeFilePath(path).c_str());
        if (!output) throw std::runtime_error("无法创建文件：" + path);
        network.save(output);
        output.close();  // 关闭时会写出缓冲区中剩余的内容，再检查是否成功
        if (!output) throw std::runtime_error("文件写入未完成：" + path);
        cout << "已导出到 " << path << "。\n";
    } else {
        throw std::invalid_argument("请输入菜单中的单个数字");
    }
}

}  // namespace

// 程序入口。创建一张交通图，让所有菜单操作共用它，直到用户退出。
int main() {
    setupConsole();  // 初始化中文输入输出，管道输入也能用
    Network network = Network::example();  // 直接加载内置时刻表，无需准备外部数据文件
    cout << "全国交通咨询模拟 | 每日重复的虚构时刻表\n"
         << "回车接受方括号内的默认值；修改仅在本次运行有效，请用 8 导出保存。\n";
    // 每轮重新读取城市数和路段数，立刻反映刚才的增删。
    while (true) {
        cout << "\n当前 " << network.graph().size() << " 座城市，" << network.count() << " 条路段\n"
             << "1 路线查询   2 城市和时刻表   3 增加城市   4 删除城市\n"
             << "5 增加路段   6 删除路段       7 导入文件   8 导出文件\n"
             << "9 交通网络图  0 退出\n";
        try {
            // 0 表示正常退出，其他选择交给对应的菜单操作。
            string choice = readAnswer("选择");
            if (choice == "0") break;
            executeMenuChoice(network, choice);
        } catch (const EndOfInput&) {
            // 读到输入末尾也要结束，避免循环打印菜单。
            cout << '\n';
            break;
        } catch (const std::exception& error) {
            // 输入格式或文件有误时，提示原因并返回主菜单。
            cout << "操作失败：" << error.what() << "。\n";
        }
    }
}
