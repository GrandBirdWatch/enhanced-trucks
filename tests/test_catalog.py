import json
from pathlib import Path
import re
import unittest


class TestCatalog(unittest.TestCase):
    def test_language_slots_and_format_arguments(self):
        path = Path(__file__).resolve().parents[1] / "common/GameTextCatalog.inc"
        keys = set()
        for line in path.read_text(encoding="utf-8").splitlines():
            if not line.strip() or line.startswith("//"):
                continue
            key, values = line.removeprefix("ET_TEXT(").removesuffix(")").split(",", 1)
            self.assertNotIn(key, keys)
            keys.add(key)
            row = json.loads("[" + values + "]")
            self.assertEqual(len(row), 13, key)
            args = r"%[-+0-9.]*[lhz]*[diuxXfsgc]"
            for text in row:
                self.assertTrue(text.strip(), key)
                self.assertEqual(re.findall(args, text), re.findall(args, row[0]), key)
        self.assertTrue(keys)
