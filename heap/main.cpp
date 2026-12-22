#include "model.hpp"  // 二项堆的结构和算法
#include <iostream>   // 用 std::cout 打印结果

// 用一组固定数据测试二项堆，运行时不需要输入。
int main() {
    BinomialHeap a;  // 堆 A，最后从这里取出所有数。
    BinomialHeap b;  // 堆 B，稍后合并到 A 中。

    // 1. 分别向两个空堆插入数据。
    a.insert(10);
    a.insert(20);
    a.insert(5);

    b.insert(3);
    b.insert(15);
    b.insert(25);  // 多放一个 25，用来测试指定删除。

    // 2. 合并后，6 个数都在 A 中，B 变为空堆。
    a.unite(b);

    // 3. 找到 10，把它降为 1。再找到 25，单独删除它。
    a.decreaseKey(a.findByKey(10), 1);
    a.erase(a.findByKey(25));

    // 4. 每次取出当前最小值，输出就会从小到大排列。
    while (a.count > 0) {
        Node* smallest = a.findMin();       // 找到最小的根。
        std::cout << smallest->key << ' ';  // 先打印，删掉后就不能再读它了。
        a.removeRoot(smallest);             // 删除根，把它的子树放回堆中。
    }
    std::cout << '\n';  // 预期输出为 1 3 5 15 20
    return 0;
}
