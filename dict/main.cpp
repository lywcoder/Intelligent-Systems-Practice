#include "../ui/console.hpp"
#include "model.hpp"

#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>

namespace {
using Numbers = RedBlackTree<int>;

// 所有提示都按整行读取。任意一步遇到 EOF，都直接返回主函数退出。
struct EndInput {};

std::string readLine(const char* prompt) {
    std::cout << prompt;
    std::string line;
    if (!readConsoleLine(line)) throw EndInput{};
    return line;
}

int parseInt(const std::string& line) {
    std::istringstream input(line);
    int number;
    char extra;
    if (!(input >> number) || (input >> extra))
        throw std::invalid_argument("请输入一个范围内的整数，不要附带其他字符");
    return number;
}

template<class Node>
void draw(const Node* node, const std::string& indent, const char* label) {
    if (!node) return;
    std::cout << indent << label << node->key
              << (node->color == "black" ? " [黑]" : " [红]") << '\n';
    // 只画实际节点。明确标明左右，即使只有一个孩子也不会混淆。
    draw(node->left, indent + "    ", "L-- ");
    draw(node->right, indent + "    ", "R-- ");
}

template<class Tree>
void showTree(const Tree& tree) {
    if (tree.root()) draw(tree.root(), "", "根: ");
    else std::cout << "（空树）\n";
    auto report = tree.validate();
    std::cout << "节点 " << report.size << "，树高 " << report.height
              << "，黑高 " << report.blackHeight
              << (report.valid ? "，校验通过\n" : "，校验失败\n");
    for (const auto& error : report.errors) std::cout << "  " << error << '\n';
}

template<class Tree>
void showTrace(const Tree& tree) {
    for (const auto& step : tree.trace()) {
        std::cout << "  " << step.message;
        for (const auto& key : step.keys) std::cout << "  " << key;
        std::cout << '\n';
    }
}

void mergeInput(Numbers& tree) {
    std::istringstream input(readLine("输入来源树的整数，用空格分隔："));
    Numbers source;
    std::string token;
    while (input >> token) source.insert(parseInt(token));
    if (!source.size()) throw std::invalid_argument("请至少输入一个整数");
    tree.merge(source);
}

void mergeInput(Dictionary& dict) {
    std::cout << "逐行输入来源词条，例如 tree 树 或 red-black tree = 红黑树。\n"
                 "单独输入一行 . 结束；重名词采用来源释义。\n";
    std::string text;
    while (true) {
        auto line = readLine("> ");
        if (line == ".") break;
        text += line + '\n';
    }
    auto source = Dictionary::fromText(text);
    if (!source.size()) throw std::invalid_argument("请至少输入一条词条");
    dict.merge(source);
}

int readKey(const Numbers&) { return parseInt(readLine("整数：")); }
std::string readKey(const Dictionary&) { return readLine("英文单词或短语："); }

void insertInput(Numbers& tree) {
    tree.insert(readKey(tree));
}

void insertInput(Dictionary& dict) {
    auto word = readKey(dict);
    dict.insert(word, readLine("中文释义："));
}

// 两种模式使用相同的菜单；只在输入格式不同的地方用上面的重载区分。
template<class Tree>
void runMenu(Tree& tree, const char* name) {
    while (true) {
        std::cout << "\n[" << name << " | " << tree.size() << " 个节点]\n"
                     "1 插入/覆盖  2 查找  3 删除  4 树图与校验  5 中序列表  6 合并  7 清空  0 返回\n";
        try {
            int choice = parseInt(readLine("请选择："));
            if (choice == 0) return;
            if (choice == 1) {
                insertInput(tree);
            } else if (choice == 2) {
                auto* node = tree.search(readKey(tree));
                showTrace(tree);
                if (node) std::cout << node->key << " → " << node->value << '\n';
                continue;
            } else if (choice == 3) {
                tree.erase(readKey(tree));
            } else if (choice == 4) {
                showTree(tree);
                continue;
            } else if (choice == 5) {
                if (!tree.size()) std::cout << "（空树）\n";
                for (const auto& entry : tree.entries())
                    std::cout << entry.first << " → " << entry.second << '\n';
                continue;
            } else if (choice == 6) {
                mergeInput(tree);
            } else if (choice == 7) {
                tree.clear();
            } else {
                std::cout << "请选择 0 到 7。\n";
                continue;
            }
            showTrace(tree);
            showTree(tree);
        } catch (const std::invalid_argument& error) {
            std::cout << "操作未执行：" << error.what() << '\n';
        }
    }
}
} // namespace

int main() {
    setupConsole();
    Numbers numbers;
    Dictionary dict;
    std::cout << "第 26 题 | 红黑树与英汉词典\n"
                 "提示：进入数字树，依次插入 30、10、20 可观察双旋。数据仅本次运行有效。\n";
    try {
        while (true) {
            std::cout << "\n1 数字红黑树  2 英汉词典  0 退出\n";
            auto choice = readLine("请选择：");
            if (choice == "0") break;
            if (choice == "1") runMenu(numbers, "数字红黑树");
            else if (choice == "2") runMenu(dict, "英汉词典");
            else std::cout << "请选择 0、1 或 2。\n";
        }
    } catch (const EndInput&) {
        std::cout << "\n输入结束。\n";
    }
}
