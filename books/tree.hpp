#pragma once

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

struct Loan {
    std::string card; // 书证号
    std::string due;  // 应还日期
};

struct Book {
    std::string id, title, author;
    int available, total;
    std::vector<Loan> loans;
};

inline std::string trimBookField(const std::string& text) {
    const char* spaces = " \t\r\n\f\v";
    auto first = text.find_first_not_of(spaces);
    if (first == std::string::npos) return {};
    return text.substr(first, text.find_last_not_of(spaces) - first + 1);
}

struct BPlusNode {
    int id; // 仅供展示的节点编号，不是书号
    bool leaf;
    BPlusNode* parent = nullptr;
    BPlusNode* next = nullptr; // 仅叶节点使用
    std::string minimum;       // 本子树的最小书号
    std::vector<std::string> keys;
    std::vector<Book> records;
    std::vector<std::unique_ptr<BPlusNode>> children;

    BPlusNode(int number, bool isLeaf) : id(number), leaf(isLeaf) {}

    // 叶子数记录，内部节点数孩子。两者不要都用 keys.size()！
    std::size_t count() const {
        return leaf ? records.size() : children.size();
    }

    // 只根据本层记录或直接孩子重建索引，避免每次修改后遍历整棵树。
    void refresh() {
        keys.clear();
        if (leaf) {
            for (const Book& book : records) keys.push_back(book.id);
            minimum = keys.empty() ? "" : keys.front();
        } else {
            minimum = children.front()->minimum;
            for (std::size_t i = 0; i < children.size(); ++i) {
                children[i]->parent = this; // 分裂、借位、合并时孩子可能换了父亲
                if (i > 0) keys.push_back(children[i]->minimum);
            }
        }
    }
};

class BPlusTree {
public:
    int order;
    std::unique_ptr<BPlusNode> root;
    std::size_t size = 0; // 书目种数
    std::vector<int> path;
    std::vector<std::string> trace;

    explicit BPlusTree(int m = 4) : order(m) {
        if (m < 3) throw std::invalid_argument("B+ 树的阶数至少为 3。");
        root = makeNode(true);
    }

    Book* Search(const std::string& id) {
        auto [leaf, pos] = locate(id);
        if (pos == leaf->count() || leaf->keys[pos] != id) {
            trace.push_back("叶中没有该书号。");
            return nullptr;
        }
        trace.push_back("在叶中找到书号 " + id + "。");
        return &leaf->records[pos];
    }

    Book& Insert(Book book) {
        book.id = trimBookField(book.id);
        if (book.id.empty()) throw std::invalid_argument("书号不能为空。");
        auto [leaf, pos] = locate(book.id);
        if (pos < leaf->count() && leaf->keys[pos] == book.id)
            throw std::invalid_argument("树中已有该书号。");

        trace.push_back("在叶中插入书号 " + book.id + "。");
        leaf->records.insert(leaf->records.begin() + pos, std::move(book));
        ++size;
        leaf->refresh();

        // 先处理叶分裂，记住刚插入的书去了哪一边。
        BPlusNode* node = leaf;
        if (leaf->count() > capacity(leaf)) {
            BPlusNode* right = split(leaf);
            if (pos >= leaf->count()) {
                pos -= leaf->count();
                leaf = right;
            }
            node = node->parent;
            while (node->count() > capacity(node)) {
                split(node);
                node = node->parent;
            }
        }
        refreshToRoot(node);
        return leaf->records[pos];
    }

    std::optional<Book> Delete(const std::string& id) {
        auto [leaf, pos] = locate(id);
        if (pos == leaf->count() || leaf->keys[pos] != id) {
            trace.push_back("没有找到要删除的书号。");
            return std::nullopt;
        }
        trace.push_back("从叶中删除书号 " + id + "。");
        Book removed = std::move(leaf->records[pos]);
        leaf->records.erase(leaf->records.begin() + pos);
        --size;
        leaf->refresh();
        fixUnderflow(leaf);
        return removed;
    }

    std::vector<Book> Ascend() const {
        std::vector<Book> result;
        result.reserve(size);
        const BPlusNode* leaf = root.get();
        while (!leaf->leaf) leaf = leaf->children.front().get();
        for (; leaf; leaf = leaf->next)
            result.insert(result.end(), leaf->records.begin(), leaf->records.end());
        return result;
    }

private:
    int nextId = 1;

    std::unique_ptr<BPlusNode> makeNode(bool leaf) {
        return std::make_unique<BPlusNode>(nextId++, leaf);
    }

    std::size_t capacity(const BPlusNode* node) const {
        return node->leaf ? order - 1 : order;
    }

    std::size_t lowerLimit(const BPlusNode* node) const {
        return (capacity(node) + 1) / 2;
    }

    // 返回目标叶和叶中第一个 >= id 的位置。查找、插入、删除共用。
    std::pair<BPlusNode*, std::size_t> locate(const std::string& id) {
        path.clear();
        trace.clear();
        BPlusNode* node = root.get();
        while (!node->leaf) {
            path.push_back(node->id);
            const auto& keys = node->keys;
            // 分隔键是右孩子的最小值，因此相等也往右走。
            auto it = std::upper_bound(keys.begin(), keys.end(), id);
            node = node->children[it - keys.begin()].get();
        }
        path.push_back(node->id);
        auto it = std::lower_bound(node->keys.begin(), node->keys.end(), id);
        return {node, it - node->keys.begin()};
    }

    static void refreshToRoot(BPlusNode* node) {
        for (; node; node = node->parent) node->refresh();
    }

    static std::size_t childIndex(const BPlusNode* node) {
        const auto& siblings = node->parent->children;
        std::size_t i = 0;
        while (siblings[i].get() != node) ++i;
        return i;
    }

    // 分裂时把后半段移到新节点；合并时从 0 开始，移动整个右节点。
    template<class T>
    static void appendSuffix(std::vector<T>& from, std::size_t start, std::vector<T>& to) {
        auto first = from.begin() + start;
        std::move(first, from.end(), std::back_inserter(to));
        from.erase(first, from.end());
    }

    BPlusNode* split(BPlusNode* left) {
        auto right = makeNode(left->leaf);
        std::size_t mid = (left->count() + 1) / 2;
        if (left->leaf) {
            appendSuffix(left->records, mid, right->records);
            right->next = left->next;
            left->next = right.get();
        } else {
            appendSuffix(left->children, mid, right->children);
        }
        left->refresh();
        right->refresh();
        trace.push_back("节点 #" + std::to_string(left->id) + " 分裂，新右节点 #" +
                        std::to_string(right->id) + " 的最小书号为 " + right->minimum + "。");

        if (left == root.get()) {
            auto newRoot = makeNode(false);
            newRoot->children.push_back(std::move(root));
            root = std::move(newRoot);
            left->parent = root.get();
            trace.push_back("原根分裂，建立新根。");
        }
        auto& siblings = left->parent->children;
        std::size_t pos = childIndex(left) + 1;
        BPlusNode* result = right.get();
        siblings.insert(siblings.begin() + pos, std::move(right));
        left->parent->refresh();
        return result;
    }

    // 相邻兄弟之间只移动边界项，以保持左右两边整体有序。
    template<class T>
    static void borrowOne(std::vector<T>& source, std::vector<T>& target, bool fromLeft) {
        if (fromLeft) {
            target.insert(target.begin(), std::move(source.back()));
            source.pop_back();
        } else {
            target.push_back(std::move(source.front()));
            source.erase(source.begin());
        }
    }

    void borrowFrom(BPlusNode* node, BPlusNode* sibling, bool fromLeft) {
        if (node->leaf) borrowOne(sibling->records, node->records, fromLeft);
        else borrowOne(sibling->children, node->children, fromLeft);
        sibling->refresh();
        node->refresh();
        trace.push_back("节点 #" + std::to_string(node->id) + (fromLeft ? " 向左借" : " 向右借") +
                        (node->leaf ? "一条记录。" : "一棵子树。"));
    }

    void merge(BPlusNode* parent, std::size_t leftIndex) {
        BPlusNode* left = parent->children[leftIndex].get();
        BPlusNode* right = parent->children[leftIndex + 1].get();
        trace.push_back("节点 #" + std::to_string(right->id) + " 合并到 #" +
                        std::to_string(left->id) + "。");
        if (left->leaf) {
            appendSuffix(right->records, 0, left->records);
            left->next = right->next;
        } else {
            appendSuffix(right->children, 0, left->children);
        }
        left->refresh();
        parent->children.erase(parent->children.begin() + leftIndex + 1);
        parent->refresh();
    }

    void fixUnderflow(BPlusNode* node) {
        while (node != root.get() && node->count() < lowerLimit(node)) {
            BPlusNode* parent = node->parent;
            auto& siblings = parent->children;
            std::size_t i = childIndex(node);
            BPlusNode* left = i > 0 ? siblings[i - 1].get() : nullptr;
            BPlusNode* right = i + 1 < siblings.size() ? siblings[i + 1].get() : nullptr;
            if (left && left->count() > lowerLimit(left)) {
                borrowFrom(node, left, true);
                break;
            }
            if (right && right->count() > lowerLimit(right)) {
                borrowFrom(node, right, false);
                break;
            }
            // 借不到就合并。这可能使父节点下溢，继续向上检查。
            merge(parent, left ? i - 1 : i);
            node = parent;
        }
        // 即使没有下溢，删除最小书号后也要更新祖先的分隔键。
        refreshToRoot(node);
        if (!root->leaf && root->count() == 1) {
            auto child = std::move(root->children.front());
            root = std::move(child);
            root->parent = nullptr;
            trace.push_back("根只剩一个孩子，提升它成为新根。");
        }
    }
};
