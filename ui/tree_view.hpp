#pragma once
#include "console.hpp"  // Windows 中文终端与窗口信息
#include <algorithm>
#include <cstdlib>
#include <string>
#include <vector>
#ifndef _WIN32
#include <sys/ioctl.h>
#include <unistd.h>
#endif

// 终端画树的三个步骤：量出子树宽度，确定每个节点的中心列，最后逐层输出。
// 这里只保存显示所需的文字和位置，不修改堆或红黑树中的指针。
namespace tree_view {

enum class Style { Plain, HeapRoot, Red, Black };

// 所有标签使用单列字符。英文长词的完整拼写和中文释义由词典显示在图下。
struct Box {
    std::string label;           // 框中的键，红黑树另带 R 或 B
    Style style;                 // 颜色只辅助阅读，重定向时仍能从文字判断
    std::string title;           // 二项堆各棵树的阶数，普通节点留空
    std::vector<Box> children;   // 从左到右的孩子，顺序与原树一致
    int side = 0;                // 独生孩子在左侧取 -1，在右侧取 1，堆中取 0
    int width = 0;               // 整棵子树需要的列数
    int center = 0;              // 当前框中心相对本子树左边界的列号
    int offset = 0;              // 这棵子树相对父树左边界的偏移量

    Box(const std::string& text, Style color = Style::Plain) : label(text), style(color) {}

    // 框宽固定为奇数，连线总能接到正中间。左右各留边框和空白。
    int radius() const { return static_cast<int>(label.size()) / 2 + 2; }
};

// 读取本次绘图可用的终端列数。输出到文件时按 96 列排版，不输出颜色控制码。
struct Terminal {
    int columns = 96;
    bool color = false;
#ifdef _WIN32
    HANDLE output = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD savedMode = 0;
#endif

    Terminal() {
#ifdef _WIN32
        CONSOLE_SCREEN_BUFFER_INFO info{};
        if (GetConsoleScreenBufferInfo(output, &info)) {
            columns = info.srWindow.Right - info.srWindow.Left + 1;
        }
        // 只有真实终端才开启颜色。旧终端不支持时仍可显示普通文本树。
        if (!std::getenv("NO_COLOR") && GetConsoleMode(output, &savedMode)) {
            color = SetConsoleMode(output, savedMode | ENABLE_VIRTUAL_TERMINAL_PROCESSING) != 0;
        }
#else
        winsize info{};
        if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &info) == 0 && info.ws_col) columns = info.ws_col;
        color = isatty(STDOUT_FILENO) && !std::getenv("NO_COLOR");
#endif
        // 最右边留一列，避免恰好写满窗口时自动换行。
        columns = std::max(20, columns - 1);
    }

#ifdef _WIN32
    // 在恢复终端模式前写完缓冲区内的彩色文字。
    ~Terminal() {
        if (color) {
            std::cout.flush();
            SetConsoleMode(output, savedMode);
        }
    }
#endif
};

// 第一步，从叶子向根计算占宽。兄弟之间留三列，父亲放在首尾孩子的中间。
inline void measure(Box& node) {
    const int radius = node.radius();
    if (node.children.empty()) {
        node.center = radius;
        node.width = 2 * radius + 1;
        return;
    }

    int used = 0;  // 已经排好的孩子占了多少列
    for (Box& child : node.children) {
        measure(child);
        if (used) used += 3;
        child.offset = used;
        used += child.width;
    }

    const Box& first = node.children.front();
    const Box& last = node.children.back();
    node.center = (first.center + last.offset + last.center) / 2;
    // 红黑树只有一个孩子时，把父亲向相反方向移开，仍能看出孩子在哪边。
    if (node.children.size() == 1) node.center -= first.side * 4;

    // 父框可能比孩子更宽。左侧不足就把所有孩子一起右移，右侧不足就扩宽。
    const int padding = std::max(0, radius - node.center);
    for (Box& child : node.children) child.offset += padding;
    node.center += padding;
    node.width = std::max(used + padding, node.center + radius + 1);
}

// 第二步，按深度把节点放进对应行。每行的中心列从左到右递增。
struct Position {
    const Box* box;  // 只读访问标签和孩子
    int column;      // 在整幅图中的中心列
};
using Row = std::vector<Position>;

inline void place(const Box& node, int left, int depth, std::vector<Row>& rows) {
    if (depth == static_cast<int>(rows.size())) rows.emplace_back();
    rows[depth].push_back({&node, left + node.center});
    for (const Box& child : node.children) {
        place(child, left + child.offset, depth + 1, rows);
    }
}

// 在 word 两侧补空格，使它的中心与框的中线对齐。
inline std::string centered(const std::string& word, int width) {
    const int spaces = width - static_cast<int>(word.size());
    return std::string(spaces / 2, ' ') + word + std::string(spaces - spaces / 2, ' ');
}

// 根据节点角色选择底色。红黑树还会保留文字标记，黑白终端也能区分。
inline const char* background(Style style) {
    if (style == Style::HeapRoot) return "\033[97;44m";
    if (style == Style::Red) return "\033[97;41m";
    if (style == Style::Black) return "\033[97;40m";
    return "";
}

// 第三步，分别画圆角框的上沿、文字和下沿。框的连接点预留在正中。
inline void printBoxes(const Row& row, bool isRoot, bool color) {
    for (int line = 0; line < 3; ++line) {
        int cursor = 0;  // 屏幕列号，不能对 UTF-8 线条按字节计数
        for (const Position& pos : row) {
            const Box& node = *pos.box;
            const int radius = node.radius();
            std::cout << std::string(pos.column - radius - cursor, ' ');
            if (line == 1) {
                std::cout << "│";
                if (color) std::cout << background(node.style);
                std::cout << centered(node.label, 2 * radius - 1);
                if (color && node.style != Style::Plain) std::cout << "\033[0m";
                std::cout << "│";
            } else {
                const bool top = line == 0;
                std::cout << (top ? "╭" : "╰");
                for (int x = 1 - radius; x < radius; ++x) {
                    if (x == 0 && top && !isRoot) std::cout << "┴";
                    else if (x == 0 && !top && !node.children.empty()) std::cout << "┬";
                    else std::cout << "─";
                }
                std::cout << (top ? "╮" : "╯");
            }
            cursor = pos.column + radius + 1;
        }
        std::cout << '\n';
    }
}

// 一行横线把上层父框接到下层所有孩子。每列只需判断上下是否有连接。
inline void printBranches(const Row& row) {
    int cursor = 0;
    for (const Position& pos : row) {
        const Box& parent = *pos.box;
        if (parent.children.empty()) continue;
        const int left = pos.column - parent.center;
        std::vector<int> childColumns;
        for (const Box& child : parent.children) {
            childColumns.push_back(left + child.offset + child.center);
        }

        const int start = std::min(pos.column, childColumns.front());
        const int end = std::max(pos.column, childColumns.back());
        std::cout << std::string(start - cursor, ' ');
        for (int x = start; x <= end; ++x) {
            const bool up = x == pos.column;
            const bool down = std::binary_search(childColumns.begin(), childColumns.end(), x);
            if (start == end) std::cout << "│";             // 父子在同一列
            else if (x == start) std::cout << (up ? "└" : "┌");
            else if (x == end) std::cout << (up ? "┘" : "┐");
            else if (up) std::cout << (down ? "┼" : "┴");
            else std::cout << (down ? "┬" : "─");
        }
        cursor = end + 1;
    }
    std::cout << '\n';
}

// 画一组并排的树。二项堆先把 B0、B1 等阶数对齐到各自树根上方。
inline void drawGroup(const std::vector<Row>& rows, bool color) {
    if (!rows.front().front().box->title.empty()) {
        int cursor = 0;
        for (const Position& root : rows.front()) {
            const std::string& title = root.box->title;
            const int start = root.column - static_cast<int>(title.size()) / 2;
            std::cout << std::string(start - cursor, ' ') << title;
            cursor = start + static_cast<int>(title.size());
        }
        std::cout << '\n';
    }
    for (std::size_t level = 0; level < rows.size(); ++level) {
        printBoxes(rows[level], level == 0, color);
        if (level + 1 < rows.size()) printBranches(rows[level]);
    }
}

// 一棵树超过屏宽时，先画父子关系，再逐棵展开有后代的子树。
// 重复出现的键是上下两幅图的连接点，原树没有增加或删除节点。
inline void drawWide(const Box& root, const Terminal& terminal) {
    std::cout << "树较宽，先看直接孩子，再按根键展开子树。\n";
    Box overview(root.label, root.style);
    overview.title = root.title;
    for (const Box& child : root.children) {
        Box item(child.label, child.style);
        item.side = child.side;
        overview.children.push_back(item);
        measure(overview);
        // 同一层的孩子也放不下时，分组重复显示父亲。
        if (overview.width > terminal.columns && overview.children.size() > 1) {
            overview.children.pop_back();
            measure(overview);
            std::vector<Row> rows;
            place(overview, 0, 0, rows);
            drawGroup(rows, terminal.color);
            overview.children = {item};
        }
    }
    measure(overview);
    std::vector<Row> rows;
    place(overview, 0, 0, rows);
    drawGroup(rows, terminal.color);
    for (const Box& child : root.children) {
        if (child.children.empty()) continue;
        std::cout << "展开 " << child.label << '\n';
        if (child.width > terminal.columns) drawWide(child, terminal);
        else {
            rows.clear();
            place(child, 0, 0, rows);
            drawGroup(rows, terminal.color);
        }
    }
}

// 对外入口。宽度允许时将多棵树并排显示，空间不足则从下一组继续。
inline void print(std::vector<Box>& forest) {
    if (forest.empty()) return;
    Terminal terminal;
    std::vector<Row> rows;
    int used = 0;
    for (Box& root : forest) {
        measure(root);
        if (used && used + 6 + root.width > terminal.columns) {
            drawGroup(rows, terminal.color);
            rows.clear();
            used = 0;
        }
        if (root.width > terminal.columns) {
            drawWide(root, terminal);
            continue;
        }
        if (used) used += 6;  // 两棵独立的树之间留出更宽的间隔
        place(root, used, 0, rows);
        used += root.width;
    }
    if (used) drawGroup(rows, terminal.color);
}

}  // namespace tree_view
