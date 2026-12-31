#pragma once
#include "b_plus_tree.hpp"
#include <limits>  // 查询 int 能保存的最大库存量。

// 图书馆只管库存和登记。树负责根据书号定位记录，借还时树形不变。
class Library {
public:
    BPlusTree tree;  // 每一种书在这棵树里只有一条记录。

    // order 是 B+ 树的阶数，省略时用四阶。
    explicit Library(int order = 4) : tree(order) {}

    // 按书号 id 查书，找不到返回空指针。const 表示外部只能读这条记录。
    const Book* search(const std::string& id) {
        return tree.Search(required(id, "书号"));
    }

    // 两个端点都包含在内。书号按字符串比较，如 010 到 090。
    std::vector<Book> range(const std::string& first, const std::string& last) {
        std::string low = required(first, "起始书号");
        std::string high = required(last, "结束书号");
        if (low > high) throw std::invalid_argument("起始书号应小于或等于结束书号。");
        return tree.Range(low, high);
    }

    // 采编入库。id 是书号，title 和 author 是新书的书名和作者。
    // count 是购入册数，默认 1 本。返回入库后的记录，方便立即显示。
    const Book& acquire(const std::string& id, const std::string& title,
                        const std::string& author, int count = 1) {
        std::string key = required(id, "书号"); // 去掉首尾空格后的书号
        if (count <= 0) throw std::invalid_argument("入库数量必须为正整数。");

        Book* old = tree.Search(key);  // 查看这种书是否已经在馆藏中。
        if (old != nullptr) {
            // 先检查再相加，避免总数超出 int 范围。已有的借阅登记保持不变。
            if (count > std::numeric_limits<int>::max() - old->total)
                throw std::invalid_argument("入库后总库存会超过整数上限。");
            old->total += count;
            old->available += count;
            return *old;
        }

        // 新书还没有借出过，所以现存量和总库存相等，借阅表为空。
        Book book = {key, required(title, "书名"), required(author, "作者"), count, count, {}};
        return tree.Insert(book);
    }

    // 借出书号 id 的一本书。card 是书证号，due 是应还日期，返回借出后的记录。
    const Book& borrow(const std::string& id, const std::string& card, const std::string& due) {
        Book& book = requireBook(id);                // 用引用直接修改叶子里的原记录。
        std::string reader = required(card, "书证号"); // 本次借书人的书证号
        if (book.available == 0) throw std::logic_error("本书已全部借出。");
        if (!validDate(due)) throw std::invalid_argument("应还日期无效，请按 YYYY-MM-DD 输入。");
        book.loans.push_back({reader, due});  // 一条登记对应一本书。
        --book.available;                     // 只减少现存量，总册数不变。
        return book;
    }

    // 归还书号 id 的一本书。按书证号 card 找最早的一条登记，返回归还后的记录。
    const Book& returnBook(const std::string& id, const std::string& card) {
        Book& book = requireBook(id);                 // 要归还的书
        std::string reader = required(card, "书证号");  // 归还人的书证号
        for (std::size_t i = 0; i < book.loans.size(); ++i) {  // i 是借阅登记下标。
            if (book.loans[i].card == reader) {
                book.loans.erase(book.loans.begin() + i);
                ++book.available;
                return book;  // 同一张书证可能借了多本，一次只归还一本。
            }
        }
        throw std::logic_error("该书证没有本书的未还记录。"); // 无匹配登记，库存不变。
    }

    // 注销书号 id 的全部库存。删除会让原记录失效，因此返回删除前的副本。
    Book remove(const std::string& id) {
        const Book& book = requireBook(id);  // 先查原记录，避免丢失尚未归还的登记。
        if (!book.loans.empty()) throw std::logic_error("还有未归还的副本，不能清除库存。");
        Book removed = book;  // 保存书名和总册数，供菜单显示。
        tree.Delete(removed.id);
        return removed;
    }

private:
    // 检查必填内容 input，返回去掉首尾空白的值。name 用来指出哪个字段没填。
    static std::string required(const std::string& input, const std::string& name) {
        std::string text = trimBookField(input);  // 清理后实际存入的文字
        if (text.empty()) throw std::invalid_argument(name + "不能为空。");
        return text;
    }

    // 借书、还书和注销都要求书号 id 已存在。找不到就停止本次操作，交给菜单提示。
    Book& requireBook(const std::string& id) {
        Book* book = tree.Search(required(id, "书号")); // 叶内的记录地址，未命中时为空。
        if (book == nullptr) throw std::logic_error("查无此书。");
        return *book;
    }

    // 判断 date 是否为真实的公历日期。先查格式，再查当月有多少天。
    static bool validDate(const std::string& date) {
        if (date.size() != 10 || date[4] != '-' || date[7] != '-') return false;
        for (std::size_t i = 0; i < date.size(); ++i) { // i 是字符位置，两处短横线跳过。
            if (i == 4 || i == 7) continue;
            if (date[i] < '0' || date[i] > '9') return false;
        }
        int year = std::stoi(date.substr(0, 4));   // 前四位为年份
        int month = std::stoi(date.substr(5, 2));  // 中间两位为月份
        int day = std::stoi(date.substr(8, 2));    // 末两位为日
        if (year == 0 || month < 1 || month > 12) return false;

        int days[] = {0, 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31}; // 下标对应月份。
        bool leap = year % 400 == 0 || (year % 4 == 0 && year % 100 != 0); // 是否闰年
        if (leap) days[2] = 29;
        return day >= 1 && day <= days[month];
    }
};
