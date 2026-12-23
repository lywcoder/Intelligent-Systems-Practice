#include "../ui/prompt.hpp"
#include "model.hpp"  // 直接使用原有的 Dictionary 和 RedBlackTree
#include <string>

using std::cout;
using std::string;
using prompt::readText;

namespace {

// 数字和单词的节点都有 key、red、left、right，所以共用一套画树方法。
// prefix 是祖先留下的竖线，side 标明当前节点在父亲的哪一侧。
template<class Node>
void printTree(const Node* node, const string& prefix = "", const string& side = "根") {
    if (!node) {
        cout << "（空树）\n";
        return;
    }

    // 先画父亲。用文字标红黑，在浅色终端和重定向文件里也能看清。
    cout << prefix << side << (node->red ? " [红] " : " [黑] ") << node->key;
    if (!node->meaning.empty()) cout << " = " << node->meaning;
    cout << '\n';

    // 再画两侧。只有左孩子时也明确标“左”，避免漏掉空孩子后读错方向。
    if (node->left) printTree(node->left, prefix + (node->right ? "|   " : "    "), "左");
    if (node->right) printTree(node->right, prefix + "    ", "右");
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

// 在独立的数字树上练习旋转和变色。它不会改变两本词典中的任何词条。
void editNumbers(RedBlackTree<int>& tree, const string& choice) {
    if (choice == "4") {
        cout << "中序遍历：\n";
        printInOrder(tree.root);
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

// 入口。按 5 切换当前词典，按 8 在词典与数字树之间切换，三棵树各自保留。
int main() {
    setupConsole();
    Dictionary dictionaries[2];  // A、B 两本词典都从空树开始
    RedBlackTree<int> numbers;    // 用于观察纯数字的红黑树
    int active = 0;               // 0 操作 A，1 操作 B
    bool numberMode = false;      // 默认先进入英汉词典
    cout << "第 26 题 | 红黑树与英汉词典   每缩进一级表示下一层，省略空叶。\n";

    while (true) {
        // 先展示当前结构，再询问下一步操作。
        if (numberMode) {
            cout << "\n[数字红黑树]\n";
            printTree(numbers.root);
            cout << "1 插入  2 查找  3 删除  4 中序遍历  7 清空  8 返回词典  0 退出\n";
        } else {
            cout << "\n[词典 " << (active == 0 ? 'A' : 'B') << "]\n";
            printTree(dictionaries[active].root());
            cout << "1 添加或更新  2 查词  3 删除  4 按字母列出  5 切换词典\n"
                 << "6 合并 " << (active == 0 ? "B -> A" : "A -> B")
                 << "（重名覆盖）  7 清空当前词典  8 数字树  0 退出\n";
        }

        try {
            const string choice = readText("选择：");
            if (choice == "0") break;
            if (choice == "8") numberMode = !numberMode;
            else if (numberMode) editNumbers(numbers, choice);
            else if (choice == "5") active = 1 - active;
            else editDictionary(dictionaries[active], dictionaries[1 - active], choice);
        } catch (const prompt::EndOfInput&) {
            break;  // 读到输入末尾正常退出
        } catch (const std::invalid_argument& error) {
            cout << "操作未完成：" << error.what() << '\n';
        }
    }
    return 0;
}
