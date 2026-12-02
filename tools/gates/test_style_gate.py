"""style_gate.py 的单元测试与反控用例（确保真违规必报错、正常代码不误伤）。

用法：
    python -X utf8 -m unittest tools/gates/test_style_gate.py -v
"""
from __future__ import annotations

import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import style_gate


class StyleGateTests(unittest.TestCase):
    """覆盖正常 C++ 代码与各类典型违规反例。"""

    def _check_text(self, rel: str, content: bytes | str) -> list[dict]:
        with tempfile.TemporaryDirectory() as tmp:
            tmp_root = Path(tmp)
            target = tmp_root / rel
            target.parent.mkdir(parents=True, exist_ok=True)
            data = content.encode("utf-8") if isinstance(content, str) else content
            target.write_bytes(data)

            orig_root = style_gate.ROOT
            try:
                style_gate.ROOT = tmp_root
                return style_gate.check_file(target)
            finally:
                style_gate.ROOT = orig_root

    def test_valid_cpp_with_urls_and_raw_strings(self) -> None:
        code = (
            "#pragma once\n"
            "\n"
            "#include <string>\n"
            "\n"
            "namespace a3 {\n"
            "// 正常中文注释：外部字符串里的网址和双斜杠不应被当成注释\n"
            'inline const char* url = "https://example.com/a/b";\n'
            'inline const char* raw = R"delim(// this is raw string text, not a comment)delim";\n'
            "} // namespace a3\n"
        )
        self.assertEqual(self._check_text("A3/model/sample.hpp", code), [])

    def test_rejects_bom_and_tab_and_trailing_ws(self) -> None:
        raw = b"\xef\xbb\xbf#pragma once\n\tint x = 0;  \n"
        issues = self._check_text("A3/model/bad.hpp", raw)
        codes = {item["code"] for item in issues}
        self.assertIn("bom", codes)
        self.assertIn("tab_indent", codes)
        self.assertIn("trailing_ws", codes)

    def test_rejects_missing_pragma_once_on_non_empty_header(self) -> None:
        code = "struct Foo { int x; };\n"
        issues = self._check_text("A3/model/no_guard.hpp", code)
        self.assertEqual([item["code"] for item in issues], ["header_guard"])

    def test_allows_placeholder_only_header_without_pragma_once(self) -> None:
        code = "// 占位注释：待补充声明。\n"
        self.assertEqual(self._check_text("B5/model/placeholder.hpp", code), [])

    def test_rejects_english_prose_and_missing_space_after_slashes(self) -> None:
        code = (
            "#pragma once\n"
            "//bad comment spacing\n"
            "// This helper computes the waiting time for every customer.\n"
            "int f();\n"
        )
        issues = self._check_text("A3/model/comments.hpp", code)
        codes = [item["code"] for item in issues]
        self.assertIn("comment_marker", codes)
        self.assertIn("comment_language", codes)

    def test_rejects_traditional_chinese_chars(self) -> None:
        code = "// 這段註釋不應該使用繁體\nint x = 1;\n"
        issues = self._check_text("A3/model/trad.cpp", code)
        self.assertEqual([item["code"] for item in issues], ["traditional_chars"])

    def test_rejects_stl_queue_in_manual_ds_but_allows_comment_mention(self) -> None:
        bad_code = (
            "#include <queue>\n"
            "// 手写队列\n"
            "std::queue<int> q;\n"
        )
        issues = self._check_text("A3/model/member2_waiting_queue.cpp", bad_code)
        self.assertTrue(any(item["code"] == "forbidden_container" for item in issues))

        good_comment = (
            "// 手写节点：不使用 std::queue 或 std::priority_queue。\n"
            "struct Node { int v; Node* next; };\n"
        )
        self.assertEqual(self._check_text("A3/model/event_list.hpp", "#pragma once\n" + good_comment), [])


if __name__ == "__main__":
    unittest.main()
