// 第 18 题 · 最小二项堆。单独编译本文件即可，图形演示见同目录的 index.html。
// 约定键值互不重复。先读 addTree，它是插入、合并和拆根共用的“进位”步骤。
#include <iostream>
#include <list>     // 用链表存孩子，能在最前面插入一棵子树
#include <utility>  // std::swap 交换两个变量的值

class BinomialHeap {
public:
    struct Node {
        int key;                      // 键值，父键小于子键
        Node* parent = nullptr;       // 父亲，根的父亲为空
        std::list<Node*> children;    // 从左到右存孩子，孩子个数就是阶数
        Node(int x) : key(x) {}       // 新节点只有一个键 x，自己就是一棵 B0
    };

private:
    static const int LEVELS = 64;  // 根表预留 64 格，足够存放本例的互异 int 键
    Node* roots[LEVELS] = {};      // 第 k 格为空或存一棵 Bk 的根。例：5 个节点占第 0、2 格。

    // 放入一棵树。第 k 格有树就两两合并，像二进制加法一样向上一格进位。
    void addTree(Node* tree) {
        int k = tree->children.size();        // 从这棵树的阶数开始
        while (roots[k]) {
            Node* other = roots[k];           // 取出同阶的另一棵树
            roots[k] = nullptr;               // 两棵树合成一棵，旧格子腾空
            if (tree->key > other->key) std::swap(tree, other);
            other->parent = tree;             // 较小的根留在上面
            tree->children.push_front(other); // 较大的根成为它最左边的孩子
            k++;                              // 两棵 Bk 变成一棵 B(k+1)
        }
        roots[k] = tree;                      // 找到空格，进位结束
    }

    // 上浮一层。只交换键值，返回目标键的新位置，树的连线不变。
    Node* moveUp(Node* x) {
        Node* p = x->parent;                  // x 的父亲
        std::swap(x->key, p->key);
        return p;
    }

    // 堆离开作用域时，先释放每棵子树，再释放根。
    void freeTree(Node* root) {
        for (Node* child : root->children) freeTree(child);
        delete root;
    }

public:
    BinomialHeap() = default;                  // 建立空堆
    explicit BinomialHeap(int x) { push(x); } // 建立只有 x 的堆，O(1)

    // 插入一个键，最坏 O(log n)。返回的是节点位置，上浮后这个位置的键可能改变。
    Node* push(int key) {
        Node* x = new Node(key);              // 单个节点也是一棵树
        addTree(x);
        return x;
    }

    // 合并两个堆，搬完后 other 为空。每次链接都少一棵树，共 O(log(n+m))。
    void merge(BinomialHeap& other) {
        if (&other == this) return;
        for (int k = 0; k < LEVELS; k++) {    // 按阶数 k 从小到大搬树
            if (other.roots[k]) addTree(other.roots[k]);
            other.roots[k] = nullptr;         // 树已经搬走，对方不再保留它
        }
    }

    // 查最小值，O(log n)。各树的最小值都在根上，空堆返回空指针。
    Node* findMin() const {
        Node* best = nullptr;                 // 目前找到的最小根
        for (Node* root : roots)
            if (root && (!best || root->key < best->key)) best = root;
        return best;
    }

    // 降键，O(log n)。把 x 的键改小，只有比父亲小时才需要继续上浮。
    void decreaseKey(Node* x, int key) {
        if (key > x->key) return;
        x->key = key;
        while (x->parent && x->key < x->parent->key) x = moveUp(x);
    }

    // 删除指定节点上的键，O(log n)。先无条件上浮到根，再把孩子逐棵放回。
    void erase(Node* x) {
        while (x->parent) x = moveUp(x);
        roots[x->children.size()] = nullptr;  // 清掉原来根所在的格子
        for (Node* child : x->children) {
            child->parent = nullptr;          // 每个孩子现在都是一棵独立的树
            addTree(child);
        }
        delete x;                             // 只有原来的根离开了堆
    }

    // 取出最小值，O(log n)。& 让结果写回调用者的 value，空堆返回 false。
    bool pop(int& value) {
        Node* root = findMin();               // 最小根已经在树顶，无需上浮
        if (!root) return false;
        value = root->key;                    // 先记下键值，再释放节点
        erase(root);
        return true;
    }

    // 堆负责释放自己的节点，禁止直接复制指针，避免同一棵树被释放两次。
    ~BinomialHeap() {
        for (Node* tree : roots)
            if (tree) freeTree(tree);
    }
    BinomialHeap(const BinomialHeap&) = delete;
    BinomialHeap& operator=(const BinomialHeap&) = delete;
};

// 复杂度按通常的根表长度计算。Bk 有 2^k 个节点，所以树高和根的个数都是 O(log n)。
// 本例用固定的 64 格根表，查最小和合并时实际扫描 64 格。已知节点位置才直接降键或删除。

// 小测试：建堆、插入、合并、降键、删除，最后按从小到大的顺序取出剩余的数。
int main() {
    BinomialHeap a(5), b(3);                  // 两个单节点堆
    BinomialHeap::Node* ten = a.push(10);     // 记住 10 所在的位置
    a.push(20);
    b.push(15);
    BinomialHeap::Node* extra = b.push(25);   // 用 25 测试指定删除

    a.merge(b);
    a.decreaseKey(ten, 1);                    // 10 变成 1，和父键 5 交换
    a.erase(extra);                           // 25 不在刚才的上浮路径上，位置没变

    int value;                                // 每次取出的最小值
    while (a.pop(value)) std::cout << value << ' ';
    std::cout << '\n';                       // 预期输出 1 3 5 15 20
    return 0;
}