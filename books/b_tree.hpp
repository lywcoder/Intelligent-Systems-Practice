#pragma once
#include <algorithm>  // lower_bound 在当前节点中二分查找。
#include <cstddef>
#include <stdexcept>
#include <string>
#include <vector>

// B 树练习只存书号。与图书程序一样，书号按字符串比较，请统一位数。
// 四阶树依次插入 010、020、030、040，取下标 2 的 030 上移。
//                 [030]             查到 030 就可以停在根。
//                /     ╲
//       [010 | 020]    [040]        叶子不再保存 030。
struct BTreeNode {
    std::vector<std::string> keys;     // 节点里的书号，从小到大排列，整棵树中各出现一次。
    std::vector<BTreeNode*> children;  // 叶子没有孩子。内部节点有 k 个键、k+1 个孩子。

    // 是否已经到达叶子。用孩子数组判断，省去额外维护一个标志。
    bool isLeaf() const { return children.empty(); }

    // 返回第一个不小于 id 的键下标。比所有键都大时返回键数。
    // 例如 [020 | 050] 中查 030 得到 1，应走下标 1 的中间孩子。
    std::size_t position(const std::string& id) const {
        return std::lower_bound(keys.begin(), keys.end(), id) - keys.begin();
    }
};

class BTree {
public:
    const std::size_t order;  // 阶数 M。每个节点最多 M-1 个键，最多 M 个孩子。
    BTreeNode* root;          // 树空时保留一个没有键的根，便于插入第一条数据。

    // 建立 m 阶空树，默认与网页的四阶 B+ 树对照学习。
    explicit BTree(int m = 4) : order(m) {
        if (m < 3) throw std::invalid_argument("B 树的阶数至少为 3。");
        root = new BTreeNode;
    }

    // 整棵树负责释放节点。禁止浅拷贝，避免两棵树共用同一个根并重复释放。
    ~BTree() { clear(root); }
    BTree(const BTree&) = delete;
    BTree& operator=(const BTree&) = delete;

    // 1. 查找书号 id。任何一层命中都返回 true，直到叶子还没找到才返回 false。
    bool Search(const std::string& id) const {
        const BTreeNode* node = root;  // 当前检查的节点
        while (true) {
            std::size_t i = node->position(id);  // 候选键下标，也是未命中时要走的孩子下标。
            if (i < node->keys.size() && node->keys[i] == id) return true;
            if (node->isLeaf()) return false;
            node = node->children[i];
        }
    }

    // 2. 插入书号 id。空串或重复书号返回 false，成功返回 true。
    bool Insert(const std::string& id) {
        if (id.empty() || !insertInto(root, id)) return false;
        if (root->keys.size() == order) {        // 根也满溢了，只有此时树高才增加。
            BTreeNode* oldRoot = root;           // 先把旧根作为新根的唯一孩子。
            root = new BTreeNode;
            root->children.push_back(oldRoot);
            split(root, 0);                     // 旧根的中间键上移，成为新根的第一个键。
        }
        return true;
    }

    // 3. 删除书号 id。不存在时返回 false。按值传入，删除时书号副本仍然有效。
    bool Delete(std::string id) {
        if (!eraseFrom(root, id)) return false;
        if (root->keys.empty() && !root->isLeaf()) {
            BTreeNode* oldRoot = root;     // 内部根没有键，只剩一个孩子，树高减一。
            root = oldRoot->children[0];
            delete oldRoot;               // 此时只释放旧根，孩子仍然属于这棵树。
        }
        return true;
    }

    // 只访问与闭区间交叠的孩子，内部键也要输出。
    std::vector<std::string> Range(const std::string& low, const std::string& high) const {
        std::vector<std::string> result;
        if (low <= high) collectRange(root, low, high, result);
        return result;
    }

    // 4. 升序遍历。B 树的内部键也是数据，按“孩子、键、孩子”的顺序访问。
    std::vector<std::string> Ascend() const {
        std::vector<std::string> result;  // 保存所有书号，每个书号只加入一次。
        visit(root, result);
        return result;
    }

private:
    void collectRange(const BTreeNode* node, const std::string& low,
                      const std::string& high, std::vector<std::string>& result) const {
        std::size_t i = node->position(low);
        // 等于下界的键左侧全都更小，可以直接跳过。
        if (!node->isLeaf() && (i == node->keys.size() || node->keys[i] != low))
            collectRange(node->children[i], low, high, result);
        for (; i < node->keys.size() && node->keys[i] <= high; ++i) {
            result.push_back(node->keys[i]);
            if (node->keys[i] == high) break;
            if (!node->isLeaf()) collectRange(node->children[i + 1], low, high, result);
        }
    }

    // 把 id 插入以 node 为根的子树。下降时选位置，递归返回时修复过满的孩子。
    bool insertInto(BTreeNode* node, const std::string& id) {
        std::size_t i = node->position(id);  // 在本节点中查找或插入的位置
        if (i < node->keys.size() && node->keys[i] == id) return false;
        if (node->isLeaf()) {
            node->keys.insert(node->keys.begin() + i, id);
        } else {
            if (!insertInto(node->children[i], id)) return false;
            if (node->children[i]->keys.size() == order) split(node, i);
        }
        return true;
    }

    // 将 parent 的第 i 个孩子分裂。中间键上移后，左右两边都不再保留它。
    void split(BTreeNode* parent, std::size_t i) {
        BTreeNode* left = parent->children[i];   // 旧节点保留左半边。
        BTreeNode* right = new BTreeNode;        // 新节点接收右半边。
        std::size_t mid = left->keys.size() / 2; // 中间键的下标，从 0 开始。

        parent->keys.insert(parent->keys.begin() + i, left->keys[mid]);
        parent->children.insert(parent->children.begin() + i + 1, right);
        right->keys.assign(left->keys.begin() + mid + 1, left->keys.end());
        left->keys.resize(mid);  // 下标 0 到 mid-1 留在左边。
        if (!left->isLeaf()) {
            // 左边保留 mid 个键，就要保留 mid+1 个孩子。其余孩子交给右边。
            right->children.assign(left->children.begin() + mid + 1, left->children.end());
            left->children.resize(mid + 1);
        }
    }

    // 在 node 的子树删除 id。内部键先用前驱替换，实际删键总在叶子中发生。
    bool eraseFrom(BTreeNode* node, const std::string& id) {
        std::size_t i = node->position(id);  // 目标键的位置，或继续往下查的孩子下标
        bool found = i < node->keys.size() && node->keys[i] == id; // 本层是否命中
        if (node->isLeaf()) {
            if (!found) return false;
            node->keys.erase(node->keys.begin() + i);
            return true;
        }

        BTreeNode* child = node->children[i]; // 命中时，这是目标键左边的子树。
        if (found) {
            BTreeNode* last = child;  // 从左子树一路向右，找到小于 id 的最大书号。
            while (!last->isLeaf()) last = last->children.back();
            node->keys[i] = last->keys.back();
            eraseFrom(child, node->keys[i]);  // 清掉前驱原来所在的那份记录。
        } else if (!eraseFrom(child, id)) {
            return false;  // 整棵子树没有这个书号，无需调整。
        }

        // 非根最少有 ceil(M/2)-1 个键，整数除法写成 (M-1)/2，奇偶阶都成立。
        if (child->keys.size() < (order - 1) / 2) fixUnderflow(node, i);
        return true;
    }

    // parent 的第 i 个孩子缺一个键。借位时父键下移，兄弟的边界键上移补位。
    void fixUnderflow(BTreeNode* parent, std::size_t i) {
        BTreeNode* node = parent->children[i]; // 当前缺键的节点
        BTreeNode* left = i > 0 ? parent->children[i - 1] : nullptr; // 同父的左兄弟
        BTreeNode* right = i < parent->keys.size() ? parent->children[i + 1] : nullptr; // 右兄弟
        std::size_t minimum = (order - 1) / 2; // 借出后兄弟至少要保留这么多键。

        if (left && left->keys.size() > minimum) {
            node->keys.insert(node->keys.begin(), parent->keys[i - 1]); // 父键小于本节点所有键。
            parent->keys[i - 1] = left->keys.back();
            left->keys.pop_back();
            if (!left->isLeaf()) {  // 左兄弟最右边的孩子也要跟着换位置。
                node->children.insert(node->children.begin(), left->children.back());
                left->children.pop_back();
            }
        } else if (right && right->keys.size() > minimum) {
            node->keys.push_back(parent->keys[i]);  // 父键大于本节点所有键。
            parent->keys[i] = right->keys.front();
            right->keys.erase(right->keys.begin());
            if (!right->isLeaf()) { // 右兄弟最左边的孩子成为自己的最右孩子。
                node->children.push_back(right->children.front());
                right->children.erase(right->children.begin());
            }
        } else {
            merge(parent, left ? i - 1 : i);  // 两边都借不到，优先与左兄弟合并。
        }
    }

    // 合并 parent 下标 i 和 i+1 的两个孩子。夹在它们中间的父键必须一起放进来。
    void merge(BTreeNode* parent, std::size_t i) {
        BTreeNode* left = parent->children[i];      // 保留左节点
        BTreeNode* right = parent->children[i + 1]; // 搬完内容后释放右节点
        left->keys.push_back(parent->keys[i]);
        left->keys.insert(left->keys.end(), right->keys.begin(), right->keys.end());
        left->children.insert(left->children.end(), right->children.begin(), right->children.end());
        parent->keys.erase(parent->keys.begin() + i);
        parent->children.erase(parent->children.begin() + i + 1);
        delete right;  // 右节点里的孩子已交给左节点，不能把那些子树也删掉。
    }

    // 把 node 子树中的书号按序追加到 result。最后一个孩子的右边没有键，单独访问。
    void visit(const BTreeNode* node, std::vector<std::string>& result) const {
        for (std::size_t i = 0; i < node->keys.size(); ++i) { // i 是当前键及其左侧孩子的下标。
            if (!node->isLeaf()) visit(node->children[i], result);
            result.push_back(node->keys[i]);
        }
        if (!node->isLeaf()) visit(node->children.back(), result);
    }

    // 后序释放以 node 为根的子树。先删除各个孩子，再删除保存孩子地址的父节点。
    void clear(BTreeNode* node) {
        for (BTreeNode* child : node->children) clear(child); // child 逐个指向直接孩子。
        delete node;
    }
};
