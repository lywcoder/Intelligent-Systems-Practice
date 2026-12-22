// 题 26 自测：全部使用标准 C++17，不需要第三方测试框架。
#include "model.hpp"

#include <cmath>
#include <iostream>
#include <limits>
#include <map>
#include <random>
#include <stdexcept>
#include <type_traits>

#define CHECK(expr) do { if (!(expr)) throw std::runtime_error( \
    std::string("第 ") + std::to_string(__LINE__) + " 行检查失败：" #expr); } while (false)

using Tree = RedBlackTree<int>;
using Text = std::string;

Tree build(std::initializer_list<int> keys) {
    Tree tree;
    for (int key : keys) CHECK(tree.insert(key));
    return tree;
}

template<class Action>
void invalid(Action action, const Text& expected = "") {
    try {
        action();
    } catch (const std::invalid_argument& e) {
        CHECK(Text(e.what()).find(expected) != Text::npos);
        return;
    }
    throw std::runtime_error("非法输入未被拒绝");
}

void lifecycle() {
    static_assert(!std::is_copy_constructible_v<Tree>);
    static_assert(std::is_nothrow_move_constructible_v<Tree>);
    Tree t;
    CHECK(!t.root() && !t.search(1) && !t.erase(1));
    CHECK(t.validate().valid && t.validate().blackHeight == 0 && t.validate().height == 0);
    CHECK(t.insert(0) && t.root()->color == "black" && t.root()->value == 0);
    CHECK(t.erase(0) && !t.root() && !t.size());
    t = build({2, 1, 3});
    Tree moved(std::move(t));
    CHECK(!t.size() && !t.root() && moved.size() == 3);
    t.insert(4);
    t = std::move(moved);
    CHECK(!moved.size() && !moved.root() && t.size() == 3);
    t.clear();
    CHECK(!t.size() && t.trace().empty() && t.validate().valid);
    RedBlackTree<double> floats;
    CHECK(floats.insert(1.25) && floats.search(1.25));
    invalid([&] { floats.insert(std::numeric_limits<double>::infinity()); });
    invalid([&] { floats.erase(std::numeric_limits<double>::quiet_NaN()); });
}

void rotations() {
    auto check = [](Tree t, std::vector<Text> expected) {
        const auto* r = t.root();
        CHECK(r->key == 20 && r->left->key == 10 && r->right->key == 30);
        const auto report = t.validate();
        CHECK(report.valid && report.height == 2 && report.blackHeight == 1);
        std::vector<Text> actual;
        for (const auto& step : t.trace()) {
            CHECK(!step.message.empty());
            if (step.type.find("rotate") == 0) actual.push_back(step.type);
        }
        CHECK(actual == expected);
    };
    check(build({30, 20, 10}), {"rotateRight"});
    check(build({10, 20, 30}), {"rotateLeft"});
    check(build({30, 10, 20}), {"rotateLeft", "rotateRight"});
    check(build({10, 30, 20}), {"rotateRight", "rotateLeft"});
    auto t = build({20, 10, 30, 5});
    CHECK(t.root()->left->color == "black" && t.root()->right->color == "black");
    CHECK(!t.insert(5, 55) && t.size() == 4);
    CHECK(t.search(5)->value == 55);
    std::vector<int> path;
    for (const auto& s : t.trace()) if (s.type == "compare") path.push_back(s.keys.at(0));
    CHECK(path == std::vector<int>({20, 10, 5}) && t.trace().back().type == "found");
    CHECK(!t.search(12) && t.trace().back().type == "miss");
}

void deletionAndMerge() {
    auto t = build({10, 5, 15, 20});
    CHECK(t.erase(5) && t.root()->key == 15 && t.trace().back().type == "rotateLeft");
    CHECK(!t.insert(20, 200) && t.erase(15));
    CHECK(t.validate().valid && t.search(20)->value == 200);
    auto source = build({15, 20, 25});
    const auto merged = t.merge(source);
    CHECK(merged.added == 2 && merged.updated == 1 && t.trace().back().type == "merge");
    CHECK(t.search(20)->value == 20 && t.erase(15) && source.search(15));
    const auto before = t.entries();
    CHECK(t.merge(t).updated == 3 && !t.merge(Tree{}).added);
    CHECK(t.entries() == before && t.validate().valid);
    RedBlackTree<int, Text> payload;
    payload.insert(3, "三");
    payload.insert(1, "一");
    payload.insert(4, "四");
    CHECK(payload.erase(3) && payload.search(4)->value == "四");
}

// 不能只靠被测对象自己的校验函数。逐节点比对标准容器，独立计算每条路径的黑高。
void verify(const Tree& t, const std::map<int, int>& reference) {
    int blackHeight = -1;
    std::size_t count = 0;
    auto visit = [&](auto&& self, const Tree::Node* node, const Tree::Node* parent,
                     int low, int high, int black) -> void {
        if (!node) {
            if (blackHeight == -1) blackHeight = black;
            CHECK(black == blackHeight);
            return;
        }
        ++count;
        CHECK(node->parent == parent && low < node->key && node->key < high);
        CHECK(reference.at(node->key) == node->value);
        CHECK(node->color == "red" || node->color == "black");
        if (!parent || parent->color == "red") CHECK(node->color == "black");
        black += node->color == "black";
        self(self, node->left, node, low, node->key, black);
        self(self, node->right, node, node->key, high, black);
    };
    visit(visit, t.root(), nullptr, -100, 100, 0);
    const auto result = t.validate();
    CHECK(result.valid && result.errors.empty() && result.size == count);
    CHECK(result.height <= 2 * std::log2(count + 1) && int(result.blackHeight) == blackHeight);
    CHECK(count == t.size() && count == reference.size());
}

void randomOperations() {
    std::mt19937 random(20261218);
    std::map<int, int> reference;
    Tree t;
    for (int i = 0; i < 5000; ++i) {
        int key = int(random() % 180) - 90;
        if (random() % 100 < 52) {
            CHECK(t.insert(key, i) == reference.insert_or_assign(key, i).second);
        } else {
            CHECK(t.erase(key) == (reference.erase(key) == 1));
        }
        verify(t, reference);
    }
    while (!reference.empty()) {
        CHECK(t.erase(reference.begin()->first));
        reference.erase(reference.begin());
        verify(t, reference);
    }
}

void dictionary() {
    Dictionary d;
    CHECK(d.insert("  Red-Black   Tree ", " 红黑树 ") && d.size() == 1);
    CHECK(d.search("RED-BLACK TREE")->value == "红黑树" && !d.search("red"));
    CHECK(d.insert("don't", "不要") && !d.insert("DON'T", "别"));
    CHECK(d.search("Don't")->value == "别" && d.erase("don't"));
    for (const auto word : {"", "   ", "123", "--", "-a", "a--b", "中文"}) {
        invalid([&] { d.insert(word, "无效"); });
    }
    invalid([&] { d.insert("empty", "   "); });
    d.clear();
    d.insert("Tree", "树木");
    d.insert("node", "节点");
    auto b = Dictionary::fromText("TREE 树\r\n\nedge 边\nred-black tree\t红黑树\n");
    const auto result = d.merge(b);
    CHECK(result.added == 2 && result.updated == 1 && d.trace().back().type == "merge");
    CHECK(b.erase("edge") && d.search("edge")->value == "边" && d.search("tree")->value == "树");
    CHECK(d.entries().front().first == "edge" && d.size() == 4 && d.validate().valid);
    const auto before = d.entries();
    invalid([&] { d.merge(Dictionary::fromText("box 盒子\ntree node\t")); }, "第 2 行");
    invalid([&] { d.merge(Dictionary::fromText("\nwrong123 非法")); }, "第 2 行");
    CHECK(d.entries() == before);
}

int main() {
    try {
        lifecycle();
        rotations();
        deletionAndMerge();
        randomOperations();
        dictionary();
        std::cout << "题 26：红黑树、词典和 5000 次随机增删测试通过。\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
