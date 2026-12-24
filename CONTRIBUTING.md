> **🌐 语言 / Language**: [中文](#贡献指南) | [English](#contributing-to-a3-b5)

---

# 贡献指南

感谢参与 `A3-B5` 数据结构课程大作业的协作开发！本指南约定团队的分支流程、跨模块契约、代码与编码风格、AI 辅助贡献准则、本地验证要求及仓库卫生规则，所有成员在提交代码前请先阅读。

按账号、页面或操作查找协作人和源码，请看[四人分工与源码导航](docs/TEAM.md)。需求规格与验收样例请以根目录 [README.md](README.md)（A3 银行业务模拟）和 [B5/README.md](B5/README.md)（B5 最佳任务分配）为准。

## 贡献路径与仓库拓扑

- `carefree-2502/A3-B5` 的 `main` 是**唯一上游主线**。所有改动必须通过 Pull Request 合并到上游 `main`，**禁止直接向 `main` 推送未经评审或未编译通过的代码**。
- 外部/Fork 协作者（例如 `puresky271/A3-B5`）从个人 Fork 的主题分支向上游提 PR；拥有直接写权限的成员也应使用主题分支提 PR，避免多人同时推 `main` 造成覆盖或历史混乱。
- 仓库提供结构化的 [Bug 报告](.github/ISSUE_TEMPLATE/01-bug-report.yml)、[工程任务 / 接口协商](.github/ISSUE_TEMPLATE/02-engineering-task.yml) 与 [PR 模板](.github/PULL_REQUEST_TEMPLATE.md)。

> [!TIP]
> 本人负责板块内的实现、测试补充和文档小修可直接开主题分支提 PR。涉及 `README.md` 第 8 节公共类型、SQLite 表结构、或跨模块函数签名的改动，请先开「工程任务 / 接口协商」Issue 对齐后再动手实现。

### 上游主线与个人 Fork 同步

个人 Fork（如 `origin` 指向 `puresky271/A3-B5`）的 `main` 应与上游 `upstream`（`carefree-2502/A3-B5`）的 `main` 保持为同一提交。主题分支可以按需推送，但同一改动只向上游开一个 PR；不要在个人 Fork 的 `main` 上独立合并或 squash，否则文件相同也会出现 ahead/behind 分叉。

初次克隆个人 Fork 后，建议添加 `upstream` 远端并按需安全快进同步：

```bash
git remote add upstream https://github.com/carefree-2502/A3-B5.git
git remote -v
git fetch --no-tags upstream main
git fetch --no-tags origin main
git merge-base --is-ancestor origin/main upstream/main
```

只有 `merge-base --is-ancestor` 退出码为 `0` 时才执行普通同步；若非 `0` 说明个人 `main` 已分叉，应先备份并排查差异，不要直接强推：

```bash
git push origin refs/remotes/upstream/main:refs/heads/main
git fetch --no-tags origin main
git rev-parse upstream/main origin/main
git rev-list --left-right --count upstream/main...origin/main
```

最后两条提交哈希必须一致，且 `rev-list` 输出为 `0	0`。

## AI 辅助协作政策

> [!IMPORTANT]
> 欢迎使用 AI 编程工具辅助学习、编写测试与排查问题，但提交者必须理解、逐行审查并对最终 PR 负全责。

- **理解并人工复核**：提交前必须理解改动的目标、边界条件和行为变化；禁止直接粘贴未经编译验证或未读懂的 AI 生成代码。
- **严守课程数据结构约束**：题目要求手写节点与指针实现的模块（如成员 2 的 `WaitingQueue`、成员 3 的 `event_list`），不得为了省事用 AI 改为 `std::queue`、`std::priority_queue` 或 `std::multimap`。
- **禁止提交 AI 工具配置与无关生成物**：严禁将 `.codex/`、`.claude/`、`.gemini/`、`.cursor/` 等本机 AI 配置目录，以及无关的 `.docx`、`.pdf`、截图或测试脚本提交进仓库。
- **保持 PR 聚焦**：不要在功能 PR 中混入 AI 顺手改写的大面积格式重排或对其他成员板块的越界修改。
- **附带验证证据**：行为改动需附单元测试或验算结果，UI / 交互改动需附运行截图。

## 分支与提交规范

每次新任务必须从最新的上游 `main` 创建聚焦的主题分支（禁止在旧分支或个人 `main` 上直接开发）：

```bash
git fetch --no-tags upstream main
git switch -c feat/member4-records upstream/main
```

推荐分支命名：

- `feat/member1-<简述>`、`feat/member2-<简述>`、`feat/member3-<简述>`、`feat/member4-<简述>`：各板块功能开发
- `feat/b5-<简述>`：B5 模块开发
- `fix/<简述>`：Bug 修复
- `docs/<简述>`：文档修订
- `test/<简述>`：测试补充
- `chore/<简述>`：构建配置、忽略规则、协作规范等工程维护

提交信息使用简短的 Conventional Commits 风格，**禁止 `11`、`123`、`update` 等无意义提交信息**；有复杂原因时在正文用简体中文说明「为什么」：

```text
feat(a3-records): add SQLite schema and transactional save
fix(a3-queue): prevent ticket increment on empty call
test(a3-stats): cover zero-customer average stay calculation
docs: add contributing guide and MIT license
chore: add .gitignore and remove duplicate A3/README.md
```

## 模块边界与跨模块契约

1. **单一权威文档**：根目录 [README.md](README.md) 是 A3 规格的唯一权威文档，不在 `A3/` 下保留重复副本。
2. **禁止重复造轮子或私改公共类型**：四位成员直接 `#include` [README.md 第 8 节](README.md#8-附录共用类型和接口) 规定的公共头文件（`A3/model/customer.hpp`、`A3/model/record.hpp`、`A3/model/window.hpp`、`A3/model/member2_waiting_queue.hpp`），不得在各自模块另写同名结构体或私自更改字段名、枚举值与参数类型。
3. **跨模块入口先对齐再写**：例如成员 4 向成员 1 提供的数据库连接与主窗口入口、成员 3 向主窗口交付 `ServiceRecord` 列表的接口签名，需先在 Issue 或 [README.md](README.md) 中确定后再集成。
4. **临时桩代码不入库**：独立调试用的假数据、临时数据库文件（`*.db`）和临时替代实现不得随正式 PR 提交或参与主工程链接。

## 环境、编码与仓库卫生

### 工具链基线

- **C++ 标准**：`C++17`（开启高告警级别：GCC/Clang 使用 `-Wall -Wextra -Wpedantic`，MSVC 使用 `/W4 /utf-8`）。
- **Qt 与构建**：`Qt 6`（`Qt6::Widgets`、`Qt6::Sql`、`Qt6::Network`）+ `CMake`（由成员 4 维护 `A3/CMakeLists.txt`）。团队内建议统一桌面 Kit（如 MinGW 64-bit 或 MSVC）后再进行全量联调。
- **克隆路径**：Windows 下建议将仓库克隆到**纯英文（ASCII）路径**（如 `D:\Projects\A3-B5`），避免 CMake / MinGW `ld` 传递含中文的绝对路径时出现乱码找不到文件的报错。

### 编码与代码风格

- **文件编码与行尾**：源码、头文件、CMake、CSV 与 Markdown 统一使用 **UTF-8（无 BOM）** 与 LF 行尾（已通过 [.gitattributes](.gitattributes) 约束），避免中文字符串在 Windows 多编译器间乱码。
- **格式与缩进**：遵循根目录 [.clang-format](.clang-format)（4 空格缩进、不用 Tab、行尾无空白、文件末尾保留单一换行、`Attach` 花括号风格、指针左靠齐 `Node*`）。
- **头文件与命名**：非占位头文件统一使用 `#pragma once`，公共模型放在 `namespace a3` 中；类型使用 `PascalCase`，结构体字段与函数使用 `camelCase`，类私有成员可使用尾随下划线（如 `nextTicketNumber_`），参考 [A3/model/member2_waiting_queue.hpp](A3/model/member2_waiting_queue.hpp) 与 [A3/ui/member2_waiting_queue_panel.cpp](A3/ui/member2_waiting_queue_panel.cpp)。
- **注释规范**：注释使用**简体中文**（禁止使用繁体专用字，也不要写大段纯英文说明性注释），`//` 后留一个空格；优先说明设计意图、边界约束或业务规则（如同一分钟事件顺序、事务回滚原因），避免重复翻译代码字面意思。以上规则由 [style_gate.py](tools/gates/style_gate.py) 自动检查。

### 禁止提交的文件（[.gitignore](.gitignore)）

提交前务必执行 `git status` 与 `git diff --staged` 自查，确保以下文件不会进入仓库：

- 构建目录与编译产物：`build/`、`*/build/`、`cmake-build-*/`、`*.exe`、`*.dll`、`*.o`、`*.obj`、`moc_*.cpp`、`ui_*.h` 等；
- IDE 与 Qt Creator 个人文件：`*.user`、`CMakeLists.txt.user*`、`.vs/`、`.vscode/`、`.idea/`；
- 运行时数据库与日志：`*.db`、`*.sqlite`、`*.log`、`*.tmp`；
- AI 工具本地配置与密钥：`.codex/`、`.claude/`、`.gemini/`、`.cursor/`、`.env` 等。

## 本地验证与 CI/CD

### 提交前必过检查

在提交 PR 前，请先在仓库根目录运行代码/注释风格门禁与 C++17 独立编译测试（纯 Python 标准库即可运行，不额外依赖第三方包）：

```bash
python -X utf8 tools/gates/style_gate.py --repo-hygiene
python -X utf8 -m unittest tools/gates/test_style_gate.py -v
python -X utf8 tools/ci/run_cpp_checks.py --mode standalone
```

- **无 Qt 依赖的纯 C++ 模块**（如队列、有序事件链表、统计与校验、B5 求解器）：参考 [A3/tests/member2_test_waiting_queue.cpp](A3/tests/member2_test_waiting_queue.cpp) 编写独立自测；也可直接用相对路径手动编译运行：

```bash
mkdir -p build
g++ -std=c++17 -Wall -Wextra -Wpedantic -I A3/model A3/tests/member2_test_waiting_queue.cpp A3/model/member2_waiting_queue.cpp -o build/member2_test_waiting_queue.exe
./build/member2_test_waiting_queue.exe
```

- **Qt / 完整工程集成改动**：接入 `A3/CMakeLists.txt` 后，可使用 `python -X utf8 tools/ci/run_cpp_checks.py --mode qt-cmake` 或在 Qt Creator 中完成干净配置与编译；涉及业务流程或数据库事务改动时，对照 [README.md 第 6 节](README.md#6-csv-样例和验收结果) 手工回归关键场景（如 `001–005` 固定样例平均逗留时间 `3.67` 与 `14.50` 分钟、覆盖取消/回滚）。

### GitHub Actions 流水线

- **CI（[.github/workflows/ci.yml](.github/workflows/ci.yml)）**：每次推送到 `main`、`v*` 标签或发起 PR 时自动运行三组检查：`style_gate.py` 风格/中文注释/仓库卫生门禁、Linux + Windows 双平台纯 C++17 编译与单测、Linux + Windows 双平台 Qt 6.12 + CMake 构建验证。**CI 不绿不合并。**
- **CD（[.github/workflows/release.yml](.github/workflows/release.yml)）**：仅当 `v*` 标签通过全部 CI 检查后自动触发，构建 Windows（含 `windeployqt` 依赖）与 Linux 便携压缩包并生成 `SHA256SUMS.txt`，随后发布到 GitHub Release。

## 提交 Pull Request

请按 [PR 模板](.github/PULL_REQUEST_TEMPLATE.md) 完整填写：

1. 改动目标、所属板块及关联 Issue（如 `Closes #12`）。
2. 本地实际执行的编译与测试命令及通过结果（不能用口头说明代替）。
3. 涉及 UI 改动时的运行截图，或涉及跨模块契约变更时的接口说明。
4. 若某项集成测试因上游/他模块尚未合入而暂不适用，需明确说明原因与当前替代验证方式。

## 许可证

本仓库代码与文档采用 **MIT License** 开源，详见 [LICENSE](LICENSE)。提交 PR 即表示你同意自己的贡献按同一许可证发布。

---

# Contributing to A3-B5

Thank you for collaborating on the `A3-B5` data structures course project.

- **Repository flow**: `carefree-2502/A3-B5:main` is canonical. Always branch off the latest `upstream/main` (`feat/memberX-...`, `fix/...`, `docs/...`, `test/...`, `chore/...`) and open a focused Pull Request; never push unreviewed changes or unrelated reformatting directly to `main`.
- **Single spec & shared contracts**: Root [README.md](README.md) is the single source of truth for A3. Modules must reuse the shared C++17 headers under `A3/model/` defined in Section 8 without duplicating structs or silently changing signatures. Agree on cross-module entry points via an Engineering Task Issue before coding.
- **AI-assisted contributions**: AI tools are welcome, but contributors must understand, manually review, and verify every line in their PR. Do not bypass manual data-structure requirements (linked-list `WaitingQueue` and `event_list`), and never commit local AI tool folders (`.codex/`, `.claude/`, `.gemini/`, etc.).
- **Hygiene & encoding**: Keep all source and docs in UTF-8 (no BOM) with LF line endings (`.gitattributes`). Never commit `build/`, `*.exe`, `*.user`, `*.db`, IDE configs, or unrelated documents/binaries (`.gitignore`).
- **Verification**: Run `python -X utf8 tools/gates/style_gate.py --repo-hygiene` and `python -X utf8 tools/ci/run_cpp_checks.py --mode standalone` (and `--mode qt-cmake` once Qt/CMake is configured) before opening a PR; CI (`.github/workflows/ci.yml`) must be green before merging, and `v*` tags trigger `.github/workflows/release.yml` only after CI passes. Include validation output and UI screenshots in [the PR template](.github/PULL_REQUEST_TEMPLATE.md).
- **License**: Contributions are licensed under the [MIT License](LICENSE).
