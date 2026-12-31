#pragma once
#include <algorithm>  // upper_bound、lower_bound 在有序数组里二分查找。
#include <cstddef>
#include <stdexcept>
#include <string>
#include <utility>    // move 把书和它的借阅记录一起移走，省去逐条复制。
#include <vector>

// B+ 树按书号索引图书，单独包含这个头文件就能建树，不依赖控制台或 Library。
// 从四阶树开始练习。依次插入 010、020、030、040 后，根会出现分隔键 030。
// B+ 树在右叶中仍保留 030 的完整记录。对照 b_tree.hpp，B 树会把 030 移到根。
// 建树示例
//   BPlusTree tree(4);                              // 内部节点最多有 4 个孩子。
//   tree.Insert({"010", "数据结构", "严蔚敏", 1, 1, {}});
//   Book* book = tree.Search("010");                // 查看记录的地址，查不到时为空。
//   tree.Delete("010");                             // 删除后不能再使用上面的地址。

// 一条登记对应借出的一本书。同一张书证可以有多条登记。
struct Loan {
    std::string card;  // 借书人的书证号，保留前导零。
    std::string due;   // 约定的归还日期，格式为 YYYY-MM-DD。
};

// 一种书只占叶子中的一个位置。例：共 3 本，借走 1 本，现存 2 本。
struct Book {
    std::string id;          // 书号，也是排序用的关键字。入树后不能直接改。
    std::string title;       // 书名
    std::string author;      // 作者
    int available;           // 在馆可借的册数
    int total;               // 总册数，始终等于 available 加上 loans 的条数。
    std::vector<Loan> loans; // 按借出顺序保存尚未归还的登记。
};

// 去掉 text 两端的空白，保留书名中间的空格。全是空白时返回空串。
inline std::string trimBookField(const std::string& text) {
    const char* spaces = " \t\r\n\f\v";                        // 要跳过的空白字符
    std::size_t first = text.find_first_not_of(spaces);      // 第一个有效字符
    if (first == std::string::npos) return "";
    std::size_t last = text.find_last_not_of(spaces);        // 最后一个有效字符
    return text.substr(first, last - first + 1);             // 长度要算上两个端点。
}

// 四阶树示例。键 30 是右边叶子的第一个书号，所以查 30 时向右走。
//                  <30>
//                 /    ╲
//          [10 20]  ->  [30 40]
struct BPlusNode {
    int id;                           // 打印用的节点编号，如 #3，和书号无关。
    bool leaf;                        // true 表示叶子，false 表示内部节点。
    BPlusNode* parent = nullptr;      // 向上找父节点，根没有父节点。
    BPlusNode* next = nullptr;        // 同层的下一片叶子，最右叶指向空。
    std::string minimum;              // 这棵子树最小的书号，供父节点更新分隔键。
    std::vector<std::string> keys;    // 叶子存书号，内部节点存分隔键。
    std::vector<Book> records;        // 只有叶子存放完整图书记录。
    std::vector<BPlusNode*> children; // 只有内部节点有孩子，按书号从小到大排。

    // 用编号 number 和节点类型 isLeaf 建立空节点。
    BPlusNode(int number, bool isLeaf) : id(number), leaf(isLeaf) {}

    // 检查是否过满或过少时，叶子数记录，内部节点数孩子。
    std::size_t count() const {
        return leaf ? records.size() : children.size();
    }

    // 根据当前记录或孩子重建本节点的键。孩子换了位置，也要认准新的父节点。
    void refresh() {
        keys.clear();
        if (leaf) {
            for (const Book& book : records) keys.push_back(book.id); // book 是当前这本书。
            minimum = keys.empty() ? "" : keys[0];                   // 空根没有最小书号。
            return;
        }

        minimum = children[0]->minimum; // 最左子树包含整棵子树的最小值。
        for (std::size_t i = 0; i < children.size(); ++i) { // i 是孩子下标。
            children[i]->parent = this;
            if (i > 0) keys.push_back(children[i]->minimum); // k 个孩子只需 k-1 个分隔键。
        }
    }
};

class BPlusTree {
    int nextId = 1;  // 下一个新节点的编号，合并后不重复使用旧编号。

public:
    const int order;                 // 阶数 M，内部节点最多有 M 个孩子。
    BPlusNode* root;                 // 空树也保留一片空叶子作为根。
    std::size_t size = 0;            // 不同书号的数量，增购同一本书不会增加它。
    std::vector<int> path;           // 记录查找路径，范围查询还会追加沿叶链读取的页号。
    std::vector<std::string> trace;  // 本次操作中发生的分裂、借位、合并等步骤。

    // 建立 m 阶空树。至少三阶，才能保证非根内部节点有两个或更多孩子。
    explicit BPlusTree(int m = 4) : order(m) {
        if (m < 3) throw std::invalid_argument("B+ 树的阶数至少为 3。");
        root = new BPlusNode(nextId++, true);
    }

    // 一棵树负责释放自己的节点，禁止直接复制根指针，避免两棵树重复释放。
    ~BPlusTree() { clear(root); }
    BPlusTree(const BPlusTree&) = delete;
    BPlusTree& operator=(const BPlusTree&) = delete;

    // 1. 按书号 id 查找。返回叶内记录的地址，没找到返回空指针。
    // 插入或删除会移动记录，下次使用时应重新查找。
    Book* Search(const std::string& id) {
        std::size_t pos;                       // 叶内第一个不小于 id 的下标
        BPlusNode* leaf = locate(id, pos);     // 唯一可能含有 id 的叶子
        if (pos == leaf->count() || leaf->keys[pos] != id) return nullptr;
        return &leaf->records[pos];
    }

    // 闭区间查书。只定位一次起点，再走叶链。path 也记录沿链读取的叶子。
    std::vector<Book> Range(const std::string& low, const std::string& high) {
        std::vector<Book> result;
        if (low > high) {
            path.clear();
            trace.clear();
            return result;
        }
        std::size_t pos;
        const BPlusNode* leaf = locate(low, pos);
        while (leaf) {
            for (; pos < leaf->records.size(); ++pos) {
                const Book& book = leaf->records[pos];
                if (book.id > high) return result;
                result.push_back(book);
                if (book.id == high) return result;
            }
            leaf = leaf->next;
            if (leaf) path.push_back(leaf->id);
            pos = 0;
        }
        return result;
    }

    // 2. 插入新书 book，返回它在树中的引用。同号增购由图书馆处理。
    Book& Insert(Book book) {
        book.id = trimBookField(book.id);
        if (book.id.empty()) throw std::invalid_argument("书号不能为空。");
        std::size_t pos;                           // 新书在叶内的插入位置
        BPlusNode* leaf = locate(book.id, pos);    // 接收新书的叶子
        if (pos < leaf->count() && leaf->keys[pos] == book.id)
            throw std::invalid_argument("树中已有该书号。");

        leaf->records.insert(leaf->records.begin() + pos, std::move(book));
        ++size;
        BPlusNode* node = leaf;  // 从叶子向上，逐层检查是否超出容量。
        while (node->count() > capacity(node)) {
            BPlusNode* right = split(node);  // 分裂后新建的右半边
            // 例：[10 20 30 40] 分成两半，40 的下标从 3 变成右叶的 1。
            if (node->leaf && pos >= node->count()) {
                pos -= node->count();
                leaf = right;
            }
            node = node->parent;  // 父节点多了一个孩子，也可能需要分裂。
        }
        refreshToRoot(node);
        return leaf->records[pos];
    }

    // 3. 删除书号 id。找不到时返回 false，找到后删除整条记录并恢复平衡。
    bool Delete(const std::string& id) {
        std::size_t pos;                    // 待删记录的下标
        BPlusNode* leaf = locate(id, pos);  // 待删记录所在的叶子
        if (pos == leaf->count() || leaf->keys[pos] != id) return false;
        leaf->records.erase(leaf->records.begin() + pos);
        --size;
        fixUnderflow(leaf);
        return true;
    }

    // 4. 升序遍历。只读叶子的记录，内部节点的分隔键不会重复输出。
    std::vector<Book> Ascend() const {
        std::vector<Book> result;  // 依次收集各叶的记录，返回一份独立的书目。
        const BPlusNode* leaf = firstLeaf();  // 当前读到的叶子
        while (leaf != nullptr) {
            for (const Book& book : leaf->records) result.push_back(book); // book 是当前记录。
            leaf = leaf->next;
        }
        return result;
    }

    // 从根一路走第 0 个孩子，找到叶链起点。打印叶链也用这条路径。
    const BPlusNode* firstLeaf() const {
        const BPlusNode* node = root;  // 当前访问的节点
        while (!node->leaf) node = node->children[0];
        return node;
    }

private:
    // 返回书号 id 应在的叶子。pos 用引用把叶内下标带回调用处。
    BPlusNode* locate(const std::string& id, std::size_t& pos) {
        path.clear();
        trace.clear();
        BPlusNode* node = root;  // 从根向下，每层只选一个孩子。
        while (!node->leaf) {
            path.push_back(node->id);
            const auto& keys = node->keys;  // 当前层的分隔键，例如 <30 | 50>。
            // upper_bound 找第一个 > id 的键。查 30 得下标 1，走中间孩子。
            std::size_t i = std::upper_bound(keys.begin(), keys.end(), id) - keys.begin();
            node = node->children[i];       // i 是要走的孩子下标。
        }
        path.push_back(node->id);
        const auto& ids = node->keys;       // 叶子里排好序的书号
        // lower_bound 找第一个 >= id 的位置。若全都更小，pos 就是末尾插入点。
        pos = std::lower_bound(ids.begin(), ids.end(), id) - ids.begin();
        return node;
    }

    // 返回节点 node 的容量。四阶树的叶子最多放 3 条记录，内部节点最多有 4 个孩子。
    std::size_t capacity(const BPlusNode* node) const {
        return node->leaf ? order - 1 : order;
    }

    // 非根节点 node 至少半满。整数除法先加 1，可以把奇数的一半向上取整。
    std::size_t lowerLimit(const BPlusNode* node) const {
        return (capacity(node) + 1) / 2;
    }

    // 从 node 逐层更新到根。即使没有分裂或合并，最小书号也可能改变。
    void refreshToRoot(BPlusNode* node) {
        while (node != nullptr) {
            node->refresh();
            node = node->parent;
        }
    }

    // 在父节点的孩子数组中找 node 的下标。只有非根节点才调用。
    std::size_t childIndex(const BPlusNode* node) const {
        std::size_t i = 0;  // 从最左孩子开始比较地址。
        while (node->parent->children[i] != node) ++i;
        return i;
    }

    // 把 from 从下标 start 起的所有项接到 to 末尾。分裂搬后半段，合并搬全部。
    void moveTail(BPlusNode* from, std::size_t start, BPlusNode* to) {
        for (std::size_t i = start; i < from->count(); ++i) {  // i 指向待搬的一项。
            if (from->leaf) to->records.push_back(std::move(from->records[i]));
            else to->children.push_back(from->children[i]);  // 整棵子树只需移动一个指针。
        }
        if (from->leaf) from->records.resize(start);
        else from->children.resize(start);
    }

    // 把过满的节点 left 分为左右两半，返回新右节点。原来的节点留在左边。
    BPlusNode* split(BPlusNode* left) {
        BPlusNode* right = new BPlusNode(nextId++, left->leaf); // 两边类型相同。
        std::size_t mid = (left->count() + 1) / 2;            // 5 项分成左 3、右 2。
        // 叶子搬图书记录，内部节点搬整棵子树。搬完后两边各自重建分隔键。
        moveTail(left, mid, right);
        if (left->leaf) {
            right->next = left->next;  // 先保存旧后继，再接入新叶，防止丢失后半条链。
            left->next = right;
        }
        left->refresh();
        right->refresh();
        trace.push_back("节点 #" + std::to_string(left->id) + " 分裂，右侧最小书号为 " +
                        right->minimum + "。");

        if (left == root) {
            root = new BPlusNode(nextId++, false);  // 原根没有父节点，新建一层。
            root->children.push_back(left);
            left->parent = root;
        }
        // 父节点只接收新孩子，分隔键稍后从右孩子的 minimum 复制，不从叶子删键。
        BPlusNode* parent = left->parent;        // 接收新孩子的父节点
        std::size_t pos = childIndex(left) + 1;  // 新孩子紧跟在左半边之后。
        parent->children.insert(parent->children.begin() + pos, right);
        right->parent = parent;
        return right;  // Insert 接着检查父节点，最后统一刷新上层分隔键。
    }

    // 例如 [010] 与 [030 040 050]，向右借后变为 [010 030] 与 [040 050]。
    // 父分隔键随之从 030 改为 040。这里不需要像 B 树那样把父键搬下来。
    // node 缺一项，向相邻兄弟 sibling 借。fromLeft 表示兄弟是否在左边。
    // 向左借最后一项，放到自己开头。向右借第一项，放到自己末尾。
    void borrowFrom(BPlusNode* node, BPlusNode* sibling, bool fromLeft) {
        std::size_t src = fromLeft ? sibling->count() - 1 : 0; // 兄弟中取出的位置
        std::size_t dst = fromLeft ? 0 : node->count();        // 自己接收的位置
        if (node->leaf) {
            node->records.insert(node->records.begin() + dst, std::move(sibling->records[src]));
            sibling->records.erase(sibling->records.begin() + src);
        } else {
            node->children.insert(node->children.begin() + dst, sibling->children[src]);
            sibling->children.erase(sibling->children.begin() + src);
        }
        sibling->refresh();  // 借出方的最小书号可能变化，借入方由 fixUnderflow 刷新。
        trace.push_back("节点 #" + std::to_string(node->id) + (fromLeft ? " 向左借" : " 向右借") +
                        (node->leaf ? "一条记录。" : "一棵子树。"));
    }

    // 例如 [010] 与 [030 040] 合并为 [010 030 040]。父键 030 只是索引，
    // 不需要再插入一次，否则书号就重复了。
    // 合并 parent 的两个相邻孩子。i 是左孩子下标，右孩子的内容全部移入左边。
    void merge(BPlusNode* parent, std::size_t i) {
        BPlusNode* left = parent->children[i];       // 合并后保留的节点
        BPlusNode* right = parent->children[i + 1];  // 内容搬空后释放的节点
        trace.push_back("节点 #" + std::to_string(right->id) + " 合并到 #" +
                        std::to_string(left->id) + "。");
        moveTail(right, 0, left);
        if (left->leaf) left->next = right->next;  // 叶链跳过将被释放的右叶。
        left->refresh();                            // 搬来的孩子也要改父指针。
        parent->children.erase(parent->children.begin() + i + 1);
        delete right;
    }

    // 删除后从 node 向上检查。能借就停，否则合并并检查少了一个孩子的父节点。
    void fixUnderflow(BPlusNode* node) {
        while (node != root && node->count() < lowerLimit(node)) {
            BPlusNode* parent = node->parent;   // 只向同一个父节点的孩子借。
            std::size_t i = childIndex(node);   // 当前节点在兄弟中的位置
            BPlusNode* left = i > 0 ? parent->children[i - 1] : nullptr;  // 左邻居
            BPlusNode* right = i + 1 < parent->count() ? parent->children[i + 1] : nullptr; // 右邻居

            if (left && left->count() > lowerLimit(left)) {
                borrowFrom(node, left, true);
                break;
            }
            if (right && right->count() > lowerLimit(right)) {
                borrowFrom(node, right, false);
                break;
            }
            merge(parent, left ? i - 1 : i);  // 有左邻就并入左邻，否则吸收右邻。
            node = parent;                    // 原节点可能已被释放，只继续访问父节点。
        }
        refreshToRoot(node);
        if (!root->leaf && root->count() == 1) {
            BPlusNode* oldRoot = root;   // 旧根只起转发作用，可以去掉这一层。
            root = oldRoot->children[0];
            root->parent = nullptr;
            delete oldRoot;
            trace.push_back("根只剩一个孩子，提升它成为新根。");
        }
    }

    // 释放以 node 为根的子树。先释放孩子再释放父节点，不能沿 parent 或 next 重复走。
    void clear(BPlusNode* node) {
        for (BPlusNode* child : node->children) clear(child);  // child 是一棵直接子树的根。
        delete node;
    }
};
