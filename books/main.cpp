#include "../ui/console.hpp"  // 课程共用的中文控制台输入输出。
#include "model.hpp"          // 图书馆和 B+ 树
#include <iostream>
#include <limits>
#include <sstream>

using namespace std;

// 读到文件末尾时直接结束整个会话，避免把半条输入当成一次完整操作。
struct EndInput {};

// 显示提示 prompt，读一整行并去掉首尾空白。书名中的空格会保留。
string readLine(const string& prompt) {
    cout << prompt;
    string line;  // 用户刚输入的原文
    if (!readConsoleLine(line)) throw EndInput{};
    return trimBookField(line);
}

// 显示 prompt，读取 [low, high] 内的整数。默认值 fallback 为 -1 时必须填写。
int readNumber(const string& prompt, int low, int high, int fallback = -1) {
    while (true) {
        string line = readLine(prompt);  // 先读整行，输错后可以重新输入。
        if (line.empty() && fallback >= low && fallback <= high) return fallback;
        istringstream input(line);  // 从本行提取整数
        int value;                  // 读到的数值
        char extra;                 // 检查数字后有没有多余字符，例如 2abc 中的 a。
        if (input >> value && !(input >> extra) && value >= low && value <= high)
            return value;
        cout << "请输入 " << low << " 至 " << high << " 之间的整数。\n";
    }
}

// 给图书馆 lib 依次加入十种书。四阶时最后一次插入会让根分裂，得到三层树。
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

// 打印一种书 book 的库存及所有未还登记，便于核对现存量加未还册数是否等于总册数。
void showBook(const Book& book) {
    cout << book.id << " 《" << book.title << "》  作者：" << book.author
         << "  现存：" << book.available << "  总库存：" << book.total
         << "  未还：" << book.loans.size() << '\n';
    for (const Loan& loan : book.loans)  // loan 是一笔还没归还的借阅。
        cout << "    书证号：" << loan.card << "  应还日期：" << loan.due << '\n';
}

// 先打印节点 node，再从左到右递归打印孩子。depth 从 0 开始，每深入一层缩进四格。
void showNode(const BPlusNode* node, int depth) {
    cout << string(depth * 4, ' ') << '#' << node->id << (node->leaf ? " [" : " <");
    for (size_t i = 0; i < node->keys.size(); ++i) { // i 是当前键的下标。
        if (i > 0) cout << " | ";
        cout << node->keys[i];
    }
    cout << (node->leaf ? "]" : ">") << '\n';
    for (const BPlusNode* child : node->children)  // child 是下一层的一个孩子。
        showNode(child, depth + 1);
}

// 先回顾树 tree 的查找路径和调整步骤，再显示调整后的树形和叶链。
void showTree(const BPlusTree& tree) {
    if (!tree.path.empty()) {
        cout << "节点访问路径：";
        for (size_t i = 0; i < tree.path.size(); ++i)  // i 表示路径中的第几层。
            cout << (i == 0 ? "#" : " -> #") << tree.path[i];
        cout << '\n';
    }
    for (const string& step : tree.trace) cout << "  " << step << '\n'; // step 是一次调整。
    cout << '\n' << tree.order << " 阶 B+ 树 | " << tree.size
         << " 种书 | <分隔键> [叶书号]，每缩进一级表示下一层\n";
    showNode(tree.root, 0);
    cout << "叶链：";
    const BPlusNode* leaf = tree.firstLeaf();  // 从最左叶开始，顺着 next 向右读。
    while (leaf != nullptr) {
        cout << '#' << leaf->id << " -> ";
        leaf = leaf->next;
    }
    cout << "空\n";
}

// 在图书馆 lib 中执行菜单选项 choice。菜单负责读写，库存规则在 model.hpp 中。
void operate(Library& lib, int choice) {
    if (choice == 7) {
        string low = readLine("起始书号（含）：");
        string high = readLine("结束书号（含）：");
        auto books = lib.range(low, high);
        for (const Book& book : books) showBook(book);
        cout << "区间内共 " << books.size() << " 种书。\n";
        return;
    }
    if (choice == 6) {  // 列出全部书目，无需输入书号。
        if (lib.tree.size == 0) cout << "暂无图书。\n";
        for (const Book& book : lib.tree.Ascend()) showBook(book); // book 是叶链中的一条记录。
        return;
    }

    string id = readLine("书号："); // 五种单书操作共用的书号，按字符串保留前导零。
    switch (choice) {
    case 1: {  // 查书
        const Book* book = lib.search(id); // 命中时指向叶子里的记录。
        if (book) showBook(*book);
        else cout << "查无此书。\n";
        break;
    }
    case 2: {  // 入库
        const Book* old = lib.search(id); // 已有书号只需要补充数量。
        string title;                     // 新书的书名
        string author;                    // 新书的作者
        if (old) cout << "增购《" << old->title << "》，保留原书名和作者。\n";
        else {
            title = readLine("书名：");
            author = readLine("作者：");
        }
        // count 是本次购入的册数，直接回车表示购入一本。
        int count = readNumber("入库数量（回车为 1）：", 1, numeric_limits<int>::max(), 1);
        showBook(lib.acquire(id, title, author, count));
        break;
    }
    case 3: {  // 借书
        string card = readLine("书证号：");                // 借书人的书证号
        string due = readLine("应还日期（YYYY-MM-DD）："); // 本次借阅的应还日期
        showBook(lib.borrow(id, card, due));
        break;
    }
    case 4: {  // 还书
        string card = readLine("书证号："); // 只注销这张书证的一笔登记。
        showBook(lib.returnBook(id, card));
        break;
    }
    case 5: {  // 注销
        Book removed = lib.remove(id); // 删除前保留的记录，仍可读取书名和总册数。
        cout << "已注销《" << removed.title << "》，共清除 " << removed.total << " 本。\n";
        break;
    }
    }
}

// 程序入口。连续两次回车载入四阶样例，再依次注销 100 和 010，观察借位和根收缩。
int main() {
    setupConsole();
    cout << "第 21 题 | 图书管理系统（数据仅在本次运行中保留）\n";
    try {
        // order 决定每个内部节点最多能容纳几个孩子。
        int order = readNumber("阶数 M（至少 3，回车为 4）：", 3, numeric_limits<int>::max(), 4);
        Library lib(order); // 本次运行的全部书目和借阅记录
        if (readNumber("0 空树  1 载入十种样例书（回车为 1）：", 0, 1, 1))
            loadExample(lib);
        lib.tree.path.clear();   // 初始画面只展示构造结果，不显示最后一本样例书的查找路径。
        lib.tree.trace.clear();

        while (true) {
            showTree(lib.tree);     // 第一次显示初始树，以后显示上次操作后的树。
            lib.tree.path.clear();  // 旧路径和调整记录只显示一次。
            lib.tree.trace.clear();
            cout << "\n1 按号查找  2 采编入库  3 借出一本  4 归还一本\n"
                    "5 清除整种库存  6 升序书目与借阅登记  7 书号范围查询  0 退出\n";
            int choice = readNumber("选择：", 0, 7); // 当前菜单编号
            if (choice == 0) break;
            try {
                operate(lib, choice);
            } catch (const logic_error& error) { // error 说明这次操作未能完成的原因。
                cout << "操作未完成：" << error.what() << '\n';
            }
        }
    } catch (const EndInput&) {
        cout << "\n输入结束。\n";
    }
    return 0;
}
