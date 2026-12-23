#pragma once
#include "red_black_tree.hpp"
#include <sstream>  // 用输入流逐个读出短语里的单词。

// 在词典里，英文是用来比较的键，中文是查到后要显示的内容。
// 例如把 " Red-Black   Tree " 和 "red-black tree" 当成同一个词条。
class Dictionary {
    RedBlackTree<std::string> tree;  // 把数字树的 int 换成 string，按字典序排列。

    // 把 word 中的大写字母改成小写，去掉首尾空格，词与词之间只留一个空格。
    std::string normalize(std::string word) const {
        std::istringstream input(word);  // 把字符串当作一行输入来读。
        std::string part;                // 每次取出的一个单词。
        std::string key;                 // 最后用来查树的英文键。
        while (input >> part) {
            if (!key.empty()) key += ' ';  // 从第二个单词开始，前面补一个空格。
            for (char c : part) {          // c 依次取出单词中的各个字符。
                if (c >= 'A' && c <= 'Z') c = c - 'A' + 'a';
                key += c;                  // 连字符和撇号会原样保留。
            }
        }
        return key;
    }

public:
    // 让控制台从根开始只读地画出当前词典。空词典返回空指针。
    const RedBlackTree<std::string>::Node* root() const {
        return tree.root;
    }

    // 清空这一本词典，节点仍由原来的红黑树负责释放。
    void clear() {
        tree.clear();
    }

    // 插入英文 word 和中文 meaning。遇到已有的英文，树会更新释义。
    void insert(std::string word, std::string meaning) {
        std::string key = normalize(word);
        if (key.empty() || meaning.empty()) return;  // 空词条没有检索意义。
        tree.insert(key, meaning);
    }

    // 查词。查到就返回节点中的中文，查不到则返回空字符串。
    std::string search(std::string word) const {
        // auto 让编译器推断节点类型，* 表示这里保存的是指针。
        const auto* node = tree.search(normalize(word));
        if (node == nullptr) return "";
        return node->meaning;
    }

    // 删除时同样先统一大小写，输入 TREE 也能删掉 tree。
    bool erase(std::string word) {
        return tree.erase(normalize(word));
    }

    // 把另一本词典 other 合入当前词典。用引用传入，不复制整本词典。
    void merge(const Dictionary& other) {
        tree.merge(other.tree);
    }
};
