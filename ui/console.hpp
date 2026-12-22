#pragma once

#include <iostream>
#include <string>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

// Windows 控制台用 UTF-16 读取整行，避免旧版终端用窄字符读取中文时返回 NUL。
// 文件/管道仍由 std::cin 直接读取 UTF-8；退出时恢复调用者的控制台设置。
class ConsoleInput : public std::streambuf {
    HANDLE input_ = GetStdHandle(STD_INPUT_HANDLE);
    UINT originalPage_ = GetConsoleOutputCP();
    std::streambuf* originalBuffer_ = nullptr;
    std::string line_;

    int_type underflow() override {
        std::wstring wide;
        do {
            wchar_t part[512];
            DWORD count = 0;
            if (!ReadConsoleW(input_, part, 512, &count, nullptr) || !count || part[0] == 26)
                return traits_type::eof();
            wide.append(part, count);
        } while (wide.back() != L'\n');
        if (wide.size() > 1 && wide[wide.size() - 2] == L'\r')
            wide.erase(wide.size() - 2, 1);

        int length = static_cast<int>(wide.size());
        int bytes = WideCharToMultiByte(CP_UTF8, 0, wide.data(), length, nullptr, 0, nullptr, nullptr);
        if (!bytes) return traits_type::eof();
        line_.resize(bytes);
        // C++11/14 中 data() 只读。上面已保证非空，可用首字符地址写入。
        char* buffer = &line_[0];
        WideCharToMultiByte(CP_UTF8, 0, wide.data(), length, buffer, bytes, nullptr, nullptr);
        setg(buffer, buffer, buffer + bytes);
        return traits_type::to_int_type(*gptr());
    }

public:
    ConsoleInput() {
        if (originalPage_) SetConsoleOutputCP(CP_UTF8);
        DWORD mode;
        if (GetConsoleMode(input_, &mode)) originalBuffer_ = std::cin.rdbuf(this);
    }
    ~ConsoleInput() override {
        std::cout.flush();
        if (originalBuffer_) std::cin.rdbuf(originalBuffer_);
        if (originalPage_) SetConsoleOutputCP(originalPage_);
    }
};
#endif

inline void setupConsole() {
#ifdef _WIN32
    static ConsoleInput console;
#endif
}

inline bool readConsoleLine(std::string& line) {
    static bool first = true;
    if (!std::getline(std::cin, line)) return false;
    // 脚本可能是带 UTF-8 BOM 的文件；只允许在输入流开头跳过它。
    if (first && line.compare(0, 3, "\xEF\xBB\xBF") == 0) line.erase(0, 3);
    first = false;
    return true;
}
