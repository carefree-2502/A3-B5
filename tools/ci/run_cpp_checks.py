"""A3-B5 本地与 CI 通用 C++17 / Qt6 编译与自测运行器（纯 Python 标准库实现）。

为什么需要这个脚本：
1. 仓库目前处于协作推进期：成员 2 的队列与 UI 面板已经落地，而 A3/CMakeLists.txt 与 B5
   仍在陆续补齐。脚本能保证当前阶段就已经能自动跑通语法检查、手写数据结构单测与 Qt 控件编译；
2. 后续只要新增符合约定的非 Qt 单元测试（A3/tests/test_*.cpp 或 B5/tests/test_*.cpp）或
   提交了 A3/CMakeLists.txt、B5/CMakeLists.txt，脚本会自动接管并执行完整 CMake 构建与 CTest 回归。

用法：
    python -X utf8 tools/ci/run_cpp_checks.py --mode standalone
    python -X utf8 tools/ci/run_cpp_checks.py --mode qt-cmake
"""
from __future__ import annotations

import argparse
import os
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
_QT_INCLUDE_RE = re.compile(r'^\s*#\s*include\s*[<"]Q[A-Za-z0-9_./]+[>"]', re.M)
_LOCAL_INCLUDE_RE = re.compile(r'^\s*#\s*include\s*"([^"]+)"', re.M)
_MAIN_FN_RE = re.compile(r"\bint\s+main\s*\(")

# 已知独立测试与其直接依赖的实现文件映射；随着模块推进可直接在此登记或改由 CMake/CTest 托管
_STANDALONE_SUITES: list[dict[str, object]] = [
    {
        "name": "A3 成员 1 客户录入自测 (CustomerInput)",
        "sources": [
            "A3/tests/test_member1_input.cpp",
            "A3/input/customer_input.cpp",
        ],
        "includes": ["A3/model", "A3"],
    },
    {
        "name": "A3 成员 2 队列自测 (WaitingQueue)",
        "sources": [
            "A3/tests/member2_test_waiting_queue.cpp",
            "A3/model/member2_waiting_queue.cpp",
        ],
        "includes": ["A3/model"],
    },
    {
        "name": "A3 成员 3 模拟推进自测 (EventList/BankSimulation)",
        "sources": [
            "A3/tests/member3_test_simulation.cpp",
            "A3/simulation/bank_simulation.cpp",
            "A3/model/event_list.cpp",
            "A3/model/member2_waiting_queue.cpp",
        ],
        "includes": ["A3/model", "A3"],
    },
    {
        "name": "A3 成员 4 记录与统计自测 (DailyStatistics)",
        "sources": [
            "A3/tests/test_member4_core.cpp",
            "A3/statistics/daily_statistics.cpp",
        ],
        "includes": ["A3/model", "A3"],
    },
    {
        "name": "B5 最佳任务分配求解器自测 (CostMatrix / AssignmentSolver)",
        "sources": [
            "B5/tests/test_b5_assignment.cpp",
            "B5/input/cost_input.cpp",
            "B5/solver/assignment_solver.cpp",
            "B5/output/assignment_output.cpp",
        ],
        "includes": ["B5"],
    },
    {
        "name": "B5 成员 2 求解控制与搜索事件自测 (AssignmentSolver)",
        "sources": [
            "B5/tests/test_member2_solver_control.cpp",
            "B5/solver/assignment_solver.cpp",
        ],
        "includes": ["B5"],
    },
    {
        "name": "B5 成员 3 性能对比自测 (PerformanceBenchmark)",
        "sources": [
            "B5/tests/test_member3_performance.cpp",
            "B5/model/performance.cpp",
            "B5/solver/assignment_solver.cpp",
        ],
        "includes": ["B5"],
    },
]


def _run(cmd: list[str], cwd: Path = ROOT) -> subprocess.CompletedProcess[str]:
    print(f"[cmd] {' '.join(cmd)}")
    return subprocess.run(cmd, cwd=cwd, text=True, encoding="utf-8", errors="replace")


def _find_cxx() -> str:
    """定位 C++17 编译器（优先 g++，其次 clang++）。"""
    for candidate in ("g++", "clang++"):
        found = shutil.which(candidate)
        if found:
            return found
    raise FileNotFoundError("未在 PATH 中找到 g++ 或 clang++，请先配置 C++17 编译器。")


def _uses_qt(path: Path, visited: set[Path] | None = None) -> bool:
    """递归判断源文件或其引用的本地头文件是否依赖 Qt。"""
    if visited is None:
        visited = set()
    resolved = path.resolve()
    if resolved in visited or not resolved.is_file():
        return False
    visited.add(resolved)

    text = resolved.read_text(encoding="utf-8", errors="replace")
    if _QT_INCLUDE_RE.search(text):
        return True
    for inc in _LOCAL_INCLUDE_RE.findall(text):
        candidate = (resolved.parent / inc).resolve()
        if candidate.is_file() and _uses_qt(candidate, visited):
            return True
    return False


def _collect_cpp_files(subdir: str) -> list[Path]:
    base = ROOT / subdir
    if not base.exists():
        return []
    return sorted(p for p in base.rglob("*.cpp") if "build" not in p.parts)


def run_standalone(summary_lines: list[str]) -> int:
    """执行非 Qt C++17 语法检查、独立单测与 B5 占位/实现编译检查。"""
    cxx = _find_cxx()
    flags = ["-std=c++17", "-Wall", "-Wextra", "-Wpedantic"]

    a3_non_qt = [p for p in _collect_cpp_files("A3") if not _uses_qt(p)]
    b5_non_qt = [p for p in _collect_cpp_files("B5") if not _uses_qt(p)]

    summary_lines.append("## C++17 独立编译与单元测试\n")
    summary_lines.append(f"- 编译器：`{cxx}`\n")

    # 1. 语法编译检查：按所属子项目分别指定头文件目录，尽早拦截头文件缺失或告警
    checks = [(p, ["-I", "A3/model", "-I", "A3"]) for p in a3_non_qt] + [
        (p, ["-I", "B5"]) for p in b5_non_qt
    ]
    for src, inc_flags in checks:
        rel = src.relative_to(ROOT).as_posix()
        res = _run([cxx, *flags, *inc_flags, "-fsyntax-only", rel])
        if res.returncode != 0:
            summary_lines.append(f"- ❌ 语法检查失败：`{rel}`\n")
            return res.returncode
    summary_lines.append(f"- ✅ 非 Qt 源码语法与高告警检查通过（共 {len(checks)} 个 `.cpp` 文件）\n")

    # 2. 运行已登记的独立单元测试
    with tempfile.TemporaryDirectory() as tmp:
        tmp_dir = Path(tmp)
        for idx, suite in enumerate(_STANDALONE_SUITES):
            sources = [str(s) for s in suite["sources"]]  # type: ignore[index]
            if not all((ROOT / s).exists() for s in sources):
                continue
            suite_incs: list[str] = []
            for inc in suite["includes"]:  # type: ignore[index]
                suite_incs.extend(["-I", str(inc)])
            exe_name = f"suite_{idx}.exe" if os.name == "nt" else f"suite_{idx}"
            exe_path = tmp_dir / exe_name
            compile_res = _run([cxx, *flags, *suite_incs, *sources, "-o", str(exe_path)])
            if compile_res.returncode != 0:
                summary_lines.append(f"- ❌ 编译失败：{suite['name']}\n")
                return compile_res.returncode
            run_res = _run([str(exe_path)], cwd=ROOT)
            if run_res.returncode != 0:
                summary_lines.append(f"- ❌ 测试失败：{suite['name']}\n")
                return run_res.returncode
            summary_lines.append(f"- ✅ 单元测试通过：{suite['name']}\n")

        # 3. 独立检查链接 B5 的非 Qt 命令行程序，界面由 Qt 构建验证
        b5_main = ROOT / "B5" / "app" / "main.cpp"
        if b5_main.exists() and _MAIN_FN_RE.search(b5_main.read_text(encoding="utf-8")):
            b5_sources = [
                p.relative_to(ROOT).as_posix()
                for p in b5_non_qt
                if "tests" not in p.parts
            ]
            b5_exe = tmp_dir / ("b5_app.exe" if os.name == "nt" else "b5_app")
            b5_res = _run([cxx, *flags, "-I", "B5", *b5_sources, "-o", str(b5_exe)])
            if b5_res.returncode != 0:
                summary_lines.append("- ❌ B5 工程链接构建失败\n")
                return b5_res.returncode
            summary_lines.append(f"- ✅ B5 工程链接构建通过（{len(b5_sources)} 个源文件）\n")
        else:
            summary_lines.append("- ℹ️ B5 仍为占位骨架，已完成语法检查；实现 `main()` 后将自动链接构建\n")

    return 0


def _run_b5_cmake(summary_lines: list[str]) -> int:
    """配置、编译 B5/CMakeLists.txt 并运行 CTest，覆盖命令行程序、求解器单测与 Qt 页面测试。"""
    with tempfile.TemporaryDirectory() as tmp:
        build_dir = Path(tmp) / "build-b5"
        cfg = _run(["cmake", "-S", "B5", "-B", str(build_dir), "-DCMAKE_BUILD_TYPE=Release"])
        if cfg.returncode != 0:
            summary_lines.append("- ❌ `B5/CMakeLists.txt` 配置失败\n")
            return cfg.returncode
        bld = _run(["cmake", "--build", str(build_dir), "--config", "Release"])
        if bld.returncode != 0:
            summary_lines.append("- ❌ `B5` 编译失败\n")
            return bld.returncode
        # B5 至少登记了求解器单测，不允许出现“零测试也通过”的情况
        tst = _run([
            "ctest",
            "--test-dir",
            str(build_dir),
            "-C",
            "Release",
            "--output-on-failure",
            "--no-tests=error",
        ])
        if tst.returncode != 0:
            summary_lines.append("- ❌ `B5` 的 `ctest` 测试失败\n")
            return tst.returncode
    summary_lines.append("- ✅ `B5/CMakeLists.txt` 配置、编译与 `ctest` 全部通过\n")
    return 0


def _run_studio_cmake(summary_lines: list[str]) -> int:
    """配置、编译 studio/CMakeLists.txt 并运行 CTest，验证双模块 Qt Quick 工作台集成。"""
    with tempfile.TemporaryDirectory() as tmp:
        build_dir = Path(tmp) / "build-studio"
        cfg = _run(["cmake", "-S", "studio", "-B", str(build_dir), "-DCMAKE_BUILD_TYPE=Release"])
        if cfg.returncode != 0:
            summary_lines.append("- ❌ `studio/CMakeLists.txt` 配置失败\n")
            return cfg.returncode
        bld = _run(["cmake", "--build", str(build_dir), "--config", "Release"])
        if bld.returncode != 0:
            summary_lines.append("- ❌ `studio` 编译失败\n")
            return bld.returncode
        tst = _run([
            "ctest",
            "--test-dir",
            str(build_dir),
            "-C",
            "Release",
            "--output-on-failure",
            "--no-tests=error",
        ])
        if tst.returncode != 0:
            summary_lines.append("- ❌ `studio` 的 `ctest` 测试失败\n")
            return tst.returncode
    summary_lines.append("- ✅ `studio/CMakeLists.txt` 配置、编译与 `ctest` 全部通过\n")
    return 0


def run_qt_cmake(summary_lines: list[str], artifact_dir: Path | None = None) -> int:
    """依次运行 A3、B5 与 Studio 的 Qt6 + CMake 构建与 CTest，任一子项目失败即返回非零。"""
    summary_lines.append("## Qt6 + CMake 构建验证\n")
    code = _run_a3_qt_cmake(summary_lines, artifact_dir=artifact_dir)
    if code != 0:
        return code
    if (ROOT / "B5" / "CMakeLists.txt").exists():
        code = _run_b5_cmake(summary_lines)
        if code != 0:
            return code
    else:
        summary_lines.append("- ℹ️ 暂未发现 `B5/CMakeLists.txt`，B5 仅执行独立编译检查\n")
    if (ROOT / "studio" / "CMakeLists.txt").exists():
        return _run_studio_cmake(summary_lines)
    return 0


def _run_a3_qt_cmake(summary_lines: list[str], artifact_dir: Path | None = None) -> int:
    """运行 A3 的 Qt6 + CMake 完整构建与 CTest；若尚无 CMakeLists.txt，则用临时探针编译现有 Qt 组件。"""
    a3_cmake = ROOT / "A3" / "CMakeLists.txt"

    if a3_cmake.exists():
        with tempfile.TemporaryDirectory() as tmp:
            build_dir = Path(tmp) / "build-a3"
            cfg = _run(["cmake", "-S", "A3", "-B", str(build_dir), "-DCMAKE_BUILD_TYPE=Release"])
            if cfg.returncode != 0:
                summary_lines.append("- ❌ `A3/CMakeLists.txt` 配置失败\n")
                return cfg.returncode
            bld = _run(["cmake", "--build", str(build_dir), "--config", "Release"])
            if bld.returncode != 0:
                summary_lines.append("- ❌ `A3` 编译失败\n")
                return bld.returncode
            tst = _run([
                "ctest",
                "--test-dir",
                str(build_dir),
                "-C",
                "Release",
                "--output-on-failure",
                "--no-tests=ignore",
            ])
            if tst.returncode != 0:
                summary_lines.append("- ❌ `ctest` 测试失败\n")
                return tst.returncode
            if artifact_dir is not None:
                artifact_dir.mkdir(parents=True, exist_ok=True)
                non_bin_exts = {".a", ".so", ".dylib", ".lib", ".exp", ".pdb", ".ilk", ".obj", ".o", ".cmake", ".txt", ".json", ".log", ".cpp", ".hpp", ".h"}
                for item in build_dir.rglob("*.exe" if os.name == "nt" else "*"):
                    if not item.is_file() or "CMakeFiles" in item.parts or any(p.endswith("_autogen") for p in item.parts):
                        continue
                    if os.name != "nt" and (item.suffix.lower() in non_bin_exts or not os.access(item, os.X_OK)):
                        continue
                    shutil.copy2(item, artifact_dir / item.name)
            summary_lines.append("- ✅ `A3/CMakeLists.txt` 配置、编译与 `ctest` 全部通过\n")
        return 0

    # 尚无正式 CMakeLists.txt：收集所有依赖 Qt 的 .hpp/.cpp/.ui 文件，用临时 CMake 工程验证 MOC 与编译
    qt_sources: list[Path] = []
    for p in _collect_cpp_files("A3"):
        if _uses_qt(p):
            qt_sources.append(p)
            hpp = p.with_suffix(".hpp")
            if hpp.exists():
                qt_sources.append(hpp)
    qt_sources.extend(sorted((ROOT / "A3").rglob("*.ui")))

    if not qt_sources:
        summary_lines.append("- ℹ️ 暂未发现 `A3/CMakeLists.txt` 或 Qt 源码\n")
        return 0

    with tempfile.TemporaryDirectory() as tmp:
        probe_dir = Path(tmp) / "qt_probe"
        build_dir = Path(tmp) / "qt_probe_build"
        probe_dir.mkdir(parents=True, exist_ok=True)

        src_lines = "\n".join(f'    "{p.resolve().as_posix()}"' for p in qt_sources)
        cmake_text = (
            "cmake_minimum_required(VERSION 3.16)\n"
            "project(a3_qt_probe LANGUAGES CXX)\n"
            "set(CMAKE_CXX_STANDARD 17)\n"
            "set(CMAKE_CXX_STANDARD_REQUIRED ON)\n"
            "set(CMAKE_AUTOMOC ON)\n"
            "set(CMAKE_AUTOUIC ON)\n"
            "find_package(Qt6 REQUIRED COMPONENTS Widgets Sql Network)\n"
            "add_library(a3_qt_probe STATIC\n"
            f"{src_lines}\n"
            ")\n"
            "target_include_directories(a3_qt_probe PRIVATE\n"
            f'    "{(ROOT / "A3").resolve().as_posix()}"\n'
            f'    "{(ROOT / "A3" / "model").resolve().as_posix()}"\n'
            ")\n"
            "target_link_libraries(a3_qt_probe PRIVATE Qt6::Widgets Qt6::Sql Qt6::Network)\n"
            "target_compile_options(a3_qt_probe PRIVATE\n"
            "    $<$<CXX_COMPILER_ID:MSVC>:/W4 /utf-8>\n"
            "    $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Wall -Wextra -Wpedantic>\n"
            ")\n"
        )
        (probe_dir / "CMakeLists.txt").write_text(cmake_text, encoding="utf-8")

        cfg = _run(["cmake", "-S", str(probe_dir), "-B", str(build_dir), "-DCMAKE_BUILD_TYPE=Release"])
        if cfg.returncode != 0:
            summary_lines.append("- ❌ Qt6 CMake 探针配置失败\n")
            return cfg.returncode
        bld = _run(["cmake", "--build", str(build_dir), "--config", "Release"])
        if bld.returncode != 0:
            summary_lines.append("- ❌ Qt6 组件编译失败\n")
            return bld.returncode

        rels = ", ".join(f"`{p.relative_to(ROOT).as_posix()}`" for p in qt_sources if p.suffix == ".cpp")
        summary_lines.append(
            f"- ✅ 暂未建 `A3/CMakeLists.txt`，已通过临时 Qt6 探针完成 MOC 与编译校验：{rels}\n"
        )
    return 0


def main() -> int:
    ap = argparse.ArgumentParser(description="A3-B5 C++17 / Qt6 编译与测试运行器")
    ap.add_argument("--mode", choices=["standalone", "qt-cmake"], required=True)
    ap.add_argument("--summary", help="将 Markdown 报告写入指定路径（如 GITHUB_STEP_SUMMARY）")
    ap.add_argument("--artifact-dir", help="在 qt-cmake 模式下收集构建产物到此目录")
    args = ap.parse_args()

    summary_lines: list[str] = []
    if args.mode == "standalone":
        code = run_standalone(summary_lines)
    else:
        artifact_dir = Path(args.artifact_dir).resolve() if args.artifact_dir else None
        code = run_qt_cmake(summary_lines, artifact_dir=artifact_dir)

    report = "".join(summary_lines)
    print(report)
    if args.summary:
        with open(args.summary, "a", encoding="utf-8") as fh:
            fh.write(report + "\n")
    return code


if __name__ == "__main__":
    sys.exit(main())
