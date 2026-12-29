# 回放用户键入的多行命令，按顺序核对关键输出。使用交互入口，无需额外的测试程序。
if(LAB STREQUAL "heap")
    # 空堆、进位、非法重建、上浮、切换 B、合并到 A、删除、取最小。
    set(input "2\n1\n7 18 12 25\n9\n4 4\n4\n25\n1\n6\n1\n3 15\n6\n7\n5\n15\n3\n9\n7 11 15 28 12 25 18 20 21 29 8\n0\n")
    set(expected "当前堆为空" "B2" "│ 7 │" "┌────┴────┐" "│ 12  │   │ 18  │" "│ 25  │" "重复，两个堆都未修改" "上浮路径：1 -> 12 -> 7"
                 "B2" "│ 1 │" "合并完成" "堆 A | 6 个节点" "堆 B | 0 个节点" "已删除 15" "最小键：1" "堆 A | 4 个节点"
                 "B0          B1                            B3"
                 "│ 8 │      │ 21  │                        │ 7 │"
                 "│ 12  │        │ 15  │   │ 11  │" "│ 20  │")
elseif(LAB STREQUAL "traffic")
    # 默认路线、同号经停、孤立城市和新增路段的图形更新。
    set(input "1\n\n\n\n\n\n3\n杭州\n9\n5\n1\nG99 北京 杭州 10:10 15:05 45.01 test99\n9\n6\ntest99\n9\n0\n")
    set(expected "北京 --G11--> 济南 --G13--> 上海" "耗时 280 分钟" "票价 150.00 元"
                 "北京 --D31--> 天津 --D31--> 徐州 --D31--> 上海" "中转 0 次"
                 "没有出发班次" "火车 G99 --> 杭州 (test99)" "已删除该路段" "没有出发班次")
elseif(LAB STREQUAL "books")
    set(input "\n\n3\n030\nA01\n2028-02-29\n5\n030\n4\n030\nA01\n5\n100\n5\n010\n0\n")
    set(expected "现存：0  总库存：1" "不能清除库存" "现存：1  总库存：1" "向左借一棵子树" "提升它成为新根" "<050 | 070>")
elseif(LAB STREQUAL "dict")
    # 词典重名覆盖。数字树验证双旋、删除、空来源、双向合并去重及来源独立。
    set(input "1\ntree\n树木\n5\n1\nTree\n树\n1\nleaf\n叶子\n5\n6\n2\nTREE\n2\nleaf\n3\ntree\n5\n2\ntree\n8\n1\n30\n1\n10\n1\n20\n1\n5\n3\n30\n2\n30\n6\n5\n1\n-8\n1\n10\n5\n6\n4\n3\n-8\n5\n2\n-8\n6\n4\n8\n0\n")
    set(expected "合并完成" "查询结果：树" "查询结果：叶子" "已删除词条" "查询结果：树"
                 "┌───┘" "│ 20 B  │" "┌─────┴─────┐" "│ 10 R  │   │ 30 R  │" "│ 10 B  │" "未找到该键"
                 "来源数字树为空" "数字红黑树 B" "合并完成，来源数字树保持不变"
                 "中序遍历：\n-8\n5\n10\n20\n" "已删除该键" "数字红黑树 B" "找到该键"
                 "合并完成，来源数字树保持不变" "中序遍历：\n-8\n5\n10\n20\n" "词典 B")
else()
    message(FATAL_ERROR "Unknown lab: ${LAB}")
endif()

set(path "${OUTPUT}/${LAB}_stdin.txt")
string(ASCII 239 187 191 bom)
file(WRITE "${path}" "${bom}${input}")
execute_process(COMMAND "${APP}" INPUT_FILE "${path}" OUTPUT_VARIABLE result
                ERROR_VARIABLE error RESULT_VARIABLE code TIMEOUT 10 ENCODING UTF-8)
if(NOT code STREQUAL "0")
    message(FATAL_ERROR "${LAB}: ${code} ${error}")
endif()
foreach(fragment IN LISTS expected)
    string(FIND "${result}" "${fragment}" pos)
    if(pos LESS 0)
        message(FATAL_ERROR "${LAB} 未输出：${fragment}\n剩余输出：${result}")
    endif()
    string(LENGTH "${fragment}" len)
    math(EXPR next "${pos} + ${len}")
    string(SUBSTRING "${result}" ${next} -1 result)
endforeach()
