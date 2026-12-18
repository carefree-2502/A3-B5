"""代码风格、中文注释与仓库卫生门禁（纯 Python 标准库实现，供本地自查与 CI 使用）。

为什么要有这道门禁：
1. 团队跨 Windows / Linux、Qt Creator / VS Code / MinGW / MSVC 协作，若只把编码、缩进和
   注释规范写在 CONTRIBUTING.md，新人或 AI 辅助提交很容易引入 BOM、Tab、英文大段注释或
   本机垃圾文件；
2. A3 明确规定队列与有序事件链表必须手写节点与指针，不能用 std::queue / std::priority_queue /
   std::multimap 替代。门禁把能机械验证的部分自动卡住，减少人工 review 负担。

用法：
    python -X utf8 tools/gates/style_gate.py                # 检查全仓库
    python -X utf8 tools/gates/style_gate.py --json         # 输出 JSON
    python -X utf8 tools/gates/style_gate.py --repo-hygiene # 同时校验 git 已跟踪文件清单
    python -X utf8 tools/gates/style_gate.py A3/model       # 仅检查指定路径
"""
from __future__ import annotations

import argparse
import ast
import fnmatch
import io
import json
import re
import subprocess
import sys
import tokenize
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]

_SKIP_DIRS = {
    ".git",
    "__pycache__",
    ".pytest_cache",
    "build",
    "out",
    ".vs",
    ".vscode",
    ".idea",
    ".venv",
    "venv",
    "node_modules",
}

_CPP_EXTS = {".h", ".hpp", ".c", ".cc", ".cpp", ".cxx"}
_HEADER_EXTS = {".h", ".hpp"}
_TEXT_EXTS = _CPP_EXTS | {".py", ".md", ".yml", ".yaml", ".csv", ".txt", ".ui", ".cmake", ".qml"}
_TEXT_NAMES = {"CMakeLists.txt", ".gitignore", ".gitattributes", ".clang-format", "LICENSE"}

# 仅在繁体中出现、简体和常见代码文本不使用的字形（与同仓库风格规范对齐）
_TRADITIONAL_ONLY = set("這們說會對實關點裡從應來與")
_CJK = re.compile(r"[\u4e00-\u9fff]")
_CPP_PRAGMA_COMMENT = re.compile(
    r"^(NOLINT|clang-format|pragma\b|TODO\b|FIXME\b|NOTE\b|XXX\b|namespace\b|Qt\b|noqa\b|type:|SPDX-License-Identifier)",
    re.I,
)
_PY_PRAGMA_COMMENT = re.compile(r"^(noqa|type:|pragma|fmt:|ruff:|pylint:|isort:)", re.I)
_PROSE = re.compile(r"(?:\b[A-Za-z]{2,}\b[ ,']+){3,}[A-Za-z]{2,}")
_CODE_HINT = re.compile(r"[=|{}\[\]()<>→←/\\_.:;`\"*+@#$%^&~0-9-]")

# 必须手写链表节点的模块文件（禁止使用 STL/Qt 现成队列或有序关联容器）
_MANUAL_DS_FILES = (
    "A3/model/member2_waiting_queue.hpp",
    "A3/model/member2_waiting_queue.cpp",
    "A3/model/event_list.hpp",
    "A3/model/event_list.cpp",
)
_FORBIDDEN_DS_PATTERNS: list[tuple[re.Pattern[str], str]] = [
    (re.compile(r"#\s*include\s*<\s*(queue|map|set|unordered_map|unordered_set|list|forward_list|deque|QQueue)\s*>"),
     "手写数据结构模块禁止引入现成队列/有序容器头文件"),
    (re.compile(r"\bstd::(?:queue|priority_queue|multimap|map|set|list|forward_list|deque)\b"),
     "手写数据结构模块禁止使用 STL 队列/链表/映射容器替代"),
    (re.compile(r"\bQQueue\b"),
     "手写数据结构模块禁止使用 QQueue 替代"),
]

# 禁止被 git 跟踪的文件/目录规则
_FORBIDDEN_TRACKED_DIRS = (
    ".codex/",
    ".claude/",
    ".gemini/",
    ".cursor/",
    ".windsurf/",
    ".agent/",
    ".agents/",
    ".vscode/",
    ".vs/",
    ".idea/",
    "build/",
    "__pycache__/",
)
_FORBIDDEN_TRACKED_GLOBS = ("*.exe", "*.dll", "*.o", "*.obj", "*.user", "*.db", "*.sqlite", "*.sqlite3", "*.docx", "*.pdf", "*.pyc", "*.pyo")


def _rel(path: Path) -> str:
    return str(path.relative_to(ROOT)).replace("\\", "/")


def _should_skip(path: Path) -> bool:
    rel_parts = path.relative_to(ROOT).parts
    return any(part in _SKIP_DIRS or part.startswith("cmake-build-") for part in rel_parts)


def iter_files(targets: list[str]) -> list[Path]:
    """收集待检查的文本/源码文件列表。"""
    paths = [Path(t).resolve() for t in targets] if targets else [ROOT]
    seen: set[Path] = set()
    out: list[Path] = []
    for base in paths:
        candidates = [base] if base.is_file() else sorted(base.rglob("*"))
        for path in candidates:
            if not path.is_file() or path in seen or _should_skip(path):
                continue
            if path.suffix.lower() in _TEXT_EXTS or path.name in _TEXT_NAMES:
                seen.add(path)
                out.append(path)
    return out


def _is_prose_comment(body: str, pragma_re: re.Pattern[str]) -> bool:
    """判断注释是否为无中文的纯英文说明性段落（代码片段与工具指令除外）。"""
    if _CJK.search(body) or pragma_re.match(body.strip()):
        return False
    if not _PROSE.search(body):
        return False
    # 句末句号不是代码符号，避免英文长句因末尾带点而绕过中文注释检查
    body_without_sentence_dot = re.sub(r"\.(?=\s|$)", "", body)
    return not _CODE_HINT.search(body_without_sentence_dot)


def _check_text_basics(raw: bytes, rel: str) -> tuple[str | None, list[dict]]:
    """检查 UTF-8 编码、无 BOM、无孤立 CR、行尾空白、Tab 缩进及末尾换行。"""
    issues: list[dict] = []

    def add(line: int, code: str, msg: str) -> None:
        issues.append({"file": rel, "line": line, "code": code, "message": msg})

    if raw.startswith(b"\xef\xbb\xbf"):
        add(1, "bom", "文件带有 UTF-8 BOM，请保存为 UTF-8 无 BOM")
    try:
        text = raw.decode("utf-8")
    except UnicodeDecodeError as exc:
        add(1, "encoding", f"文件不是合法 UTF-8 编码：{exc}")
        return None, issues

    text = text.replace("\r\n", "\n")
    if "\r" in text:
        add(1, "lone_cr", "出现孤立的 CR 换行符")
    if text and not text.endswith("\n"):
        add(text.count("\n") + 1, "final_newline", "文件末尾缺少换行符")
    if text.endswith("\n\n"):
        add(text.count("\n"), "final_newline", "文件末尾存在多余空行")

    for lineno, line in enumerate(text.split("\n"), 1):
        if line != line.rstrip(" \t"):
            add(lineno, "trailing_ws", "存在行尾空白")
        indent = line[: len(line) - len(line.lstrip(" \t"))]
        if "\t" in indent:
            add(lineno, "tab_indent", "缩进使用了 Tab，请改为空格")

    return text, issues


def scan_cpp(text: str) -> tuple[list[tuple[int, str, str]], str]:
    """扫描 C/C++ 源码，提取注释并输出剥离注释与字符串字面量后的纯代码文本。"""
    comments: list[tuple[int, str, str]] = []
    code_chars: list[str] = []
    i = 0
    n = len(text)
    line = 1

    while i < n:
        ch = text[i]

        # 单行注释
        if ch == "/" and i + 1 < n and text[i + 1] == "/":
            start_line = line
            j = text.find("\n", i + 2)
            if j == -1:
                j = n
            comments.append((start_line, "line", text[i:j]))
            i = j
            continue

        # 块注释
        if ch == "/" and i + 1 < n and text[i + 1] == "*":
            start_line = line
            j = text.find("*/", i + 2)
            if j == -1:
                raw_comment = text[i:]
                newlines = raw_comment.count("\n")
                comments.append((start_line, "block", raw_comment))
                code_chars.extend("\n" * newlines)
                line += newlines
                i = n
            else:
                raw_comment = text[i : j + 2]
                newlines = raw_comment.count("\n")
                comments.append((start_line, "block", raw_comment))
                code_chars.extend("\n" * newlines)
                line += newlines
                i = j + 2
            continue

        # 原始字符串字面量 R"delim(...)delim"
        if ch == "R" and i + 1 < n and text[i + 1] == '"':
            prev = text[i - 1] if i > 0 else " "
            # 排除标识符后缀（如 fooR"..."），允许 u8R / uR / UR / LR 前缀
            prefix_ok = (not prev.isalnum() and prev != "_") or (
                text[max(0, i - 2) : i] == "u8" or prev in ("u", "U", "L")
            )
            if prefix_ok:
                paren_pos = text.find("(", i + 2)
                if paren_pos != -1 and paren_pos - (i + 2) <= 16:
                    delim = text[i + 2 : paren_pos]
                    if not any(c in delim for c in " \t\n\\)"):
                        end_token = ")" + delim + '"'
                        end_pos = text.find(end_token, paren_pos + 1)
                        if end_pos != -1:
                            literal = text[i : end_pos + len(end_token)]
                            newlines = literal.count("\n")
                            code_chars.append('""')
                            code_chars.extend("\n" * newlines)
                            line += newlines
                            i = end_pos + len(end_token)
                            continue

        # 普通字符串或字符字面量
        if ch in ('"', "'"):
            quote = ch
            code_chars.append(quote)
            i += 1
            while i < n:
                c = text[i]
                if c == "\\" and i + 1 < n:
                    if text[i + 1] == "\n":
                        line += 1
                        code_chars.append("\n")
                    i += 2
                    continue
                if c == "\n":
                    line += 1
                    code_chars.append("\n")
                    i += 1
                    break
                if c == quote:
                    i += 1
                    break
                i += 1
            code_chars.append(quote)
            continue

        if ch == "\n":
            line += 1
        code_chars.append(ch)
        i += 1

    return comments, "".join(code_chars)


def _check_cpp(text: str, rel: str, suffix: str) -> list[dict]:
    """检查 C/C++ 头文件守卫、注释规范与手写数据结构红线。"""
    issues: list[dict] = []

    def add(line: int, code: str, msg: str) -> None:
        issues.append({"file": rel, "line": line, "code": code, "message": msg})

    comments, code_only = scan_cpp(text)

    if suffix in _HEADER_EXTS and code_only.strip():
        if not re.search(r"^\s*#\s*pragma\s+once\b", code_only, re.M):
            add(1, "header_guard", "非空头文件缺少 `#pragma once`")

    for lineno, kind, raw in comments:
        if kind == "line":
            is_divider = bool(re.match(r"^//[-=*~]{2,}\s*$", raw))
            if raw != "//" and not raw.startswith(("// ", "///", "//!")) and not is_divider:
                add(lineno, "comment_marker", "单行注释应在 `//` 后留一个空格")
            body = raw.lstrip("/").strip()
        else:
            if not raw.startswith(("/** ", "/**\n", "/*!", "/* ", "/*\n")) and raw != "/**/":
                add(lineno, "comment_marker", "块注释应在 `/*` 后留空格或换行")
            inner = raw[2:-2] if raw.endswith("*/") else raw[2:]
            body = re.sub(r"(?m)^\s*\*+\s?", "", inner).strip()

        bad = sorted({ch for ch in body if ch in _TRADITIONAL_ONLY})
        if bad:
            add(lineno, "traditional_chars", f"注释出现繁体专用字：{''.join(bad)}")
        if _is_prose_comment(body, _CPP_PRAGMA_COMMENT):
            add(lineno, "comment_language", f"请使用简体中文撰写说明性注释：{body[:60]}")

    if rel in _MANUAL_DS_FILES:
        for pattern, msg in _FORBIDDEN_DS_PATTERNS:
            match = pattern.search(code_only)
            if match:
                line_num = code_only[: match.start()].count("\n") + 1
                add(line_num, "forbidden_container", f"{msg}（命中 `{match.group(0)}`）")

    return issues


def _check_python(text: str, rel: str) -> list[dict]:
    """检查 Python 脚本自身的代码与中文注释规范。"""
    issues: list[dict] = []

    def add(line: int, code: str, msg: str) -> None:
        issues.append({"file": rel, "line": line, "code": code, "message": msg})

    try:
        tree = ast.parse(text)
    except SyntaxError as exc:
        add(exc.lineno or 1, "syntax", f"Python 语法错误：{exc.msg}")
        return issues

    doc = ast.get_docstring(tree)
    if not doc:
        add(1, "module_docstring", "Python 模块缺少 docstring（请说明用途和原因）")
    elif not _CJK.search(doc):
        add(1, "docstring_language", "Python 模块 docstring 应使用简体中文")

    if "from __future__ import annotations" not in text:
        add(1, "future_annotations", "缺少 `from __future__ import annotations`")

    for tok in tokenize.generate_tokens(io.StringIO(text).readline):
        if tok.type != tokenize.COMMENT:
            continue
        lineno, comment = tok.start[0], tok.string
        if lineno == 1 and comment.startswith("#!"):
            continue
        if not re.match(r"#(?: |$)", comment) and not comment.startswith("#:"):
            add(lineno, "comment_marker", "注释应以 `# ` 开头")
        body = comment.lstrip("#").strip()
        bad = sorted({ch for ch in body if ch in _TRADITIONAL_ONLY})
        if bad:
            add(lineno, "traditional_chars", f"注释出现繁体专用字：{''.join(bad)}")
        if _is_prose_comment(body, _PY_PRAGMA_COMMENT):
            add(lineno, "comment_language", f"请使用简体中文撰写说明性注释：{body[:60]}")

    return issues


def check_file(path: Path) -> list[dict]:
    """对单个文件执行编码、空白、C++/Python 风格与注释检查。"""
    rel = _rel(path)
    raw = path.read_bytes()
    text, issues = _check_text_basics(raw, rel)
    if text is None:
        return issues

    suffix = path.suffix.lower()
    if suffix in _CPP_EXTS:
        issues.extend(_check_cpp(text, rel, suffix))
    elif suffix == ".py":
        issues.extend(_check_python(text, rel))
    return issues


def check_repo_hygiene() -> list[dict]:
    """检查 git 已跟踪文件中是否误入禁止入库的产物、本机配置或二进制文件。"""
    try:
        proc = subprocess.run(
            ["git", "-C", str(ROOT), "ls-files"],
            check=True,
            capture_output=True,
            text=True,
            encoding="utf-8",
        )
    except (OSError, subprocess.CalledProcessError) as exc:
        return [{"file": ".", "line": 1, "code": "git_ls_files", "message": f"无法执行 git ls-files：{exc}"}]

    issues: list[dict] = []
    for rel in proc.stdout.splitlines():
        if any(rel.startswith(prefix) or f"/{prefix}" in rel for prefix in _FORBIDDEN_TRACKED_DIRS):
            issues.append({"file": rel, "line": 1, "code": "tracked_junk", "message": "禁止跟踪本地配置/构建目录"})
            continue
        name = Path(rel).name
        if (name == ".env" or name.startswith(".env.")) and name != ".env.example":
            issues.append({"file": rel, "line": 1, "code": "tracked_secret", "message": "禁止跟踪 .env 环境变量文件"})
            continue
        if any(fnmatch.fnmatch(name, pat) for pat in _FORBIDDEN_TRACKED_GLOBS):
            issues.append({"file": rel, "line": 1, "code": "tracked_junk", "message": "禁止跟踪编译产物、数据库或个人二进制文件"})
    if (ROOT / "A3" / "README.md").exists():
        issues.append({"file": "A3/README.md", "line": 1, "code": "duplicate_readme", "message": "不应保留重复的 A3/README.md，请以根目录 README.md 为准"})
    return issues


def main() -> int:
    ap = argparse.ArgumentParser(description="A3-B5 代码风格、中文注释与仓库卫生门禁")
    ap.add_argument("paths", nargs="*", help="仅检查指定文件或目录（默认全仓库）")
    ap.add_argument("--json", action="store_true", help="以 JSON 格式输出结果")
    ap.add_argument("--repo-hygiene", action="store_true", help="同时校验 git 跟踪树卫生状况")
    args = ap.parse_args()

    files = iter_files(args.paths)
    issues = [issue for path in files for issue in check_file(path)]
    if args.repo_hygiene:
        issues.extend(check_repo_hygiene())

    if args.json:
        print(json.dumps({"files": len(files), "issues": issues}, ensure_ascii=False, indent=2))
    else:
        for issue in issues:
            print(f"{issue['file']}:{issue['line']}: {issue['code']} {issue['message']}")
        counts: dict[str, int] = {}
        for issue in issues:
            counts[issue["code"]] = counts.get(issue["code"], 0) + 1
        verdict = "PASS" if not issues else "FAIL"
        summary = f"[style_gate] {verdict}：{len(files)} 个文件，违规 {len(issues)}"
        if counts:
            summary += f" {counts}"
        print(summary)
    return 1 if issues else 0


if __name__ == "__main__":
    sys.exit(main())
