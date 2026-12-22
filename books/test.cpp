#include "model.hpp"

#include <cassert>
#include <iostream>
#include <limits>
#include <map>
#include <random>
#include <set>

namespace {
using namespace std;

template<class Action>
void rejects(Action action) {
    try {
        action();
    } catch (const logic_error&) {
        return;
    }
    assert(false && "missing validation");
}

Book sample(const string& id) {
    return {id, "书" + id, "甲", 1, 1, {}};
}

// 递归读真实叶记录，不能用树中缓存的最小值去验证它自身。
struct Inspector {
    const BPlusTree& tree;
    set<int> seen;
    vector<const BPlusNode*> leaves;
    vector<string> keys;
    int leafLevel = -1;

    explicit Inspector(const BPlusTree& t) : tree(t) {}

    string visit(const BPlusNode* node, const BPlusNode* parent, int level) {
        assert(node && seen.insert(node->id).second && node->parent == parent);
        assert(node->keys.size() < static_cast<size_t>(tree.order));
        if (node->leaf) {
            if (leafLevel < 0) leafLevel = level;
            assert(level == leafLevel && node->children.empty());
            assert(!parent || node->keys.size() >= static_cast<size_t>(tree.order / 2));
            assert(node->records.size() == node->keys.size());
            for (size_t i = 0; i < node->records.size(); ++i) {
                assert(node->records[i].id == node->keys[i]);
                keys.push_back(node->keys[i]);
            }
            leaves.push_back(node);
            return node->keys.empty() ? "" : node->keys.front();
        }
        assert(node->records.empty() && !node->next);
        assert(node->children.size() == node->keys.size() + 1);
        assert(node->children.size() >= static_cast<size_t>(parent ? (tree.order + 1) / 2 : 2));
        string first;
        for (size_t i = 0; i < node->children.size(); ++i) {
            string minKey = visit(node->children[i].get(), node, level + 1);
            if (i == 0) first = minKey;
            else assert(node->keys[i - 1] == minKey);
        }
        return first;
    }

    void check(const map<string, string>& expected) {
        visit(tree.root.get(), nullptr, 0);
        for (size_t i = 0; i < leaves.size(); ++i)
            assert(leaves[i]->next == (i + 1 == leaves.size() ? nullptr : leaves[i + 1]));
        assert(tree.size == expected.size() && keys.size() == expected.size());
        const auto actual = tree.Ascend();
        assert(actual.size() == expected.size());
        size_t i = 0;
        for (const auto& [id, title] : expected) {
            assert(keys[i] == id && actual[i].id == id && actual[i].title == title);
            ++i;
        }
    }
};

void examples() {
    rejects([] { BPlusTree bad(2); });
    BPlusTree tree(4);
    Inspector(tree).check({});
    assert(!tree.Search("00") && !tree.Delete("00"));
    rejects([&] { tree.Insert(sample("  ")); });
    for (auto id : {"10", "20", "30", "40"}) tree.Insert(sample(id));
    assert(tree.root->keys == vector<string>{"30"});
    rejects([&] { tree.Insert(sample("10")); });
    assert(tree.Search("30")->title == "书30");
    assert(tree.path == vector<int>({tree.root->id, tree.root->children[1]->id}));
    const auto trace = tree.trace;
    tree.Ascend();
    assert(!trace.empty() && tree.trace == trace);
    tree.Insert(sample("50"));
    assert(tree.Delete("10")->id == "10");
    assert(tree.root->keys == vector<string>{"40"}); // 向右借
    tree.Delete("50");
    assert(tree.root->leaf && tree.root->keys == vector<string>({"20", "30", "40"}));

    tree = BPlusTree(4);
    for (auto id : {"10", "20", "30", "40", "50", "15"}) tree.Insert(sample(id));
    tree.Delete("30");
    assert(tree.root->keys == vector<string>{"40"}); // 没下溢也必须更新分隔键
    tree.Delete("40");
    assert(tree.root->keys == vector<string>{"20"}); // 向左借
    tree = BPlusTree(4);
    for (auto id : {"010", "020", "030", "040", "050", "060", "070", "080", "090", "100"})
        tree.Insert(sample(id));
    assert(tree.root->keys == vector<string>{"070"});
    tree.Delete("100");
    assert(tree.root->keys == vector<string>{"050"}); // 内部节点借走整棵子树
    tree.Delete("010");
    assert(tree.root->keys == vector<string>({"050", "070"}));
}

void randomOperations(int order) {
    BPlusTree tree(order);
    map<string, string> expected;
    mt19937 random(2026 + order);
    for (int i = 0; i < 850; ++i) {
        string id = to_string(random() % 180);
        if (random() % 2 == 0 && expected.count(id) == 0) {
            Book book = sample(id);
            book.title = to_string(i);
            tree.Insert(book);
            expected[id] = book.title;
        } else {
            auto old = tree.Delete(id);
            assert(old.has_value() == (expected.count(id) != 0));
            if (old) assert(old->id == id && old->title == expected.at(id));
            expected.erase(id);
        }
        const Book* book = tree.Search(id);
        assert((book != nullptr) == (expected.count(id) != 0));
        if (book) assert(book->title == expected.at(id));
        Inspector(tree).check(expected);
    }
    while (!expected.empty()) {
        const auto& id = expected.begin()->first;
        assert(tree.Search(id) && tree.Delete(id)->id == id);
        expected.erase(expected.begin());
        Inspector(tree).check(expected);
    }
    assert(tree.root->leaf);
}

void business() {
    Library lib;
    rejects([&] { lib.acquire(" ", "甲", "乙"); });
    rejects([&] { lib.acquire("1", " ", "乙"); });
    rejects([&] { lib.acquire("1", "甲", " "); });
    for (int count : {0, -1}) rejects([&] { lib.acquire("1", "甲", "乙", count); });
    assert(lib.list().empty());
    lib.acquire(" 001 ", "数据结构", "甲");
    lib.acquire("1", "高数", "乙");
    assert(lib.list().size() == 2 && lib.list()[0].id == "001");
    rejects([&] { lib.acquire("001", "", "", numeric_limits<int>::max()); });
    rejects([&] { lib.borrow("001", " ", "2028-02-29"); });
    for (auto due : {"", "0000-01-01", "2026-02-29", "2100-02-29", "2028-04-31",
                     "2028-13-01", "2028-1-1", "2028-04-00", "2028-0a-05"})
        rejects([&] { lib.borrow("001", "A", due); });
    assert(lib.borrow("001", "A", "2028-02-29").available == 0);
    rejects([&] { lib.borrow("001", "B", "2028-12-31"); });
    rejects([&] { lib.remove("001"); });
    rejects([&] { lib.returnBook("001", "B"); });
    auto book = lib.acquire("001", "改名", "丙", 2);
    assert(book.title == "数据结构" && book.author == "甲");
    assert(book.available == 2 && book.total == 3 && book.loans.size() == 1);
    assert(book.loans[0].card == "A" && book.loans[0].due == "2028-02-29");
    lib.borrow("001", "A", "2028-03-31");
    for (int i = 10; i <= 40; ++i) lib.acquire(to_string(i), "书", "甲");
    book = lib.returnBook("001", " A ");
    assert(book.available == 2 && book.loans.size() == 1 && book.loans[0].due == "2028-03-31");
    assert(lib.returnBook("001", "A").available == 3);
    rejects([&] { lib.returnBook("001", "A"); });
    assert(lib.remove("001").total == 3 && !lib.search("001"));
    rejects([&] { lib.remove("001"); });
    rejects([&] { lib.borrow("001", "A", "2028-01-01"); });
    rejects([&] { lib.returnBook("001", "A"); });
}
} // namespace

int main() {
    examples();
    for (int order = 3; order <= 8; ++order) randomOperations(order);
    business();
    std::cout << "B+ tree: examples, 5100 mixed operations, cleanup and library checks passed.\n";
}
