#include "../ui/tree_view.hpp"
#include "../ui/prompt.hpp"
#include "model.hpp"  // 和原 main.cpp 共用同一套二项堆算法
#include <set>
#include <vector>

using std::cout;
using std::string;
using prompt::readText;
using prompt::parseInteger;

namespace {

// 读取真实节点，按从左到右的顺序准备孩子。画图时不移动堆里的任何指针。
tree_view::Box makeTree(const Node* node) {
    tree_view::Box box(std::to_string(node->key));
    // child 是第一个孩子，沿 sibling 走到空指针就读完了这一层兄弟。
    for (const Node* child = node->child; child; child = child->sibling) {
        box.children.push_back(makeTree(child));
    }
    return box;
}

// 每个非空根表槽对应一棵独立的树。阶数放在根上方，同一堆的树尽量并排。
void printHeap(const BinomialHeap& heap, char name, bool selected) {
    cout << (selected ? "\n* " : "\n  ") << "堆 " << name << " | " << heap.count << " 个节点\n";
    std::vector<tree_view::Box> forest;  // 按 B0、B1、B2……从小到大排列
    for (int degree = 0; degree < LEVELS; ++degree) {
        const Node* root = heap.roots[degree];
        if (!root) continue;
        forest.push_back(makeTree(root));
        forest.back().title = "B" + std::to_string(degree);
        forest.back().style = tree_view::Style::HeapRoot;
    }
    tree_view::print(forest);
}

// 读入一批键。重建时允许沿用当前堆的旧键。
void insertKeys(BinomialHeap& current, BinomialHeap& other, bool rebuild) {
    std::istringstream input(readText("输入整数，多个用空格分隔："));
    std::vector<int> keys;  // 保留输入顺序，插入顺序会影响树形
    std::set<int> seen;     // 检查本行内的重复键
    string token;           // 每次取一个完整的数字串

    // 两堆键值互异，合并后仍然可以直接按键降键和删除。
    while (input >> token) {
        const int key = parseInteger(token);
        if (!seen.insert(key).second || other.findByKey(key) ||
            (!rebuild && current.findByKey(key))) {
            throw std::invalid_argument("键 " + std::to_string(key) + " 重复，两个堆都未修改");
        }
        keys.push_back(key);
    }

    // 整行通过校验后再清空旧树，防止一个输错的键破坏原堆。
    if (rebuild) current.clear();
    for (int key : keys) current.insert(key);
    cout << "已插入 " << keys.size() << " 个键。同阶树链接后向高一阶进位。\n";
}

// 解释降键和删除的区别。只读父指针，真正的交换交给 model.hpp。
void changeKey(BinomialHeap& current, BinomialHeap& other, bool removeKey) {
    const int oldKey = parseInteger(readText("目标键："));
    Node* target = current.findByKey(oldKey);  // 目标必须在当前堆里
    if (!target) throw std::invalid_argument("当前堆中没有这个键");

    // 降键只允许换成未占用的较小值。删除时原键一直上浮到根。
    int newKey = oldKey;
    if (!removeKey) {
        newKey = parseInteger(readText("新的较小键值："));
        if (newKey >= oldKey) throw std::invalid_argument("新键必须小于原键");
        if (current.findByKey(newKey) || other.findByKey(newKey)) {
            throw std::invalid_argument("这个键已被占用");
        }
    }

    // 在交换或释放节点前，列出沿途会交换的父键。
    cout << "上浮路径：" << newKey;
    const Node* parent = target->parent;
    while (parent && (removeKey || newKey < parent->key)) {
        cout << " -> " << parent->key;
        parent = parent->parent;
    }
    cout << '\n';

    if (removeKey) {
        current.erase(target);  // 删除根并放回孩子，之后不再访问原指针
        cout << "已删除 " << oldKey << "，子树已放回根表。\n";
    } else {
        current.decreaseKey(target, newKey);
        cout << oldKey << " 已降为 " << newKey << "，只交换键值，树形不变。\n";
    }
}

// 执行一次操作。通过引用修改原堆，下一轮直接显示修改后的结果。
void operate(const string& choice, BinomialHeap& current, BinomialHeap& other) {
    if (choice == "1" || choice == "9") {
        insertKeys(current, other, choice == "9");
    } else if (choice == "2" || choice == "3") {
        // 查最小和取最小都先比较根。取出时在释放根之前读出键值。
        Node* smallest = current.findMin();
        if (!smallest) throw std::invalid_argument("当前堆为空");
        cout << "最小键：" << smallest->key << '\n';
        if (choice == "3") current.removeRoot(smallest);
    } else if (choice == "4" || choice == "5") {
        changeKey(current, other, choice == "5");
    } else if (choice == "7") {
        // 合并会转移所有节点，来源堆随后为空。
        if (!other.count) throw std::invalid_argument("另一个堆为空，无需合并");
        current.unite(other);
        cout << "合并完成，来源堆已清空。\n";
    } else if (choice == "8") {
        current.clear();
    } else {
        throw std::invalid_argument("请按菜单输入 0 到 9");
    }
}

}  // namespace

// 两个空堆从头用到尾。选 6 只改变接收堆，不复制树中的指针。
int main() {
    setupConsole();
    BinomialHeap heaps[2];  // 下标 0 对应 A，1 对应 B
    int active = 0;         // 默认操作 A
    cout << "第 18 题 | 二项堆   * 当前堆   Bk 表示 k 阶树   两堆键值互异\n";

    while (true) {
        printHeap(heaps[0], 'A', active == 0);
        printHeap(heaps[1], 'B', active == 1);
        cout << "\n1 插入    2 查最小    3 取最小    4 降键    5 指定删除\n"
             << "6 切换堆  7 合并 " << (active == 0 ? "B -> A" : "A -> B")
             << "  8 清空当前堆  9 重建当前堆  0 退出\n";
        try {
            const string choice = readText("选择：");
            if (choice == "0") break;
            if (choice == "6") active = 1 - active;
            else operate(choice, heaps[active], heaps[1 - active]);
        } catch (const prompt::EndOfInput&) {
            break;  // 输入结束，两个堆自动释放所有节点
        } catch (const std::invalid_argument& error) {
            cout << "操作未完成：" << error.what() << '\n';
        }
    }
    return 0;
}
