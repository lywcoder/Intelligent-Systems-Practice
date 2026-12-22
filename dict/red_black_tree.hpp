#pragma once
#include <string>  // 节点中的中文释义用 string 保存。

// Key 表示键的类型。数字树用 int，词典用 std::string，比较大小的写法相同。
// 看 main.cpp 的前三次插入，试着画出 20 怎样升到根的位置。
//
//       30 黑            30 黑              20 黑
//       /                /                 /    ╲
//     10 红    左旋 10   20 红    右旋 30   10 红  30 红
//       \              /
//       20 红        10 红
template <class Key>
class RedBlackTree {
public:
    struct Node {
        Key key;                 // 决定节点的位置。左边比它小，右边比它大。
        std::string meaning;     // 英文单词对应的中文释义，数字树里留空。
        bool red = true;         // true 表示红色，false 表示黑色。新节点先染红。
        Node* left = nullptr;    // 左孩子。空指针代表黑色空叶，图中省略。
        Node* right = nullptr;   // 右孩子。
        Node* parent = nullptr;  // 沿这个指针可以向上找到父亲。
    };

    Node* root = nullptr;        // 一开始树为空。根节点的 parent 也为空。

    // 1. 查找 key。每比较一次，就能排除一侧的整棵子树。
    Node* search(Key key) const {
        Node* p = root;          // p 指向当前正在看的节点。
        while (p != nullptr) {
            if (key == p->key) return p;
            if (key < p->key) p = p->left;
            else p = p->right;
        }
        return nullptr;          // 走到空叶还没找到，说明树中没有这个键。
    }

    // 2. 插入 key。第二个参数是释义，所以数字树可以直接写 insert(30)。
    void insert(Key key, std::string meaning = "") {
        Node* p = root;          // 从根向下找空位。
        Node* parent = nullptr;  // p 走到空位时，用 parent 记住最后经过的节点。
        while (p != nullptr) {
            if (key == p->key) {
                p->meaning = meaning;  // 同一个单词只改释义，树形和颜色都不变。
                return;
            }
            parent = p;
            if (key < p->key) p = p->left;
            else p = p->right;
        }

        Node* node = new Node;   // 新增红节点不会改变任何一条路径的黑节点数。
        node->key = key;
        node->meaning = meaning;
        node->parent = parent;
        if (parent == nullptr) root = node;  // 空树的第一个节点就是根。
        else if (key < parent->key) parent->left = node;
        else parent->right = node;
        fixInsert(node);         // 父亲也为红色时，需要消除连续的两个红节点。
    }

    // 3. 删除 key。找到并删掉返回 true，找不到返回 false。
    bool erase(Key key) {
        Node* target = search(key);  // target 最终指向真正要释放的节点。
        if (target == nullptr) return false;

        // 两个孩子都在时，找右子树最小的节点，也就是中序后继。
        // 例如删掉上图的 20，用 30 填入根，再删掉原来的 30。根仍然是黑色。
        if (target->left != nullptr && target->right != nullptr) {
            Node* next = target->right;
            while (next->left != nullptr) next = next->left;
            target->key = next->key;
            target->meaning = next->meaning;  // 词和释义一起复制，颜色留在原位置。
            target = next;                    // 后继一定没有左孩子。
        }

        // 现在至多有一个孩子。若两个孩子都没有，child 就是空叶。
        Node* child = target->left;
        if (child == nullptr) child = target->right;
        Node* parent = target->parent;   // 空叶没有 parent 字段，必须提前记下父亲。
        bool lostBlack = !target->red;   // 看真正摘掉的节点原来是不是黑色。
        replace(target, child);          // 让孩子接替它的位置。
        delete target;                   // 从这里开始不能再使用 target。
        if (lostBlack) fixDelete(child, parent);
        return true;
    }

    // 4. 合并。按从小到大的顺序，把来源树 other 的每个键插入当前树。
    // 来源树保留原样。两边有相同的单词时，insert 会用来源的释义覆盖旧释义。
    void merge(const RedBlackTree& other) {
        insertAll(other.root);
    }

    // 5. 清空整棵树。只删除根会漏掉它下面的节点。
    void clear() {
        destroy(root);
        root = nullptr;
    }

    RedBlackTree() = default;    // 建树时使用上面写好的初值。
    ~RedBlackTree() { clear(); } // 局部变量离开作用域时，自动释放剩下的节点。

    // 直接复制根指针会让两棵树重复释放同一批节点，所以禁止浅拷贝。
    RedBlackTree(const RedBlackTree&) = delete;
    RedBlackTree& operator=(const RedBlackTree&) = delete;

private:
    // 空叶算黑色。先判断指针，再读颜色，就能统一处理空叔叔、空侄子。
    bool isRed(Node* node) {
        return node != nullptr && node->red;
    }

    // 删除和旋转都需要这一步。把父亲原来指向 oldRoot 的边改为指向 newRoot。
    void replace(Node* oldRoot, Node* newRoot) {
        Node* parent = oldRoot->parent;
        if (parent == nullptr) root = newRoot;  // 换的是整棵树的根。
        else if (oldRoot == parent->left) parent->left = newRoot;
        else parent->right = newRoot;
        if (newRoot != nullptr) newRoot->parent = parent;  // 向上的边也要改。
    }

    // 左旋 x，右孩子 y 上升。中间的子树 B 比 x 大、比 y 小，正好放到 x 的右边。
    //       x                  y
    //      / \                / ╲
    //     A   y      →       x   C
    //        / \            / ╲
    //       B   C          A   B
    void rotateLeft(Node* x) {
        Node* y = x->right;                 // 记住要升上来的节点。
        x->right = y->left;                 // 先把 B 交给 x。
        if (x->right) x->right->parent = x; // B 存在时，让它认 x 为父亲。
        replace(x, y);                      // y 接替 x 在上一层的位置。
        y->left = x;                        // x 成为 y 的左孩子。
        x->parent = y;
    }

    // 右旋 x，把上图从右往左看。此时 x 是旋转前的根，y 是它的左孩子。
    void rotateRight(Node* x) {
        Node* y = x->left;
        x->left = y->right;                 // 中间子树改挂到 x 的左边。
        if (x->left) x->left->parent = x;
        replace(x, y);                      // y 上升。
        y->right = x;                       // x 降到右边。
        x->parent = y;
    }

    // 插入修复。node 是当前可能与父亲连续为红的节点。
    void fixInsert(Node* node) {
        while (isRed(node->parent)) {
            Node* parent = node->parent;    // 父亲是红色，所以它不是黑色的根。
            Node* grand = parent->parent;   // 因此一定能找到祖父。
            bool left = parent == grand->left;  // 父亲在祖父的哪一边？
            Node* uncle = left ? grand->right : grand->left;  // 另一边就是叔叔。

            // ① 叔叔红。父亲和叔叔变黑，祖父变红，各条路径的黑节点数不变。
            if (isRed(uncle)) {
                parent->red = false;
                uncle->red = false;
                grand->red = true;
                node = grand;               // 祖父可能又和它的父亲连续为红，继续往上看。
                continue;
            }

            // ② 叔叔黑。先把折线转成直线。若本来就是直线，跳过这一步。
            if (left && node == parent->right) {
                rotateLeft(parent);         // 30 → 10 → 20 变成 30 → 20 → 10。
                parent = node;              // 现在中间的节点是 20。
            } else if (!left && node == parent->left) {
                rotateRight(parent);        // 右左折线，方向相反。
                parent = node;
            }

            // ③ 中间节点染黑，祖父染红，再绕祖父旋转，局部恢复平衡。
            parent->red = false;
            grand->red = true;
            if (left) rotateRight(grand);   // 例如绕 30 右旋，20 成为新的子树根。
            else rotateLeft(grand);
            break;
        }
        root->red = false;                  // 第一次插入或变色传到根时，都要保证根为黑。
    }

    // 删除修复。gap 是接替被删节点的孩子，可能为空。parent 是它的父亲。
    // 从 parent 往 gap 这边走少了一个黑节点。下面以 gap 在左边为例，右边同理。
    void fixDelete(Node* gap, Node* parent) {
        while (gap != root && !isRed(gap)) {
            bool left = gap == parent->left;  // 缺口在左边吗？
            Node* brother = left ? parent->right : parent->left;
            // 删除前两侧黑高相等。既然这边少了一个黑节点，对面一定有实际的兄弟。

            // ① 红兄弟。让它变黑并上升，换一个黑兄弟，再判断下面的情况。
            if (isRed(brother)) {
                brother->red = false;
                parent->red = true;
                if (left) rotateLeft(parent);
                else rotateRight(parent);
                brother = left ? parent->right : parent->left;  // 旋转后兄弟变了。
            }

            // 兄弟的两个孩子叫侄子。缺口在左时，兄弟的左孩子更近，右孩子更远。
            Node* nearChild = left ? brother->left : brother->right;
            Node* farChild = left ? brother->right : brother->left;

            // ② 两个侄子都黑。兄弟变红，两侧就一样高了。但整棵子树还少一个黑。
            if (!isRed(nearChild) && !isRed(farChild)) {
                brother->red = true;
                gap = parent;               // 把缺口移到父亲这一层。
                parent = gap->parent;
                continue;
            }

            // ③ 只有近侄红。先绕兄弟转一次，把红色移到远侧。
            if (!isRed(farChild)) {
                nearChild->red = false;
                brother->red = true;
                if (left) rotateRight(brother);
                else rotateLeft(brother);
                farChild = brother;         // 原兄弟降下来，成为新的红色远侄。
                brother = nearChild;        // 原近侄升上去，成为新的黑兄弟。
            }

            // ④ 远侄红。兄弟继承父亲的颜色，父亲转到缺口这边补黑，远侄也补黑。
            brother->red = parent->red;
            parent->red = false;
            farChild->red = false;
            if (left) rotateLeft(parent);
            else rotateRight(parent);
            return;                          // 两侧黑高恢复，修复完成。
        }
        // 红孩子接替黑节点时，直接染黑即可。若缺口到了根，所有路径一起少一个黑。
        if (gap != nullptr) gap->red = false;
    }

    // 中序遍历来源树。p 是当前读到的节点，插入的是数据，两棵树不会共用节点。
    void insertAll(const Node* p) {
        if (p == nullptr) return;
        insertAll(p->left);
        insert(p->key, p->meaning);
        insertAll(p->right);
    }

    // 后序释放以 p 为根的子树。先处理两个孩子，最后才能释放父亲。
    void destroy(Node* p) {
        if (p == nullptr) return;
        destroy(p->left);
        destroy(p->right);
        delete p;
    }
};
