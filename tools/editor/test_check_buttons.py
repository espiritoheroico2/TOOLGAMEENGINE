#!/usr/bin/env python3
"""Autoteste do check_buttons.py."""
import unittest

import check_buttons as cb


class Buttons(unittest.TestCase):
    def test_finds_definitions_only(self):
        code = "  void addButton(int x) {\n  }\nvoid Panel::button(float x, int w) {\n}\nvoid addButton(int x);\n  addButton(3);\n"
        self.assertEqual(cb.find(code), ["addButton", "button"])

    def test_ignores_mouse_and_multiline_call(self):
        self.assertEqual(cb.find("void onButton(int b) {\n}\n  if (x) button(1, 2);\n"), [])

    def test_only_growth_is_reported(self):
        base = {"a.hpp": ["button"], "b.hpp": ["button", "smallButton"]}
        self.assertEqual(cb.grown({"a.hpp": ["button"], "b.hpp": ["button"]}, base), [])
        self.assertEqual(len(cb.grown({"a.hpp": ["button", "x"], "c.hpp": ["button"]}, base)), 2)


if __name__ == "__main__":
    unittest.main()
