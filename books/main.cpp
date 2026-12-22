#include "../ui/console.hpp"
#include "model.hpp"

#include <iostream>
#include <sstream>

namespace {
using namespace std;

// 任意一个问题遇到 EOF，一律结束会话，不用残缺输入执行操作。
struct EndInput {};

string readLine(const string& prompt) {
    cout << prompt;
    string line;
    if (!readConsoleLine(line)) throw EndInput{};
    return trimBookField(line);
}

int readNumber(const string& prompt, int low, int high, int fallback = -1) {
    for (;;) {
        string line = readLine(prompt);
        if (line.empty() && fallback >= low) return fallback;
        istringstream input(line);
        int value;
        char extra;
        if ((input >> value) && !(input >> extra) && value >= low && value <= high)
            return value;
        cout << "请输入 " << low << " 至 " << high << " 之间的整数。\n";
    }
}

void loadExample(Library& lib) {
    lib.acquire("010", "数据结构", "严蔚敏", 3);
    lib.acquire("020", "计算机网络", "谢希仁", 2);
    lib.acquire("030", "算法导论", "Cormen 等");
    lib.acquire("040", "编译原理", "Aho 等");
    lib.acquire("050", "数据库系统概论", "王珊 等", 2);
    lib.acquire("060", "计算机组成原理", "唐朔飞");
    lib.acquire("070", "软件工程导论", "张海藩");
    lib.acquire("080", "计算机操作系统", "汤小丹 等");
    lib.acquire("090", "机器学习", "周志华", 2);
    lib.acquire("100", "数学之美", "吴军");
}

void showBook(const Book& book) {
    cout << book.id << " 《" << book.title << "》  作者：" << book.author
         << "  现存：" << book.available << "  总库存：" << book.total
         << "  未还：" << book.loans.size() << '\n';
    for (const Loan& loan : book.loans)
        cout << "    书证号：" << loan.card << "  应还日期：" << loan.due << '\n';
}

void showNode(const BPlusNode* node, int depth) {
    cout << string(depth * 4, ' ') << '#' << node->id << (node->leaf ? " [" : " <");
    for (size_t i = 0; i < node->keys.size(); ++i) {
        if (i > 0) cout << " | ";
        cout << node->keys[i];
    }
    cout << (node->leaf ? "]" : ">") << '\n';
    for (const auto& child : node->children) showNode(child.get(), depth + 1);
}

void showTree(const BPlusTree& tree) {
    if (!tree.path.empty()) {
        cout << "操作前的查找路径：";
        for (size_t i = 0; i < tree.path.size(); ++i)
            cout << (i ? " -> #" : "#") << tree.path[i];
        cout << '\n';
    }
    for (const auto& step : tree.trace) cout << "  " << step << '\n';
    cout << "\n" << tree.order << " 阶 B+ 树 | " << tree.size
         << " 种书 | <分隔键> [叶书号]，每缩进一级表示下一层\n";
    showNode(tree.root.get(), 0);
    const BPlusNode* leaf = tree.root.get();
    while (!leaf->leaf) leaf = leaf->children.front().get();
    cout << "叶链：";
    for (; leaf; leaf = leaf->next) cout << '#' << leaf->id << " -> ";
    cout << "空\n";
}

void operate(Library& lib, int choice) {
    if (choice == 6) {
        cout << "按书号升序（从最左叶沿叶链读取）：\n";
        if (lib.tree.size == 0) cout << "暂无图书。\n";
        for (const Book& book : lib.list()) showBook(book);
        return;
    }
    string id = readLine("书号：");
    if (id.empty()) throw invalid_argument("书号不能为空。");
    switch (choice) {
    case 1:
        if (const Book* book = lib.search(id)) showBook(*book);
        break;
    case 2: {
        string title, author;
        if (const Book* old = lib.search(id)) {
            cout << "增购《" << old->title << "》，保留原书名和作者。\n";
        } else {
            title = readLine("书名：");
            author = readLine("作者：");
        }
        int count = readNumber("入库数量（回车为 1）：", 1, numeric_limits<int>::max(), 1);
        showBook(lib.acquire(id, title, author, count));
        break;
    }
    case 3: {
        string card = readLine("书证号：");
        string due = readLine("应还日期（YYYY-MM-DD）：");
        showBook(lib.borrow(id, card, due));
        break;
    }
    case 4: {
        string card = readLine("书证号：");
        showBook(lib.returnBook(id, card));
        break;
    }
    case 5: {
        Book removed = lib.remove(id);
        cout << "已注销《" << removed.title << "》，共清除 " << removed.total << " 本。\n";
        break;
    }
    }
}
} // namespace

int main() {
    setupConsole();
    cout << "第 21 题 | 图书管理系统（数据仅在本次运行中保留）\n";
    try {
        int order = readNumber("阶数 M（至少 3，回车为 4）：", 3, numeric_limits<int>::max(), 4);
        Library lib(order);
        if (readNumber("0 空树  1 载入十种样例书（回车为 1）：", 0, 1, 1))
            loadExample(lib);
        lib.tree.path.clear();
        lib.tree.trace.clear();
        showTree(lib.tree);
        for (;;) {
            cout << "\n1 按号查找  2 采编入库  3 借出一本  4 归还一本\n"
                    "5 清除整种库存  6 升序书目与借阅登记  0 退出\n";
            int choice = readNumber("选择：", 0, 6);
            if (choice == 0) break;
            lib.tree.path.clear();
            lib.tree.trace.clear();
            try {
                operate(lib, choice);
            } catch (const logic_error& error) {
                cout << "操作未完成：" << error.what() << '\n';
            }
            showTree(lib.tree);
        }
    } catch (const EndInput&) {
        cout << "\n输入结束。\n";
    }
}
