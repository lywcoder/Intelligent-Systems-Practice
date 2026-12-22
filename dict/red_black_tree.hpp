#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

// Key 决定搜索方向，Value 只是随键一起保存的内容。空指针表示黑色 NIL。
template<class Key, class Value = Key>
class RedBlackTree {
    static constexpr std::string_view RED = "red";
    static constexpr std::string_view BLACK = "black";

public:
    struct Node {
        Key key;
        Value value;
        std::string_view color = RED;
        Node* left = nullptr;
        Node* right = nullptr;
        Node* parent = nullptr;
    };

    struct Step {
        std::string type;
        std::string message;
        std::vector<Key> keys;  // 保存键的副本，删除节点后记录仍有效
    };

    struct Report {
        bool valid = true;
        std::size_t size = 0, height = 0, blackHeight = 0;
        std::vector<std::string> errors;
    };

    struct MergeResult {
        std::size_t added = 0, updated = 0;
    };

    RedBlackTree() = default;
    ~RedBlackTree() { clear(); }

    // 整棵树独占节点。普通浅拷贝会导致同一批节点被释放两次。
    RedBlackTree(const RedBlackTree&) = delete;
    RedBlackTree& operator=(const RedBlackTree&) = delete;

    RedBlackTree(RedBlackTree&& other) noexcept {
        *this = std::move(other);
    }

    RedBlackTree& operator=(RedBlackTree&& other) noexcept {
        if (this != &other) {
            clear();
            root_ = std::exchange(other.root_, nullptr);
            size_ = std::exchange(other.size_, 0);
            steps_.swap(other.steps_);
        }
        return *this;
    }

    const Node* root() const { return root_; }
    std::size_t size() const { return size_; }
    const std::vector<Step>& trace() const { return steps_; }

    void clear() {
        destroy(root_);
        root_ = nullptr;
        size_ = 0;
        steps_.clear();
    }

    const Node* search(const Key& key) {
        steps_.clear();
        Node* parent = nullptr;
        Node* node = locate(key, parent);
        if (node) steps_.push_back({"found", "找到目标", {key}});
        else steps_.push_back({"miss", "到达空叶，未找到", {key}});
        return node;
    }

    bool insert(const Key& key) { return insert(key, key); }

    bool insert(const Key& key, const Value& value) {
        steps_.clear();
        return put(key, value);
    }

    bool erase(const Key& key) {
        steps_.clear();
        Node* parent = nullptr;
        Node* target = locate(key, parent);
        if (!target) {
            steps_.push_back({"miss", "未找到，不删除", {key}});
            return false;
        }

        // 两个孩子：用右子树中最小的键值对填补目标位置，接着摘除后继。
        // 后继不可能有左孩子，所以剩下的所有情况都只需接回一个孩子。
        if (target->left && target->right) {
            Node* next = target->right;
            while (next->left) next = next->left;
            steps_.push_back({"successor", "用中序后继替换目标的键和值", {key, next->key}});
            target->key = next->key;
            target->value = next->value;
            target = next;
        }

        Node* child = target->left ? target->left : target->right;
        parent = target->parent;  // child 可能是 NIL，不能靠 child 找父节点
        bool lostBlack = !isRed(target);
        steps_.push_back({"erase", lostBlack ? "摘下黑节点" : "摘下红节点", {target->key}});
        replace(target, child);
        delete target;
        --size_;
        if (lostBlack) fixDelete(child, parent);
        return true;
    }

    std::vector<std::pair<Key, Value>> entries() const {
        std::vector<std::pair<Key, Value>> result;
        result.reserve(size_);
        inorder(root_, result);
        return result;
    }

    MergeResult merge(const RedBlackTree& source) {
        steps_.clear();
        MergeResult result;
        // 先得到独立快照，即使 source 就是自己也不会边遍历边修改。
        for (const auto& entry : source.entries()) {
            if (put(entry.first, entry.second)) ++result.added;
            else ++result.updated;
        }
        steps_.push_back({"merge", "合并完成：新增 " + std::to_string(result.added)
                          + "，覆盖 " + std::to_string(result.updated), {}});
        return result;
    }

    Report validate() const {
        Report report;
        if (isRed(root_)) report.errors.push_back("根不是黑色");
        report.blackHeight = inspect(root_, nullptr, nullptr, nullptr, 1, report);
        if (report.size != size_) report.errors.push_back("节点总数不匹配");
        report.valid = report.errors.empty();
        return report;
    }

private:
    Node* root_ = nullptr;
    std::size_t size_ = 0;
    std::vector<Step> steps_;

    static bool isRed(const Node* node) { return node && node->color == RED; }

    void paint(Node* node, std::string_view color) {
        if (!node || node->color == color) return;
        node->color = color;
        steps_.push_back({"recolor", color == BLACK ? "染黑" : "染红", {node->key}});
    }

    // 查找、插入、删除共用一次下降。找不到时 parent 是最后访问的节点。
    Node* locate(const Key& key, Node*& parent) {
        if constexpr (std::is_floating_point_v<Key>) {
            if (!std::isfinite(key)) throw std::invalid_argument("键必须是有限数");
        }
        Node* node = root_;
        while (node) {
            parent = node;
            if (key < node->key) {
                steps_.push_back({"compare", "目标更小，向左", {node->key}});
                node = node->left;
            } else if (node->key < key) {
                steps_.push_back({"compare", "目标更大，向右", {node->key}});
                node = node->right;
            } else {
                steps_.push_back({"compare", "键相等", {node->key}});
                return node;
            }
        }
        return nullptr;
    }

    bool put(const Key& key, const Value& value) {
        Node* parent = nullptr;
        Node* existing = locate(key, parent);
        if (existing) {
            existing->value = value;
            steps_.push_back({"update", "已有此键，覆盖值", {key}});
            return false;
        }
        Node* node = new Node{key, value};
        node->parent = parent;
        if (!parent) root_ = node;
        else if (key < parent->key) parent->left = node;
        else parent->right = node;
        ++size_;
        steps_.push_back({"insert", "插入红节点", {key}});
        fixInsert(node);
        return true;
    }

    // 只处理子树与上一级的连接，子树内部的孩子关系由调用者处理。
    void replace(Node* oldRoot, Node* newRoot) {
        Node* parent = oldRoot->parent;
        if (!parent) root_ = newRoot;
        else if (oldRoot == parent->left) parent->left = newRoot;
        else parent->right = newRoot;
        if (newRoot) newRoot->parent = parent;
    }

    void rotateLeft(Node* x) {
        Node* y = x->right;
        x->right = y->left;  // 夹在 x、y 之间的子树换到 x 的右侧
        if (x->right) x->right->parent = x;
        replace(x, y);
        y->left = x;
        x->parent = y;
        steps_.push_back({"rotateLeft", "左旋（支点、新子树根）", {x->key, y->key}});
    }

    void rotateRight(Node* x) {
        Node* y = x->left;
        x->left = y->right;
        if (x->left) x->left->parent = x;
        replace(x, y);
        y->right = x;
        x->parent = y;
        steps_.push_back({"rotateRight", "右旋（支点、新子树根）", {x->key, y->key}});
    }

    void fixInsert(Node* node) {
        while (isRed(node->parent)) {
            Node* parent = node->parent;
            Node* grand = parent->parent;  // 根为黑色，红色的父节点一定有父亲
            bool parentLeft = parent == grand->left;
            Node* uncle = parentLeft ? grand->right : grand->left;
            if (isRed(uncle)) {
                // 叔红：祖父的黑色下移，新的红红冲突只可能发生在祖父上方。
                paint(parent, BLACK);
                paint(uncle, BLACK);
                paint(grand, RED);
                node = grand;
                continue;
            }
            // 叔黑：先把折线转为直线，再提起中间节点。
            if (parentLeft && node == parent->right) {
                rotateLeft(parent);
                parent = node;
            } else if (!parentLeft && node == parent->left) {
                rotateRight(parent);
                parent = node;
            }
            paint(parent, BLACK);
            paint(grand, RED);
            if (parentLeft) rotateRight(grand);
            else rotateLeft(grand);
            break;
        }
        paint(root_, BLACK);
    }

    void fixDelete(Node* gap, Node* parent) {
        while (gap != root_ && !isRed(gap)) {
            // 此时缺口侧少一个黑节点，另一侧原本黑高更大，兄弟不可能为 NIL。
            bool left = gap == parent->left;
            Node* sibling = left ? parent->right : parent->left;
            if (isRed(sibling)) {
                // 1. 红兄弟上升，换成黑兄弟。
                paint(sibling, BLACK);
                paint(parent, RED);
                if (left) rotateLeft(parent);
                else rotateRight(parent);
                sibling = left ? parent->right : parent->left;
            }

            Node* nearChild = left ? sibling->left : sibling->right;
            Node* farChild = left ? sibling->right : sibling->left;
            if (!isRed(nearChild) && !isRed(farChild)) {
                // 2. 两侄都黑：兄弟一侧也减去一个黑节点，缺口上移。
                paint(sibling, RED);
                gap = parent;
                parent = gap->parent;
                continue;
            }
            if (!isRed(farChild)) {
                // 3. 只有近侄红：旋转后，原兄弟就成了红色远侄。
                paint(nearChild, BLACK);
                paint(sibling, RED);
                if (left) rotateRight(sibling);
                else rotateLeft(sibling);
                farChild = sibling;
                sibling = nearChild;
            }
            // 4. 远侄红：兄弟接替父的位置，父和远侄都变黑，缺口消失。
            paint(sibling, parent->color);
            paint(parent, BLACK);
            paint(farChild, BLACK);
            if (left) rotateLeft(parent);
            else rotateRight(parent);
            return;
        }
        paint(gap, BLACK);  // 红孩子补黑，或缺口已到根
    }

    static void destroy(Node* node) {
        if (!node) return;
        destroy(node->left);
        destroy(node->right);
        delete node;
    }

    static void inorder(const Node* node, std::vector<std::pair<Key, Value>>& output) {
        if (!node) return;
        inorder(node->left, output);
        output.emplace_back(node->key, node->value);
        inorder(node->right, output);
    }

    // 传入祖先限定的开区间，返回子树黑高；NIL 不计入黑高。
    static std::size_t inspect(const Node* node, const Node* parent,
                               const Key* low, const Key* high,
                               std::size_t depth, Report& report) {
        if (!node) return 0;
        if (node->parent != parent) {
            report.errors.push_back("父指针错误");
            return 0;
        }
        ++report.size;
        report.height = std::max(report.height, depth);
        if ((low && !(*low < node->key)) || (high && !(node->key < *high)))
            report.errors.push_back("键不在祖先限定的范围内");
        if (node->color != RED && node->color != BLACK)
            report.errors.push_back("颜色非法");
        if (isRed(node) && isRed(parent))
            report.errors.push_back("相邻红节点");
        auto left = inspect(node->left, node, low, &node->key, depth + 1, report);
        auto right = inspect(node->right, node, &node->key, high, depth + 1, report);
        if (left != right) report.errors.push_back("左右子树黑高不等");
        return left + (node->color == BLACK ? 1 : 0);
    }
};
