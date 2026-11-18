# A3 银行业务模拟

本目录是 C++ 项目骨架。各源码文件已按职责预留，业务逻辑待实现。

| 目录 | 主要文件 | 职责 |
| --- | --- | --- |
| `app/` | `main.cpp` | 程序入口，组织输入、模拟、查询、更新和统计菜单。 |
| `model/` | `customer.hpp`、`window.hpp`、`event_list.hpp`、`waiting_queue.hpp` | 定义客户和窗口，设计按时间排序的事件链表，以及一般和特殊业务各自的先到先服务队列。 |
| `input/` | `customer_input.hpp`、`customer_input.cpp` | 随机生成、文件读取和手工录入客户数据，共用校验规则。一般业务用时最多 5 分钟，特殊业务最多 15 分钟。 |
| `simulation/` | `bank_simulation.hpp`、`bank_simulation.cpp` | 推进模拟时钟，处理取号、排队、窗口分配和业务完成。特殊窗口有空时可办理一般业务。 |
| `records/` | `customer_records.hpp`、`customer_records.cpp` | 管理客户记录，提供查询和更新操作，并保存模拟产生的办理时间。 |
| `statistics/` | `daily_statistics.hpp`、`daily_statistics.cpp` | 按业务类型统计当日客户人数和平均逗留时间。逗留时间按离开时间减去到达时间计算。 |
| `data/` | `customers.csv` | 存放文件输入功能使用的客户样例数据。 |

数据由 `input/` 统一读入，再交给 `simulation/`。模拟过程将办理结果写入 `records/`，`statistics/` 从记录中汇总结果。`app/` 负责串接这些模块。

样例 CSV 使用三列。`arrival_minute` 表示开门后经过的分钟数，`service_type` 使用 `general`（一般）或 `special`（特殊），`service_minutes` 表示办理所需分钟数。
