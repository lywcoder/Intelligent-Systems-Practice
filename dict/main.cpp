#include "model.hpp"  // 红黑树和英汉词典
#include <iostream>   // 用 std::cout 打印结果。

// 直接运行这两组样例。想换一组数据逐步观察，可以打开同目录的 index.html。
int main() {
    // 1. 先插入 30、10，再插入 20。出现左、右折线，先左旋 10，再右旋 30。
    RedBlackTree<int> tree;  // 一棵以整数为键的空树。
    tree.insert(30);
    tree.insert(10);
    tree.insert(20);
    std::cout << "root = " << tree.root->key << '\n';  // 20

    // 2. 插入 5 会引起变色。删掉黑色的 30 后，10 升到根，5 和 20 成为孩子。
    tree.insert(5);
    tree.erase(30);
    std::cout << "root = " << tree.root->key << '\n';  // 10
    if (tree.search(30) == nullptr) std::cout << "30 not found\n";

    // 3. 合并两本小词典。重复的 tree 更新释义，新的 leaf 直接加入。
    Dictionary a;  // 原词典
    Dictionary b;  // 提供新词条的词典
    a.insert("tree", "树木");
    a.insert("node", "节点");
    b.insert("Tree", "树");
    b.insert("leaf", "叶子");
    a.merge(b);
    std::cout << "tree = " << a.search("TREE") << '\n';  // 树
    std::cout << "leaf = " << a.search("leaf") << '\n';  // 叶子
    return 0;
}
