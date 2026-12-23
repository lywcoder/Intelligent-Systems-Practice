# 智能系统综合实践 · 数据结构与算法

按[课程原题](./系统综合实践-25级.docx)的题号组织。四个 C++17 程序负责实现算法与业务，五个独立 HTML 用来观察每一步。第一次学习可先在网页预测结果，再打开同一题的 C++ 对照。

**[启动器](./run.cmd) · [教学代码与可视化规范](./docs/teaching-guide.md) · [四题演示与验收手册](./docs/plan.md) · [编译与测试](#build) · [常见问题](#faq)**

## 选择一道题

Windows 下双击 `run.cmd`，直接按一个键，无需回车。下表数字都是**启动器按键**。进入交通或图书程序后，按该程序的提示输入并回车，输入 `0` 返回启动器。

| 题目与中文教程 | 网页演示 | C++ 控制台 | 第一次观察什么 |
|---|---|---|---|
| [18 · 二项堆](./heap/README.md) | `1` [堆操作](./heap/index.html) | `5` [固定样例](./heap/main.cpp) | 将 25 降为 1，观察它经过 12、7、3，连线保持不变 |
| [19 · 全国交通咨询](./traffic/README.md) | `8` [Dijkstra 推演](./traffic/Dijkstra.html) · `9` [交通网络](./traffic/index.html) | `2` [查询与时刻表](./traffic/main.cpp) | 对比最快、最便宜和最少中转，试着把 07:00 改为 07:11 |
| [21 · 图书管理](./books/README.md) | `7` [B+ 树](./books/index.html) | `3` [借还与索引](./books/main.cpp) | 网页按“分裂”，观察书号 100 如何触发叶子和父节点连续分裂 |
| [26 · 英汉词典](./dict/README.md) | `6` [红黑树与词典](./dict/index.html) | `4` [固定样例](./dict/main.cpp) | 数字树插入 20，先左旋再右旋，20 成为黑根 |

| 其他按键 | 用途 |
|---|---|
| `B` | 编译四个 C++ 程序，不启动它们 |
| `T` | 编译图书与词典，运行两项 CTest。堆、交通和网页按[验收手册](./docs/plan.md)检查 |
| `R` / `D` | 用记事本打开本说明 / 打开存放规范和验收手册的 `docs` 目录 |
| `0` | 退出启动器 |

**只看网页**可以直接双击 HTML，或在 VS Code 右键选择 **Open with Live Server**。无需编译，不依赖外部脚本。网页与 C++ 各自运行，刷新页面或退出程序会丢失未导出的修改。只有交通项目提供时刻表文件互通。

### 用一次查询串起网页与 C++

1. 按 `8` 选“机票比价”。直飞上海的 990 元先入堆。继续按“下一步”，看经武汉的 360 + 280 = 640 元为何先出堆。
2. 按 `9` 选北京到上海、飞机、07:00，切换“最便宜”。点击第二段，核对武汉到上海的票价。改选火车，默认三个方案分别是 **280 分钟、150 元、0 次中转**。
3. 按 `2` 进入 C++，输入 `1` 并回车，再连续按 **5 次回车**，用默认条件复现火车查询。若想核对机票，把第三个问题“交通工具”改选 `2`。
4. 想交换数据，在网页“管理时刻表”中导出 TXT，在交通程序中选 `7` 输入下载文件的完整路径。反过来用程序的 `8` 导出，再从网页导入。**启动器的 8 打开算法页，交通程序内的 8 导出文件**。从启动器运行时默认写入项目根目录的 `timetable.txt`，同名文件会被覆盖。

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

# 编译四题，随后运行已注册的两项控制台测试
cmake --build build --parallel 4
ctest --test-dir build -C Release --output-on-failure --no-tests=error
~~~

只装了 g++ 时，也能单独编译，例如 `g++ -std=c++17 traffic/main.cpp -o traffic_demo.exe`，再执行 `.\traffic_demo.exe`。Linux / macOS 可用 `cmake -S . -B build -DCMAKE_BUILD_TYPE=Release` 配置，构建后运行 `./build/traffic` 等程序。多配置生成器构建时加 `--config Release`，可执行文件通常在 `build/Release/`。

### 源码地图

| 目录 | 从入口读到实现 | 分工 |
|---|---|---|
| `heap/` | [main.cpp](./heap/main.cpp) → [model.hpp](./heap/model.hpp) | 通过孩子、兄弟指针组织森林。[BinomialHeap.cpp](./heap/BinomialHeap.cpp) 是另一份带 `main` 的独立写法，用链表存孩子，单独编译 |
| `traffic/` | [main.cpp](./traffic/main.cpp) → [model.hpp](./traffic/model.hpp) | 菜单收集条件，交通图用标准库小根堆实现 Dijkstra，计算等待并回溯路线 |
| `books/` | [main.cpp](./books/main.cpp) → [model.hpp](./books/model.hpp) → [b_plus_tree.hpp](./books/b_plus_tree.hpp) | 馆藏业务使用 B+ 树，另有 [b_tree.hpp](./books/b_tree.hpp) 对照普通 B 树 |
| `dict/` | [main.cpp](./dict/main.cpp) → [model.hpp](./dict/model.hpp) → [red_black_tree.hpp](./dict/red_black_tree.hpp) | 词典规范化英文词条，红黑树维护有序索引 |
| `ui/` | [console.hpp](./ui/console.hpp) · [check_console.cmake](./ui/check_console.cmake) | 交通与图书共用中文输入输出，检查脚本由 [CMakeLists.txt](./CMakeLists.txt) 调用 |

每个 CMake 目标只选本题的 `main.cpp`。直接把所有 `.cpp` 一起编译会出现多个 `main`。

## 怎样从“会运行”走到“能自己写”

建议每题按 **推演 → 断点 → 测试 → 修改** 学习。先在纸上预测下一步，再看程序。结果不一致时，找到第一次分歧，检查当时的变量。

### 第一站 · 从接口到存储，读二项堆

先读 [main.cpp](./heap/main.cpp)，看两个小堆如何合并、降键、删除和依次取最小值。再看 [model.hpp](./heap/model.hpp) 中的 `findMin` 和 `removeRoot`。前者找出最小的根，后者删除该根并放回子树。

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
| 网页能打开，C++ 无法编译 | 用上方 `Get-Command` 检查工具。若项目移动过或换过生成器，先用新的构建目录验证，启动器固定使用根目录的 `build` |
| `T` 提示没有测试 | 在根目录执行 `cmake -S . -B build -DBUILD_TESTING=ON` 后重新按 `T`。单独运行测试前先构建对应目标 |
| 编辑器标红，命令行编译正常 | 对照编译器和 clangd 的语言标准、头文件路径与编译命令。根项目使用 C++17 |
| 中文乱码或文件找不到 | 使用 UTF-8 和支持中文的终端。保留 `ui/console.hpp` 与各题目录的相对位置。交通导入时可输入完整路径 |
| Live Server 画布空白或页底出现源码 | 直接双击同一个 HTML 对照，再检查浏览器控制台的第一条报错和刷新脚本的位置，参见[页面检查](./docs/teaching-guide.md#visual) |

要修改程序，先读[项目教学规范](./docs/teaching-guide.md)。上课演示或修改后复核，用[四题验收手册](./docs/plan.md)逐项核对。
