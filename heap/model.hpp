#pragma once         // 同一个程序文件里，这份头文件只需读一次。
#include <utility>

// 先看 Node 和 roots，再按 link → addTree → insert 的顺序读。
// 试着在纸上依次插入 7、18、12、25，最后会得到一棵 B2：
//
//         7           7 的第一个孩子是 12，从 7 沿 child 走到 12。
//       /   \         12 的下一个兄弟是 18，从 12 沿 sibling 走到 18。
//      12    18       12 和 18 的 parent 都指向 7。
//      |
//      25             25 是 12 的孩子，所以 从 25 沿 parent 回到 12。

// 本例约定堆中各键互不重复，直接用键值找到节点。上浮时只交换键值。
struct Node {
    int key;                   // 键值，决定大小。小根堆要求父亲的键值不大于孩子的键值。
    int degree = 0;            // 阶数，等于直接孩子的个数。上图中 7 的阶数是 2。
    Node* parent = nullptr;    // 向上找父亲。nullptr 表示没有父亲，也就是树根。
    Node* child = nullptr;     // 向下找第一个孩子。没有孩子时就是叶子。
    Node* sibling = nullptr;   // 向右找下一个兄弟。沿着它走就能看完同一位父亲的所有孩子。
};

const int LEVELS = 64;  // 根表留 64 格，从 B0 到 B63。每升一阶，树的节点数翻倍。

// 一个二项堆由多棵树组成。每一阶最多放一棵树，空格用 nullptr 表示。
// 例如网页刚打开时，堆 A 有 13 = 1 + 4 + 8 个节点，根表的前几格如下：
//   下标 k       0     1     2     3     4
//   根的键值    11     空     8     3     空
//   树中节点数   1     0     4     8     0
struct BinomialHeap {
    Node* roots[LEVELS] = {};  // roots[k] 存 Bk 的根。{} 让所有格子一开始都为空。
    long long count = 0;       // 所有树的节点总数。上面的例子里有 3 棵树，count 是 13。

    // 1. 链接两棵同阶树。a 和 b 是两棵树的根，返回合并后的根。
    // 例如 7 带着 18，12 带着 25。只比较 7 和 12，因为各自的根已经最小。
    Node* link(Node* a, Node* b) {
        if (a->key > b->key) {
            std::swap(a, b);        // 交换两个指针，让 a 始终指向较小的根。
        }
        b->parent = a;              // 12 认 7 为父亲。原来 12 下面的 25 仍跟着它。
        b->sibling = a->child;      // 先让 12 指向原来的第一个孩子 18，避免丢掉 18。
        a->child = b;               // 再把 12 放到孩子链的最前面。
        a->degree++;                // 7 多了一个直接孩子，两棵 B1 合成了一棵 B2。
        return a;
    }

    // 2. 把一整棵树放进根表。tree 是准备放入的树根。
    // 和二进制加法一样，当前格已满就合成更大的一棵树，向高一格进位。
    void addTree(Node* tree) {
        int k = tree->degree;       // 从这棵树自己的阶数开始找位置。
        while (roots[k] != nullptr) {
            tree = link(roots[k], tree);  // 两棵 Bk 合成一棵 B(k+1)。
            roots[k] = nullptr;           // 原来这棵树已经参与合并，旧格子要清空。
            k++;                          // 去下一格，那里也可能有树。
        }
        roots[k] = tree;            // 遇到空格，进位结束。搬动树不会改变节点总数。
    }

    // 3. 插入键值 key。一个新节点自己就是一棵 B0，所以直接用 addTree。
    void insert(int key) {
        Node* tree = new Node;      // 新节点还没有父亲、孩子和兄弟，阶数是 0。
        tree->key = key;            // 记下要插入的数。
        addTree(tree);              // 插入 25 时，先和 12 合成 B1，再和 7 那棵 B1 合成 B2。
        count++;                    // 无论进位几次，都只新增了一个节点。
    }

    // 4. 把另一个堆 other 的树全部搬过来。& 表示直接操作原堆，搬完后它就空了。
    void unite(BinomialHeap& other) {
        for (int k = 0; k < LEVELS; k++) {  // k 是正在搬的树的阶数，从低阶到高阶。
            if (other.roots[k] != nullptr) {
                addTree(other.roots[k]);    // 仍然用第 2 步处理进位。
                other.roots[k] = nullptr;   // 这棵树现在归当前堆，原堆不再指向它。
            }
        }
        count += other.count;        // 例如 13 个加 3 个，合并后共 16 个。
        other.count = 0;             // 另一个堆已经没有节点。
    }

    // 5. 查最小值。沿树向下走，键值会逐层变大，所以只需比较各棵树的根。
    Node* findMin() {
        Node* best = nullptr;        // 记录目前最小的根。空堆会直接返回 nullptr。
        for (int k = 0; k < LEVELS; k++) {  // k 依次检查根表中的每一格。
            Node* root = roots[k];   // 本轮要比较的根。
            if (root == nullptr) continue;  // 空格里没有树，跳到下一格。
            if (best == nullptr || root->key < best->key) {
                best = root;         // 第一次见到根，或找到了更小的根。
            }
        }
        return best;
    }

    // 6. 删除指定的根 root。取最小值就是先 findMin，再对找到的根调用 removeRoot。
    // 删掉图中的 7 后，12 带着 25 组成 B1，18 单独组成 B0，两棵树都要放回去。
    void removeRoot(Node* root) {
        roots[root->degree] = nullptr;  // 腾出原来的格子，稍后子树进位时可能会用到。
        Node* child = root->child;      // 从第一个孩子 12 开始拆。
        while (child != nullptr) {
            Node* next = child->sibling;  // 先记住下一个孩子 18，否则断开后就找不到它了。
            child->parent = nullptr;      // 这个孩子现在是独立的树根。
            child->sibling = nullptr;     // 断开兄弟关系，每次只放回一棵树。
            addTree(child);               // 它自己的孩子仍在，例如 25 仍跟着 12。
            child = next;                 // 继续处理刚才记住的下一个孩子。
        }
        delete root;                    // 释放原来的根，之后不能再用这个指针读数据。
        count--;                        // 孩子全都留在堆里，只有一个节点离开。
    }

    // 7. 让 node 上的元素上浮一层。调用前要确认它有父亲。
    Node* moveUp(Node* node) {
        Node* parent = node->parent;        // 目标元素要去的上一个位置。
        std::swap(node->key, parent->key);  // 交换键值，树的连线保持原样。
        return parent;                      // 返回目标元素的新位置，方便继续向上走。
    }

    // 8. 降键。node 是找到的位置，newKey 是堆中未使用的较小键值。
    bool decreaseKey(Node* node, int newKey) {
        if (newKey > node->key) return false;  // 增大键值可能破坏下方的顺序，上浮修不好它。
        node->key = newKey;                     // 例如把图中的 25 改成 1。
        while (node->parent != nullptr && node->key < node->parent->key) {
            node = moveUp(node);                // 1 先与 12 换，再与 7 换，到根或满足堆序就停。
        }
        return true;                            // 降键完成，节点个数不变。
    }

    // 9. 删除指定节点。node 指向要删除的键，先把这个键送到根。
    void erase(Node* node) {
        while (node->parent != nullptr) {
            node = moveUp(node);     // 一直换到根。沿路的父键下移一层，仍不大于下面的孩子。
        }
        removeRoot(node);            // 目标已在根，和取最小值共用同一个拆树过程。
    }

    // 在以 node 为根的树中找键值 key。父亲比孩子小，可以跳过整棵不可能含有目标的子树。
    Node* findNode(Node* node, int key) {
        if (node->key == key) return node;     // 刚好找到，返回当前位置。
        if (node->key > key) return nullptr;   // 例如要找 10，根已是 12，下面的数只会更大。

        Node* child = node->child;             // 从第一个孩子开始找。
        while (child != nullptr) {
            Node* found = findNode(child, key);  // found 是在这棵子树中找到的位置。
            if (found != nullptr) return found;  // 找到就返回，不用再看其他孩子。
            child = child->sibling;              // 这棵子树里没有，接着查它的兄弟。
        }
        return nullptr;                        // 这棵树查完了，仍然没找到。
    }

    // 在当前堆中找键值 key。降键和删除都要先定位目标。
    Node* findByKey(int key) {
        for (int k = 0; k < LEVELS; k++) {     // k 是根表下标，对应一棵 k 阶树。
            if (roots[k] == nullptr) continue;  // 这一格没有树，跳过。
            Node* found = findNode(roots[k], key);  // 在这棵树里查找。
            if (found != nullptr) return found;
        }
        return nullptr;                        // 所有树都查过了，当前堆里没有这个键。
    }

    // 以下只负责回收内存。清空时整棵树都不要了，无需逐次找最小值和合并。
    // node 是当前要处理的节点。沿 child 向下、沿 sibling 向右，就能走遍所有节点。
    void freeNodes(Node* node) {
        if (node == nullptr) return;  // 这个方向走到头了，回到上一层。
        freeNodes(node->child);       // 先释放孩子们及其子树。
        freeNodes(node->sibling);     // 再释放右边的兄弟及其子树。
        delete node;                  // 最后释放自己，这样才能安全地读取上面两个指针。
    }

    // 清空当前堆。清空后还可以继续插入。
    void clear() {
        for (int k = 0; k < LEVELS; k++) {  // k 是正在清理的根表下标。
            freeNodes(roots[k]);            // 从根出发，释放这一整棵树。
            roots[k] = nullptr;             // 这一格恢复为空。
        }
        count = 0;                          // 堆中已没有元素。
    }

    // 创建空堆时沿用上面的初值，程序退出时自动清空。第一次读算法可以跳过这四行。
    BinomialHeap() = default;                         // 直接创建一个空堆。
    ~BinomialHeap() { clear(); }                      // 堆的生命结束时，释放剩余的节点。
    BinomialHeap(const BinomialHeap&) = delete;       // 禁止照抄根指针，否则两个堆会释放同一棵树。
    BinomialHeap& operator=(const BinomialHeap&) = delete;  // 同理，不用赋值复制整个堆。
};
