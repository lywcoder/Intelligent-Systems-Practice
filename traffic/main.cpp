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

// 输入流结束时直接退出菜单，即使当前只输入了半条路线。
struct EndOfInput {};

// 全部按行读取。输错一项只取消本次操作，不留下多余字符干扰下一次选择。
string ask(const string& prompt, const string& fallback = "") {
    cout << prompt;
    if (!fallback.empty()) cout << " [" << fallback << "]";
    cout << "：";
    string line;
    if (!readConsoleLine(line)) throw EndOfInput{};
    // 去掉首尾空白。只按回车时采用提示中的默认值。
    auto first = line.find_first_not_of(" \t\r");
    if (first == string::npos) {
        if (!fallback.empty()) return fallback;
        throw std::invalid_argument("输入不能为空");
    }
    return line.substr(first, line.find_last_not_of(" \t\r") - first + 1);
}

// 新增路段和查询路线共用这两个选项。
Mode chooseMode() {
    string choice = ask("交通工具 (1 火车 / 2 飞机)", "1");
    if (choice == "1") return Mode::Train;
    if (choice == "2") return Mode::Plane;
    throw std::invalid_argument("交通工具只能选 1 或 2");
}

// 把程序内部使用的枚举转换成菜单上的中文名称。
const char* modeName(Mode mode) {
    return mode == Mode::Train ? "火车" : "飞机";
}

// 先列出所有城市（包括孤立城市），再按出发城市列出每一条路段。
void listTimetable(const Network& g) {
    cout << "\n城市：";
    for (const auto& city : g.graph()) cout << city.first << "  ";
    cout << "\nID  工具  班次  起点 出发 -> 终点 到达  运行时间  票价\n";
    for (const auto& city : g.graph()) {
        // city.first 是城市名，city.second 是该城所有出发班次的列表。
        for (const auto& e : city.second) {
            cout << e.id << "  " << modeName(e.mode) << "  " << e.number << "  "
                 << e.from << ' ' << clockText(e.depart) << " -> "
                 << e.to << ' ' << clockText(e.depart + e.duration())
                 << "  " << e.duration() << " 分钟  " << priceText(e.cents) << " 元\n";
        }
    }
}

// 按实际乘坐顺序显示每一段，区分首次候车、换乘和同一班车中途停靠。
void showRoute(const Route& route) {
    if (route.legs.empty()) cout << "起终点相同，无需乘车。\n";
    for (std::size_t i = 0; i < route.legs.size(); ++i) {
        const auto& leg = route.legs[i];
        const auto& e = leg.edge;
        const char* action = i == 0 ? "首次候车" : (leg.transfer ? "换乘等待" : "原班经停");
        cout << "  " << i + 1 << ". " << action << ' ' << leg.wait << " 分钟 | "
             << modeName(e.mode) << ' ' << e.number << " (" << e.id << ")  "
             << e.from << ' ' << clockText(leg.departure) << " -> "
             << e.to << ' ' << clockText(leg.arrival) << " | 运行 " << e.duration()
             << " 分钟 | " << priceText(e.cents) << " 元\n";
    }
    // 从总耗时中扣除等待时间，就得到实际在车上或飞机上的时间。
    cout << "合计：" << clockText(route.start) << " 起，" << clockText(route.arrival)
         << " 到达，耗时 " << route.duration() << " 分钟（等待 " << route.wait
         << "，运行 " << route.duration() - route.wait << "），票价 "
         << priceText(route.cents) << " 元，中转 " << route.transfers << " 次。\n";
}

// 一次读入查询条件。对比多个方案时，起终点、交通工具和出发时刻保持不变。
void consult(const Network& g) {
    string from = ask("起点", "北京");
    string to = ask("终点", "上海");
    Mode mode = chooseMode();
    string time = ask("最早可出发时间 HH:MM", "07:00");
    string choice = ask("方案 (1 最快 / 2 最便宜 / 3 最少中转 / 4 全部对比)", "4");
    if (choice.size() != 1 || choice[0] < '1' || choice[0] > '4')
        throw std::invalid_argument("方案应选 1 至 4");

    // 菜单 1、2、3 分别对应数组下标 0、1、2。选择 4 时依次计算三个目标。
    const Goal goals[] = {Goal::Fastest, Goal::Cheapest, Goal::Transfers};
    const char* names[] = {"最快到达", "最便宜", "最少中转"};
    for (int i = 0; i < 3; ++i) {
        if (choice != "4" && choice[0] != '1' + i) continue;
        Route route;
        if (!g.query(from, to, mode, goals[i], time, route)) {
            cout << from << " -> " << to << " 没有可达的" << modeName(mode) << "路线。\n";
            return;  // 三种决策的可达性相同
        }
        cout << "\n【" << names[i] << "】\n";
        showRoute(route);
    }
}

// Windows 文件接口用宽字符路径，避免中文文件名被当作系统默认编码。
#ifdef _WIN32
std::wstring filePath(const string& path) {
    int size = static_cast<int>(path.size());
    std::wstring wide(size, L'\0');
    int length = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, path.data(), size, &wide[0], size);
    if (!length) throw std::invalid_argument("文件路径不是有效的 UTF-8");
    wide.resize(length);
    return wide;
}
#else
string filePath(const string& path) { return path; }
#endif

// 按主菜单选择执行一次操作。通过引用修改同一张图，下次查询立即生效。
void execute(Network& g, const string& choice) {
    if (choice == "1") {
        consult(g);
    } else if (choice == "2") {
        listTimetable(g);
    } else if (choice == "3") {
        g.addCity(ask("新增城市名"));
        cout << "已添加城市。\n";
    } else if (choice == "4") {
        // 城市删除前后的路段数量差，就是连带删除的路段数。
        auto before = g.count();
        g.removeCity(ask("删除城市名（同时删除该城所有进出路段）"));
        cout << "已删除城市及 " << before - g.count() << " 条路段。\n";
    } else if (choice == "5") {
        Mode mode = chooseMode();
        cout << "示例：G99 北京 上海 10:10 15:05 520.50\n";
        // 把整行当作输入流，键盘和文件使用同一套路段解析逻辑。
        std::istringstream row(ask("班次号 起点 终点 出发 到达 票价 [可选 ID]"));
        string id = g.readEdge(mode, row);
        cout << "已添加路段，ID：" << id << "。\n";
    } else if (choice == "6") {
        g.remove(ask("要删除的路段 ID（不是班次号）"));
        cout << "已删除该路段。\n";
    } else if (choice == "7") {
        // 默认读取菜单 8 导出的文件。只有整个文件合法时才替换当前时刻表。
        string path = ask("导入文件（成功后替换现有数据）", "timetable.txt");
        std::ifstream input(filePath(path).c_str());
        if (!input) throw std::runtime_error("无法打开文件：" + path);
        g.load(input);
        cout << "已导入时刻表。\n";
    } else if (choice == "8") {
        string path = ask("导出文件（同名文件会被覆盖）", "timetable.txt");
        std::ofstream output(filePath(path).c_str());
        if (!output) throw std::runtime_error("无法创建文件：" + path);
        g.save(output);
        output.close();  // 关闭时会写出缓冲区中剩余的内容，再检查是否成功
        if (!output) throw std::runtime_error("文件写入未完成：" + path);
        cout << "已导出到 " << path << "。\n";
    } else {
        throw std::invalid_argument("请输入菜单中的单个数字");
    }
}

}  // namespace

int main() {
    setupConsole();
    Network g = Network::example();  // 直接加载内置时刻表，无需准备外部数据文件
    cout << "全国交通咨询模拟 | 每日重复的虚构时刻表\n"
         << "回车接受方括号内的默认值；修改仅在本次运行有效，请用 8 导出保存。\n";
    while (true) {
        cout << "\n当前 " << g.graph().size() << " 座城市，" << g.count() << " 条路段\n"
             << "1 路线查询   2 城市和时刻表   3 增加城市   4 删除城市\n"
             << "5 增加路段   6 删除路段       7 导入文件   8 导出文件\n"
             << "0 退出\n";
        try {
            string choice = ask("选择");
            if (choice == "0") break;
            execute(g, choice);
        } catch (const EndOfInput&) {
            cout << '\n';
            break;
        } catch (const std::exception& e) {
            // 输入格式或文件有误时，提示原因并返回主菜单。
            cout << "操作失败：" << e.what() << "。\n";
        }
    }
}
