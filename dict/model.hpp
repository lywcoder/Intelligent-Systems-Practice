#pragma once

#include "red_black_tree.hpp"

#include <sstream>
#include <stdexcept>
#include <string>

// 词典只负责把输入转换为合法的键值对；所有索引操作都交给同一棵红黑树。
class Dictionary {
public:
    using Tree = RedBlackTree<std::string, std::string>;

    bool insert(const std::string& word, const std::string& meaning) {
        std::string key = normalize(word);
        std::string value = trim(meaning);
        if (value.empty()) throw std::invalid_argument("释义不能为空");
        return tree_.insert(key, value);
    }

    const Tree::Node* search(const std::string& word) { return tree_.search(normalize(word)); }
    bool erase(const std::string& word) { return tree_.erase(normalize(word)); }
    Tree::MergeResult merge(const Dictionary& source) { return tree_.merge(source.tree_); }
    void clear() { tree_.clear(); }
    std::size_t size() const { return tree_.size(); }
    const Tree::Node* root() const { return tree_.root(); }
    const auto& trace() const { return tree_.trace(); }
    auto entries() const { return tree_.entries(); }
    auto validate() const { return tree_.validate(); }

    // 先构造独立的来源词典。中途出现坏行就抛出异常，不会改动目标词典。
    static Dictionary fromText(const std::string& text) {
        Dictionary source;
        std::istringstream input(text);
        std::string line;
        int lineNumber = 0;
        while (std::getline(input, line)) {
            ++lineNumber;
            if (trim(line).empty()) continue;
            try {
                // 先找显式分隔符，不能先 trim 掉末尾的制表符，否则会误解空释义。
                auto split = line.find_first_of("\t=");
                if (split == std::string::npos) {
                    line = trim(line);
                    split = line.find(' ');
                }
                if (split == std::string::npos)
                    throw std::invalid_argument("请用空格、制表符或 = 分隔英文和释义");
                source.insert(line.substr(0, split), line.substr(split + 1));
            } catch (const std::invalid_argument& error) {
                throw std::invalid_argument("第 " + std::to_string(lineNumber) + " 行：" + error.what());
            }
        }
        return source;
    }

private:
    Tree tree_;

    static std::string trim(const std::string& text) {
        const char* spaces = " \t\r\n\f\v";
        auto first = text.find_first_not_of(spaces);
        if (first == std::string::npos) return {};
        return text.substr(first, text.find_last_not_of(spaces) - first + 1);
    }

    static std::string normalize(const std::string& word) {
        std::string result;
        bool needLetter = true;
        for (char c : trim(word)) {
            if (c >= 'A' && c <= 'Z') c = char(c - 'A' + 'a');
            if (c >= 'a' && c <= 'z') {
                result += c;
                needLetter = false;
                continue;
            }
            if (c == '\t' || c == '\n' || c == '\r' || c == '\f' || c == '\v') c = ' ';
            if (c == ' ' && !result.empty() && result.back() == ' ') continue;
            if (needLetter || (c != ' ' && c != '-' && c != '\''))
                throw std::invalid_argument("英文须由字母组成，字母间可用空格、短横线或英文撇号连接");
            result += c;
            needLetter = true;
        }
        if (needLetter) throw std::invalid_argument("英文不能为空且必须以字母结尾");
        return result;
    }
};
