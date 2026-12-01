## 改动说明 | What and Why

<!-- 一个 PR 只做一件事。请简述改动背景与实现方案，并关联 Issue（例如：Closes #12）。 -->

## 所属板块 | Affected Scope

- [ ] A3 - 成员 1（客户录入与系统账号）
- [ ] A3 - 成员 2（取号、排队与叫号）
- [ ] A3 - 成员 3（窗口办理与模拟推进）
- [ ] A3 - 成员 4（记录、统计、主窗口与 CMake）
- [ ] B5 - 最佳任务分配方案
- [ ] 文档、仓库规范或构建配置

## 提交前检查清单 | Checklist

- [ ] 从上游最新 `main` 拉取的独立主题分支，未混入无关重构、格式化或他人模块改动
- [ ] 未改动公共类型，或已同步更新 `README.md` 第 8 节并通知关联成员
- [ ] 队列与事件链表等题目要求的手动结构未使用 `std::queue` / `std::priority_queue` / `std::multimap` 替代
- [ ] 源文件与文档保持 UTF-8（无 BOM）编码、使用简体中文注释，且已通过 `python -X utf8 tools/gates/style_gate.py --repo-hygiene`
- [ ] 已运行 `python -X utf8 tools/ci/run_cpp_checks.py --mode standalone`（及适用时的 `--mode qt-cmake`）并确认 CI 全绿
- [ ] 未提交 `build/`、`*.exe`、`*.user`、`*.db` 或 `.codex/` 等本地产物/配置
- [ ] 若使用 AI 辅助编写或修改代码，已逐行人工审查并理解所有行为变化与边界条件

## 验证命令与结果 | Verification

```text
# 请粘贴本地实际执行的编译 / 测试命令与输出结果（未接入 CMake 的模块请注明原因）
```

## 界面截图或跨模块说明 | Screenshots & Notes

<!-- 涉及 UI 改动请贴前后截图；涉及跨模块接口或数据库变更请补充说明；无则填“无”。 -->
