"""Contas do build_apk.py que precisam bater com o C++ (script_compiler.hpp). Nao usa SDK nem aparelho."""
import re
import sys
import tempfile
import unittest
from pathlib import Path
from types import SimpleNamespace

sys.path.insert(0, str(Path(__file__).resolve().parent))
import build_apk

MIX = 0x9E3779B97F4A7C15


class BuildApk(unittest.TestCase):
    def test_script_name_is_fnv1a_mixed_with_the_api(self):
        fnv_of_a = 0xAF63DC4C8601EC8C   # vetor publicado do FNV-1a de 64 bits para "a"
        self.assertEqual(build_apk.script_name(b"a", 0), "libscript_%016x.so" % fnv_of_a)
        self.assertEqual(build_apk.script_name(b"a", 16), "libscript_%016x.so" % (fnv_of_a ^ (16 * MIX & build_apk.MASK)))

    def test_cpp_still_uses_the_same_numbers(self):
        cpp = (build_apk.ROOT / "apps/editor/script_compiler.hpp").read_text(encoding="utf-8")
        for number in ("14695981039346656037ull", "1099511628211ull", "0x9E3779B97F4A7C15ull", '"libscript_"'):
            self.assertIn(number, cpp)

    def test_applied_texts_replace_the_raw_scripts(self):
        with tempfile.TemporaryDirectory() as tmp:
            project, applied = Path(tmp) / "jogo", Path(tmp) / "textos"
            (project / "Assets").mkdir(parents=True)
            applied.mkdir()
            (project / "Assets/A.tool.cpp").write_text("float v = 1;", encoding="utf-8")
            (applied / "0.cpp").write_text("float v = 2;", encoding="utf-8")
            self.assertEqual([f.name for f in build_apk.script_files(project)], ["A.tool.cpp"])
            self.assertEqual([f.name for f in build_apk.script_files(project, applied)], ["0.cpp"])

    def test_manifest_has_no_holes_and_escapes_the_label(self):
        text = build_apk.manifest(SimpleNamespace(package="com.a.b", label='Tom & "Jo"', version_code=3, version_name="1.2",
                                                  orientation="sensorLandscape", release=True))
        self.assertIsNone(re.search(r"@[A-Z_]+@", text.split("-->", 1)[1]))
        self.assertIn('android:label="Tom &amp; &quot;Jo&quot;"', text)
        self.assertIn('android:debuggable="false"', text)
        self.assertIn(f'android:minSdkVersion="{build_apk.PLATFORM}"', text)


if __name__ == "__main__":
    unittest.main()
