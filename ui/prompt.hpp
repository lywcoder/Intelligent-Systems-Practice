#pragma once
#include "console.hpp"  // 复用课程的中文控制台设置和整行输入
#include <sstream>
#include <stdexcept>

namespace prompt {

// 输入流结束可能发生在任何一步。让主菜单统一结束，避免提交半条操作。
struct EndOfInput {};

// 打印问题，返回去除首尾空白的一整行。中间的空格留给英文短语和中文释义。
inline std::string readText(const std::string& question) {
    std::cout << question;
    std::string line;  // 先读完一行，输错的字符就不会残留到下一次选择
    if (!readConsoleLine(line)) throw EndOfInput{};

    // 找到第一个和最后一个有效字符，拒绝空行。
    const auto first = line.find_first_not_of(" \t\r");
    if (first == std::string::npos) throw std::invalid_argument("输入不能为空");
    const auto last = line.find_last_not_of(" \t\r");
    return line.substr(first, last - first + 1);
}

// 只接受一个完整的整数。负数和 0 都能作为键，超出 int 范围也会被拒绝。
inline int parseInteger(const std::string& text) {
    std::istringstream input(text);  // 用输入流检查整数是否读完
    int number;                      // 转换成功后要返回的键
    char extra;                      // 例如 12abc 中的 a
    if (!(input >> number) || input >> extra) {
        throw std::invalid_argument("请输入有效整数");
    }
    return number;
}

}  // namespace prompt
