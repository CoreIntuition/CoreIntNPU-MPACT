"""Regression tests for applying dependency patches under a parent checkout."""

import hashlib
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest


class PrepareTest(unittest.TestCase):

  def setUp(self):
    tmp = tempfile.TemporaryDirectory()
    self.addCleanup(tmp.cleanup)
    root = Path(tmp.name)
    subprocess.run(["git", "init", "-q", root], check=True)
    self.src = root / "build" / "_deps" / "dep-src"
    self.src.mkdir(parents=True)
    self.source = self.src / "file"
    self.source.write_text("one\ntwo\nthree\n")
    self.patch = root / "fix.patch"
    # Incorrect hunk counts require git apply --recount.
    self.patch.write_text("diff --git a/file b/file\n--- a/file\n+++ b/file\n@@ -1,3 +1,4 @@\n"
                          " one\n-two\n+changed\n three\n")
    self.cmd = [sys.executable, Path(__file__).with_name("patch_and_prepare.py"),
                "--src-dir", self.src, "--patches", self.patch]
    self.stamp = self.src / ".coreintnpu_patch_stamp"

  def test_nested_checkout(self):
    for _ in range(2):
      subprocess.run(self.cmd, check=True)
      self.assertEqual(self.source.read_text(), "one\nchanged\nthree\n")

  def test_stale_stamp(self):
    old = hashlib.sha256(b"rewrite_isa=False\n" + self.patch.read_bytes() +
                         b"\n---\n").hexdigest()
    self.stamp.write_text(old + "\n")
    subprocess.run(self.cmd, check=True)
    self.assertEqual(self.source.read_text(), "one\nchanged\nthree\n")
    self.assertNotEqual(self.stamp.read_text().strip(), old)

  def test_unmatched_patch(self):
    self.source.write_text("other\n")
    result = subprocess.run(self.cmd, capture_output=True)
    self.assertNotEqual(result.returncode, 0)
    self.assertFalse(self.stamp.exists())
    self.assertEqual(self.source.read_text(), "other\n")


if __name__ == "__main__":
  unittest.main()
