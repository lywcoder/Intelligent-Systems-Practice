# 智能系统综合实践 · 数据结构与算法

四道[课程实践题](#topics)都可直接在 **C++17 终端** 中操作。输入自己的数据，程序会按真实结构打印树、森林、叶链或有向路线。无需打开浏览器。

**[启动器](./run.cmd) · [教学规范](./docs/teaching-guide.md) · [四题验收手册](./docs/plan.md) · [编译与测试](#build) · [常见问题](#faq)**

## 选择一道题

Windows 下双击 [run.cmd](./run.cmd)。**左列 `1–4` 进入 C++ 终端，右列 `5–8` 打开同一行的 HTML，`9` 单独打开 Dijkstra 推演。** 主菜单直接按键，题内每项输入后按回车。题内输入 `0` 返回启动器，再按 `0` 退出。网页使用默认浏览器，不需要编译。

| 项目与教程 | C++ 交互入口 | HTML 演示 | 第一次可以这样试 |
|---|---|---|---|
| [18 · 二项堆](./heap/README.md) | `1` [双堆森林](./heap/console.cpp) | `5` [二项堆推演](./heap/index.html) | 选插入，整行输入 `7 11 15 28 12 25 18 20 21 29 8`，观察 B0、B1、B3 并排显示 |
| [19 · 全国交通咨询](./traffic/README.md) | `2` [查询与时刻表](./traffic/main.cpp) | `6` [交通网络](./traffic/index.html) · `9` [Dijkstra](./traffic/Dijkstra.html) | 题内选 `9` 看有向图。选 `1` 后再按五次回车，对照北京到上海的三条路线 |
| [21 · 图书管理](./books/README.md) | `3` [借还与索引](./books/main.cpp) | `7` [B 树与 B+ 树对比](./books/index.html) | 连续两次回车载入四阶样例，再依次输入 `5 → 100 → 5 → 010`，观察借位和根收缩 |
| [26 · 英汉词典](./dict/README.md) | `4` [双词典与数字树](./dict/console.cpp) | `8` [红黑树与词典](./dict/index.html) | 题内输入 `1 → tree → 树 → 2 → TREE` 查词，选 `8` 切到数字树，分别插入 30、10、20 |

二项堆与红黑树由 [tree_view.hpp](./ui/tree_view.hpp) 逐层绘制。根在上，孩子在下，同层节点横向排列。红黑树用 `R` 标红、`B` 标黑。终端太窄时会先概览，再分组展开子树。建议使用 UTF-8 等宽字体的 Windows Terminal 或 VS Code 集成终端。

按 `B` 编译全部四题，按 `T` 编译并运行四项控制台测试。`R` 用记事本打开总说明，`D` 打开规范和验收手册所在的目录。

二项堆和词典从空结构开始。交通使用内置时刻表，图书可以选择从空树开始。退出后内存数据不保留，交通程序可选 `8` 导出、`7` 导入 TXT。

### 固定样例与可选网页

原来的 [heap/main.cpp](./heap/main.cpp)、[dict/main.cpp](./dict/main.cpp) 保留为手动编译的固定样例。启动器和 CMake 只构建交互程序。下面的命令在项目根目录执行，每个源文件单独编译。

~~~powershell
g++ -std=c++17 heap/main.cpp -o heap_sample.exe
g++ -std=c++17 dict/main.cpp -o dict_sample.exe
~~~

也可直接双击 [二项堆](./heap/index.html)、[Dijkstra](./traffic/Dijkstra.html)、[交通网络](./traffic/index.html)、[B 树与 B+ 树对比](./books/index.html) 或 [红黑树](./dict/index.html)。网页和终端数据各自独立，交通时刻表可通过 TXT 互通。

<a id="build"></a>
## 编译与测试

Windows 启动器首次使用 C++ 时默认用 MinGW Makefiles，之后复用 `build` 缓存。选单题只编译该目标。准备支持 C++17 的 MinGW-w64、CMake 和 CTest，下面的命令从项目根目录运行。工程要求 CMake 至少 3.16，建议使用较新的 CMake 以支持下列 CTest 参数。

~~~powershell
# 先确认四个工具在 PATH 中
Get-Command cmake, ctest, g++, mingw32-make

# 首次配置。已有其他生成器的缓存时，沿用原生成器或换一个构建目录
cmake -S . -B build -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release

# 只编译交通题。把 traffic 换成 heap、books 或 dict 可编译其他题
cmake --build build --target traffic
.\build\traffic.exe

# 编译四题，随后运行已注册的四项控制台测试
cmake --build build --parallel 4
ctest --test-dir build -C Release --output-on-failure --no-tests=error
~~~

只装了 g++ 时，也能单独编译，例如 `g++ -std=c++17 traffic/main.cpp -o traffic_demo.exe`，再执行 `.\traffic_demo.exe`。Linux / macOS 可用 `cmake -S . -B build -DCMAKE_BUILD_TYPE=Release` 配置，构建后运行 `./build/traffic` 等程序。多配置生成器构建时加 `--config Release`，可执行文件通常在 `build/Release/`。

### 源码地图

| 目录 | 从入口读到实现 | 分工 |
|---|---|---|
| `heap/` | [console.cpp](./heap/console.cpp) → [model.hpp](./heap/model.hpp) | 通过孩子、兄弟指针组织森林。[BinomialHeap.cpp](./heap/BinomialHeap.cpp) 是另一份带 `main` 的独立写法，用链表存孩子，单独编译 |
| `traffic/` | [main.cpp](./traffic/main.cpp) → [model.hpp](./traffic/model.hpp) | 菜单收集条件，交通图用标准库小根堆实现 Dijkstra，计算等待并回溯路线 |
| `books/` | [main.cpp](./books/main.cpp) → [model.hpp](./books/model.hpp) → [b_plus_tree.hpp](./books/b_plus_tree.hpp) | 馆藏业务使用 B+ 树，另有 [b_tree.hpp](./books/b_tree.hpp) 对照普通 B 树 |
| `dict/` | [console.cpp](./dict/console.cpp) → [model.hpp](./dict/model.hpp) → [red_black_tree.hpp](./dict/red_black_tree.hpp) | 词典规范化英文词条，红黑树维护有序索引 |
| `ui/` | [console.hpp](./ui/console.hpp) · [check_console.cmake](./ui/check_console.cmake) | 四题共用中文输入输出，二项堆和词典复用 [prompt.hpp](./ui/prompt.hpp) 读取文本和整数，检查脚本由 [CMakeLists.txt](./CMakeLists.txt) 调用 |

每个 CMake 目标只编译上表中对应的交互入口。直接把所有 `.cpp` 一起编译会出现多个 `main`。

## 怎样从“会运行”走到“能自己写”

建议每题按 **推演 → 断点 → 测试 → 修改** 学习。先在纸上预测下一步，再看程序。结果不一致时，找到第一次分歧，检查当时的变量。

### 第一站 · 从接口到存储，读二项堆

先读 [console.cpp](./heap/console.cpp)，用自己的数据合并两个堆，尝试降键、删除和取最小值。再看 [model.hpp](./heap/model.hpp) 中的 `findMin` 和 `removeRoot`。前者找出最小的根，后者删除该根并放回子树。

再回到内部。把 7、18、12、25 逐个插入，观察根表里有哪些树。

~~~text
元素数    二进制    按从低到高列出非空槽
  1        001      B0
  2        010      B1
  3        011      B0、B1
  4        100      B2
~~~

第四次插入要进位两次。为什么 `link` 只比较两个根，就能把较大的根挂到较小的根下面？两棵树内部已经满足堆序，新增的父子关系只有这一处。

### 第二站 · 从最小优先队列到交通图

看 [Network::query 所在文件](./traffic/model.hpp)。`routeRank` 决定优先处理谁，`takeService` 沿一条出边试算新行程。若新排名优于同一状态的旧记录，就同时更新记录与前驱，这一步叫**松弛**。有效的终点出堆后，`buildRoute` 才沿前驱还原路线。

试想，A 车 08:00 到乙，B 车 08:40 到乙，只有 B 车 08:40 继续去丙。如果每座城市只留最早到达者，就会扔掉可以原车直达的 B。程序用 `(城市, 上一班次)` 做状态，才知道下一段是否换乘。

**时刻和时长要分开算。** 从第一天零点起算，23:00 是第 1380 分钟，次日 01:00 是第 1500 分钟，两者相差 120 分钟。

### 第三站 · 把 B+ 树和图书业务分开

从 [图书菜单](./books/main.cpp) 的借书分支进入 [Library](./books/model.hpp)，再到 [BPlusTree](./books/b_plus_tree.hpp)。也可以对照[普通 B 树](./books/b_tree.hpp)观察中间键的位置。沿调用链回答三个问题。

1. 谁负责根据书号找到记录？树从根向下，用分隔键排除不相关的孩子，直到叶子。
2. 谁决定能不能借？图书业务检查库存、书证和日期，不由树决定。
3. 为什么借阅不分裂？借一本会减少现存量并新增一条借阅登记，不会增加书号。只有插入新书号才可能让叶子溢出。

这样分开后，修改借阅规则时可以单独检查 `Library`，无需改动分裂算法。

### 第四站 · 比较两种平衡树

读 [红黑树](./dict/red_black_tree.hpp) 的 `rotateLeft`，画出旋转前后中间那棵子树的位置。左旋前后中序序列一样，所以旋转不会破坏搜索顺序。变色再配合旋转，才恢复黑高与红色约束。再看[词典](./dict/model.hpp)如何把大小写、空白处理放在树外。

| 比较项 | B+ 树 | 红黑树 |
|---|---|---|
| 一层有几条去路 | 内部节点至多 M 个孩子 | 至多两个孩子 |
| 记录在哪里 | 全在叶子，内部键只导航 | 每个实际节点都有键和值 |
| 如何限制高度 | 限制节点最小占用率，所有叶子同层 | 根黑、红不相邻、每条路径黑高相同 |
| 调整用什么 | 分裂、借位、合并、根收缩 | 旋转与重新着色 |
| 升序输出 | 走到最左叶，再沿叶链移动 | 左子树、根、右子树的中序遍历 |

两者都可用于有序检索，但实现细节和成本不同。图书索引保存在内存中，词典提供规范化后的精确查找。

## 断点与练习

用单独的调试目录保留调试信息。以图书管理为例，在根目录执行以下命令。

~~~powershell
cmake -S . -B build-debug -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Debug
cmake --build build-debug --target books
gdb .\build-debug\books.exe
~~~

进入 GDB 后输入 `break BPlusTree::split`、`run`，连续两次回车载入样例。停住后用 `print left->keys` 查看分裂前的键，用 `backtrace` 看调用路径，用 `next` 单步执行。四阶叶子在插入过程中可以暂时出现 4 个键，操作结束后最多只能有 3 个。

### 四道扩展练习

下面是可自行实现的扩展，先写下预期结果再动手。

1. **二项堆**　最多取出 k 个最小值。用固定样例试 k = 3 和 k = 6，分别验证达到次数上限和提前取空。
2. **交通**　换乘不同班次至少留 15 分钟，同号经停不受影响。构造 08:00 到、08:10 发的例子，判断何时需要等到次日。
3. **图书**　用叶链查询书号区间。定位下界后向右读，验证 `025..055` 在十种样例中只返回 030、040、050。
4. **词典**　让合并支持“保留旧义”和“用新义覆盖”两种策略。验证两种策略都不改变来源词典。

<a id="faq"></a>
## 常见问题

| 现象 | 处理方式 |
|---|---|
| 控制台程序无法编译 | 用上方 `Get-Command` 检查工具。若项目移动过或换过生成器，先用新的构建目录验证，启动器固定使用根目录的 `build` |
| `T` 提示没有测试 | 在根目录执行 `cmake -S . -B build -DBUILD_TESTING=ON` 后重新按 `T`。单独运行测试前先构建对应目标 |
| 编辑器标红，命令行编译正常 | 对照编译器和 clangd 的语言标准、头文件路径与编译命令。根项目使用 C++17 |
| 中文乱码或文件找不到 | 使用 UTF-8 和支持中文的终端。保留 `ui/console.hpp` 与各题目录的相对位置。交通导入时可输入完整路径 |
| Live Server 画布空白或页底出现源码 | 直接双击同一个 HTML 对照，再检查浏览器控制台的第一条报错和刷新脚本的位置，参见[页面检查](./docs/teaching-guide.md#visual) |

要修改程序，先读[项目教学规范](./docs/teaching-guide.md)。上课演示或修改后复核，用[四题验收手册](./docs/plan.md)逐项核对。

<a id="topics"></a>
## 课程原题

[18 · 二项堆](./项目-18-二项堆的实现和分析.md) · [19 · 全国交通咨询](./项目-19-全国交通咨询模拟.md) · [21 · 图书管理](./项目-21-使用b-树实现图书管理基本业务.md) · [26 · 红黑树](./项目-26-红黑树的实现和分析.md)
