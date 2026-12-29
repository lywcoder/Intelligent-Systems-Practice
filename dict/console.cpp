#include "../ui/tree_view.hpp"
#include "../ui/prompt.hpp"
#include "model.hpp"  // 直接使用原有的 Dictionary 和 RedBlackTree
#include <string>

using std::cout;
using std::string;
using prompt::readText;

namespace {

// 数字和单词使用同一套布局。数字直接显示，英文长短语用 W1、W2 对照图下的词表。
string displayKey(int key, int) {
    return std::to_string(key);
}

string displayKey(const string& word, int index) {
    // 超过十列或含多字节字符时，改用短编号，避免宽字符挤歪连接线。
    if (word.size() > 10 || word.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789 -'") != string::npos) {
        return "W" + std::to_string(index);
    }
    return word;
}

// 按真实左右指针递归建图。词义单独列出，树中保留键和颜色两个关键信息。
template<class Node>
tree_view::Box makeTree(const Node* node, std::vector<string>& meanings) {
    const string key = displayKey(node->key, static_cast<int>(meanings.size()) + 1);
    if (!node->meaning.empty()) {
        // 普通短词直接显示释义，使用编号的长词同时保留原词。
        std::ostringstream entry;
        if (key[0] == 'W') entry << key << "  ";
        entry << node->key << " = " << node->meaning;
        meanings.push_back(entry.str());
    }

    // B 与 R 让不支持颜色的终端也能分清节点。side 保证独生孩子不会画错方向。
    tree_view::Box box(key + (node->red ? " R" : " B"),
                       node->red ? tree_view::Style::Red : tree_view::Style::Black);
    if (node->left) {
        box.children.push_back(makeTree(node->left, meanings));
        box.children.back().side = -1;
    }
    if (node->right) {
        box.children.push_back(makeTree(node->right, meanings));
        box.children.back().side = 1;
    }
    return box;
}

// 从根向下打印一棵红黑树，再输出完整词条。数字树不需要词表。
template<class Node>
void printTree(const Node* root) {
    if (!root) {
        cout << "（空树）\n";
        return;
    }
    std::vector<string> meanings;          // 顺序与树中长词的编号一致
    std::vector<tree_view::Box> forest;   // 红黑树只有一个根
    forest.push_back(makeTree(root, meanings));
    cout << "B 黑节点   R 红节点\n";
    tree_view::print(forest);
    for (const string& entry : meanings) cout << "  " << entry << '\n';
}

// 依次访问左子树、自己和右子树，得到从小到大的数字或按字母排列的词条。
template<class Node>
void printInOrder(const Node* node) {
    if (!node) return;  // 空叶没有键
    printInOrder(node->left);
    cout << node->key;
    if (!node->meaning.empty()) cout << " = " << node->meaning;
    cout << '\n';
    printInOrder(node->right);
}

// 对当前词典执行一次操作。已有的规范化规则负责统一大小写和词间空格。
void editDictionary(Dictionary& current, const Dictionary& other, const string& choice) {
    if (choice == "1") {
        // 两项都读完才写入，输入中断时不会产生半条记录。
        const string word = readText("英文单词或短语：");
        const string meaning = readText("中文释义：");
        const bool exists = !current.search(word).empty();
        current.insert(word, meaning);  // 已有键只替换释义
        cout << (exists ? "已更新释义。\n" : "已添加词条。\n");
    } else if (choice == "2") {
        const string word = readText("要查的英文：");
        const string meaning = current.search(word);
        if (meaning.empty()) cout << "未找到该词。\n";
        else cout << "查询结果：" << meaning << '\n';
    } else if (choice == "3") {
        // 同时删除单词和释义，红黑树内部负责修复颜色与黑高。
        const string word = readText("要删除的英文：");
        cout << (current.erase(word) ? "已删除词条。\n" : "未找到该词。\n");
    } else if (choice == "4") {
        cout << "按字母顺序列出当前词典：\n";
        printInOrder(current.root());
    } else if (choice == "6") {
        // 合并复制词条，重名时采用来源释义，来源词典仍可单独查询。
        if (!other.root()) throw std::invalid_argument("来源词典为空");
        current.merge(other);
        cout << "合并完成，来源词典保持不变。\n";
    } else if (choice == "7") {
        current.clear();  // 只清空当前词典
    } else {
        throw std::invalid_argument("请按词典菜单选择");
    }
}

// 两棵数字树也可以双向合并，和词典分别保存。
void editNumbers(RedBlackTree<int>& tree, const RedBlackTree<int>& other, const string& choice) {
    if (choice == "4") {
        cout << "中序遍历：\n";
        printInOrder(tree.root);
    } else if (choice == "6") {
        if (!other.root) throw std::invalid_argument("来源数字树为空");
        tree.merge(other);
        cout << "合并完成，来源数字树保持不变。\n";
    } else if (choice == "7") {
        tree.clear();
    } else if (choice == "1" || choice == "2" || choice == "3") {
        // 三个操作都以一个整数为键，先读完再选择对应的树操作。
        const int key = prompt::parseInteger(readText("整数键："));
        if (choice == "1") {
            if (tree.search(key)) cout << "键已存在，树形不变。\n";
            else tree.insert(key);
        } else if (choice == "2") {
            cout << (tree.search(key) ? "找到该键。\n" : "未找到该键。\n");
        } else {
            cout << (tree.erase(key) ? "已删除该键。\n" : "未找到该键。\n");
        }
    } else {
        throw std::invalid_argument("请按数字树菜单选择");
    }
}

}  // namespace

// 入口。按 5 切换 A、B，按 8 切换模式。每种模式记住上次选中的树。
int main() {
    setupConsole();
    Dictionary dictionaries[2];  // A、B 两本词典都从空树开始
    RedBlackTree<int> numbers[2];
    int dictionaryIndex = 0, numberIndex = 0;
    bool numberMode = false;      // 默认先进入英汉词典
    cout << "第 26 题 | 红黑树与英汉词典   根在上，左小右大，省略空叶。\n";

    while (true) {
        // 先展示当前结构，再询问下一步操作。
        int& active = numberMode ? numberIndex : dictionaryIndex;
        const char name = active == 0 ? 'A' : 'B';
        const char* direction = active == 0 ? "B -> A" : "A -> B";
        if (numberMode) {
            cout << "\n[数字红黑树 " << name << "]\n";
            printTree(numbers[active].root);
            cout << "1 插入  2 查找  3 删除  4 中序遍历  5 切换数字树\n"
                 << "6 合并 " << direction << "（相同键只保留一个）  7 清空当前树  8 返回词典  0 退出\n";
        } else {
            cout << "\n[词典 " << name << "]\n";
            printTree(dictionaries[active].root());
            cout << "1 添加或更新  2 查词  3 删除  4 按字母列出  5 切换词典\n"
                 << "6 合并 " << direction
                 << "（重名覆盖）  7 清空当前词典  8 数字树  0 退出\n";
        }

        try {
            const string choice = readText("选择：");
            if (choice == "0") break;
            if (choice == "8") numberMode = !numberMode;
            else if (choice == "5") active = 1 - active;
            else if (numberMode) editNumbers(numbers[active], numbers[1 - active], choice);
            else editDictionary(dictionaries[active], dictionaries[1 - active], choice);
        } catch (const prompt::EndOfInput&) {
            break;  // 读到输入末尾正常退出
        } catch (const std::invalid_argument& error) {
            cout << "操作未完成：" << error.what() << '\n';
        }
    }
    return 0;
}
