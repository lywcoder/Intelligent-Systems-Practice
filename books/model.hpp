#pragma once

#include "tree.hpp"

#include <limits>

// 树负责按书号存取，图书馆负责保证「总库存 = 现存量 + 借出册数」。
class Library {
public:
    BPlusTree tree;

    explicit Library(int order = 4) : tree(order) {}

    const Book* search(const std::string& id) {
        return tree.Search(required(id, "书号"));
    }

    std::vector<Book> list() const {
        return tree.Ascend();
    }

    const Book& acquire(const std::string& id, const std::string& title,
                        const std::string& author, int count = 1) {
        std::string key = required(id, "书号");
        if (count <= 0) throw std::invalid_argument("入库数量必须为正整数。");
        if (Book* old = tree.Search(key)) {
            // 先比较再相加，不能等有符号整数溢出后检查结果。
            if (count > std::numeric_limits<int>::max() - old->total)
                throw std::invalid_argument("入库后总库存会超过整数上限。");
            old->total += count;
            old->available += count;
            tree.trace.push_back("同号增购，仅增加总库存和现存量。");
            return *old;
        }
        return tree.Insert({key, required(title, "书名"), required(author, "作者"),
                            count, count, {}});
    }

    Book remove(const std::string& id) {
        std::string key = required(id, "书号");
        if (!requireBook(key).loans.empty())
            throw std::logic_error("还有未归还的副本，不能清除库存。");
        return tree.Delete(key).value();
    }

    const Book& borrow(const std::string& id, const std::string& card, const std::string& due) {
        Book& book = requireBook(id);
        std::string reader = required(card, "书证号");
        if (!validDate(due))
            throw std::invalid_argument("应还日期必须是有效的公历日期，格式 YYYY-MM-DD。");
        if (book.available == 0) throw std::logic_error("本书已全部借出。");
        book.loans.push_back({reader, due});
        --book.available;
        return book;
    }

    const Book& returnBook(const std::string& id, const std::string& card) {
        Book& book = requireBook(id);
        std::string reader = required(card, "书证号");
        // 同一书证可能借了多本，按登记顺序一次归还一本。
        auto it = std::find_if(book.loans.begin(), book.loans.end(),
                               [&](const Loan& loan) { return loan.card == reader; });
        if (it == book.loans.end()) throw std::logic_error("该书证没有本书的未还记录。");
        book.loans.erase(it);
        ++book.available;
        return book;
    }

private:
    static std::string required(const std::string& input, const std::string& name) {
        std::string text = trimBookField(input);
        if (text.empty()) throw std::invalid_argument(name + "不能为空。");
        return text;
    }

    Book& requireBook(const std::string& id) {
        Book* book = tree.Search(required(id, "书号"));
        if (!book) throw std::logic_error("查无此书。");
        return *book;
    }

    static bool validDate(const std::string& date) {
        if (date.size() != 10 || date[4] != '-' || date[7] != '-') return false;
        for (std::size_t i = 0; i < date.size(); ++i) {
            if (i != 4 && i != 7 && (date[i] < '0' || date[i] > '9')) return false;
        }
        int year = std::stoi(date.substr(0, 4));
        int month = std::stoi(date.substr(5, 2));
        int day = std::stoi(date.substr(8, 2));
        if (year == 0 || month < 1 || month > 12) return false;
        int days[] = {0, 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
        bool leap = year % 400 == 0 || (year % 4 == 0 && year % 100 != 0);
        if (leap) days[2] = 29;
        return day >= 1 && day <= days[month];
    }
};
