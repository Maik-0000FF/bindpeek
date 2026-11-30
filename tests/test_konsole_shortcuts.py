# SPDX-FileCopyrightText: 2026 Shlomo Hess
# SPDX-License-Identifier: GPL-3.0-or-later
"""Acceptance tests for the read-only saved-override probe."""
import json
import os
from pathlib import Path
import random
import socket
import subprocess
import sys
import tempfile
import unittest

SCRIPT = Path(__file__).resolve().parents[1] / "scripts/konsole-shortcuts.py"


class ProbeTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.home = Path(self.temp.name)
        self.data = self.home / "data"
        self.folder = self.data / "kxmlgui5" / "konsole"
        self.folder.mkdir(parents=True)

    def run_probe(self, *args):
        env = dict(os.environ, HOME=str(self.home), XDG_DATA_HOME=str(self.data))
        return subprocess.run(
            [sys.executable, "-I", str(SCRIPT), *args],
            env=env,
            capture_output=True,
            text=True,
            timeout=5,
        )

    def test_missing_files_do_not_claim_no_shortcuts(self):
        result = self.run_probe("--json")
        self.assertEqual(result.returncode, 0, result.stderr)
        report = json.loads(result.stdout)
        self.assertEqual(report["scope"], "saved-overrides-only")
        self.assertEqual(report["entries"], [])
        self.assertFalse(report["defaults_inspected"])
        result = self.run_probe()
        self.assertIn("No saved overrides found", result.stdout)
        self.assertIn("defaults NOT inspected", result.stdout)

    def test_reads_real_saved_actions_not_menu_references(self):
        source = self.folder / "sessionui.rc"
        original = b"""<?xml version="1.0"?>
<!DOCTYPE gui SYSTEM "kpartgui.dtd">
<gui name="konsole"><MenuBar><Action name="not_a_binding" shortcut="Fake"/></MenuBar>
<ActionProperties scheme="Default">
<Action name="edit_copy" shortcut="Ctrl+Alt+Shift+C"/>
<Action name="edit_paste" shortcut=""/>
<Action name="multi" shortcut="Ctrl+K, Ctrl+C; Alt+C"/>
<Action name="only_text" text="Not a binding"/>
</ActionProperties>
<ActionProperties scheme="Other"><Action name="edit_copy" shortcut="Alt+C"/></ActionProperties>
</gui>"""
        source.write_bytes(original)
        (self.folder / "konsoleui.rc").write_text(
            '<gui><ActionProperties><Action name="new-window" shortcut="Alt+N"/></ActionProperties></gui>'
        )
        result = self.run_probe("--json")
        self.assertEqual(result.returncode, 0, result.stderr)
        report = json.loads(result.stdout)
        entries = report["entries"]
        self.assertEqual(len(entries), 5)
        copy = next(
            e
            for e in entries
            if e["action"] == "edit_copy" and e["scheme"] == "Default"
        )
        self.assertEqual(copy["shortcut"], "Ctrl+Alt+Shift+C")
        self.assertEqual(copy["source"], str(source))
        self.assertTrue(
            next(e for e in entries if e["action"] == "edit_paste")["disabled"]
        )
        self.assertEqual(
            next(e for e in entries if e["action"] == "multi")["shortcut"],
            "Ctrl+K, Ctrl+C; Alt+C",
        )
        self.assertEqual(source.read_bytes(), original)
        self.assertIn("active scheme NOT determined", self.run_probe().stdout)

    def test_explicit_data_home_and_relative_xdg_fallback(self):
        source = self.folder / "sessionui.rc"
        source.write_text(
            '<gui><ActionProperties><Action name="edit_copy" shortcut="Alt+C"/></ActionProperties></gui>'
        )
        result = self.run_probe("--data-home", str(self.data), "--json")
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(json.loads(result.stdout)["entries"][0]["shortcut"], "Alt+C")
        result = self.run_probe("--data-home", "relative", "--json")
        self.assertNotEqual(result.returncode, 0)
        self.assertEqual(result.stdout, "")
        env = dict(os.environ, HOME=str(self.home), XDG_DATA_HOME="relative")
        result = subprocess.run(
            [sys.executable, "-I", str(SCRIPT), "--json"],
            env=env,
            capture_output=True,
            text=True,
        )
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(
            json.loads(result.stdout)["data_home"], str(self.home / ".local/share")
        )
        self.assertTrue(json.loads(result.stdout)["warnings"])

    def test_bad_sources_fail_cleanly_without_partial_output(self):
        (self.folder / "konsoleui.rc").write_text(
            '<gui><ActionProperties><Action name="valid" shortcut="Alt+V"/></ActionProperties></gui>'
        )
        source = self.folder / "sessionui.rc"
        for payload in [
            b"<gui>",
            b"<notgui/>",
            b'<!DOCTYPE gui [<!ENTITY x "expanded">]><gui/>',
            b"\x00".join([b"<", b"!", b"E", b"N", b"T", b"I", b"T", b"Y"]),
            b"x" * (1024 * 1024 + 1),
        ]:
            with self.subTest(payload=payload[:40]):
                source.write_bytes(payload)
                result = self.run_probe("--json")
                self.assertEqual(result.returncode, 2)
                self.assertEqual(result.stdout, "")
                self.assertIn("error:", result.stderr)
                self.assertNotIn("Traceback", result.stderr)
        source.unlink()
        source.mkdir()
        result = self.run_probe("--json")
        self.assertEqual(result.returncode, 2)
        self.assertEqual(result.stdout, "")
        self.assertNotIn("Traceback", result.stderr)

    def test_rereads_symlink_target_without_changing_it(self):
        target = self.home / "tracked-sessionui.rc"
        source = self.folder / "sessionui.rc"
        source.symlink_to(target)
        for shortcut in ("Alt+C", "Ctrl+Alt+Shift+C", ""):
            original = f'<gui><ActionProperties><Action name="edit_copy" shortcut="{shortcut}"/></ActionProperties></gui>'
            target.write_text(original)
            result = self.run_probe("--json")
            self.assertEqual(result.returncode, 0, result.stderr)
            entry = json.loads(result.stdout)["entries"][0]
            self.assertEqual(entry["shortcut"], shortcut)
            self.assertEqual(entry["disabled"], shortcut == "")
            self.assertTrue(source.is_symlink())
            self.assertEqual(target.read_text(), original)
        target.unlink()
        result = self.run_probe("--json")
        self.assertEqual(result.returncode, 2)
        self.assertIn("broken symlink", result.stderr)

    def test_system_data_dirs_are_not_misrepresented_as_user_overrides(self):
        system = self.home / "system"
        folder = system / "kxmlgui5" / "konsole"
        folder.mkdir(parents=True)
        (folder / "sessionui.rc").write_text(
            '<gui><ActionProperties><Action name="system_default" shortcut="Alt+D"/></ActionProperties></gui>'
        )
        env = dict(
            os.environ,
            HOME=str(self.home),
            XDG_DATA_HOME=str(self.data),
            XDG_DATA_DIRS=str(system),
        )
        result = subprocess.run(
            [sys.executable, "-I", str(SCRIPT), "--json"],
            env=env,
            capture_output=True,
            text=True,
        )
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(json.loads(result.stdout)["entries"], [])

    def test_help(self):
        result = self.run_probe("--help")
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("--data-home", result.stdout)

    def test_unicode_and_xml_character_references(self):
        source = self.folder / "sessionui.rc"
        source.write_text(
            '<gui><ActionProperties scheme="עברית"><Action name="העתקה" shortcut="Ctrl+Ö &amp; Alt+&lt;"/></ActionProperties></gui>',
            encoding="utf-8",
        )
        result = self.run_probe("--json")
        self.assertEqual(result.returncode, 0, result.stderr)
        entry = json.loads(result.stdout)["entries"][0]
        self.assertEqual(entry["action"], "העתקה")
        self.assertEqual(entry["scheme"], "עברית")
        self.assertEqual(entry["shortcut"], "Ctrl+Ö & Alt+<")

    def test_utf16_saved_xml_and_utf8_bom(self):
        source = self.folder / "sessionui.rc"
        for encoding in ("utf-16", "utf-8-sig"):
            with self.subTest(encoding=encoding):
                declaration = "UTF-16" if encoding == "utf-16" else "UTF-8"
                xml = f'<?xml version="1.0" encoding="{declaration}"?><gui><ActionProperties><Action name="copy" shortcut="Ctrl+Ö"/></ActionProperties></gui>'
                source.write_bytes(xml.encode(encoding))
                result = self.run_probe("--json")
                self.assertEqual(result.returncode, 0, result.stderr)
                self.assertEqual(
                    json.loads(result.stdout)["entries"][0]["shortcut"], "Ctrl+Ö"
                )

    def test_exact_size_limit_accepts_valid_xml(self):
        source = self.folder / "sessionui.rc"
        source.write_bytes(
            b"<gui>" + b" " * (1024 * 1024 - len(b"<gui></gui>")) + b"</gui>"
        )
        result = self.run_probe("--json")
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(json.loads(result.stdout)["sources"], [str(source)])

    def test_deleting_saved_file_removes_old_records(self):
        source = self.folder / "sessionui.rc"
        source.write_text(
            '<gui><ActionProperties><Action name="copy" shortcut="Alt+C"/></ActionProperties></gui>'
        )
        self.assertEqual(len(json.loads(self.run_probe("--json").stdout)["entries"]), 1)
        source.unlink()
        result = self.run_probe("--json")
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(json.loads(result.stdout)["entries"], [])

    @unittest.skipIf(os.getuid() == 0, "Root bypasses normal read permissions")
    def test_unreadable_file_fails_without_partial_output(self):
        source = self.folder / "sessionui.rc"
        source.write_text("<gui/>")
        source.chmod(0)
        try:
            result = self.run_probe("--json")
            self.assertEqual(result.returncode, 2)
            self.assertEqual(result.stdout, "")
            self.assertNotIn("Traceback", result.stderr)
            self.assertIn("Permission denied", result.stderr)
        finally:
            source.chmod(0o600)

    def test_fifo_rejected_without_waiting_for_a_writer(self):
        source = self.folder / "sessionui.rc"
        os.mkfifo(source)
        result = self.run_probe("--json")
        self.assertEqual(result.returncode, 2)
        self.assertIn("not a regular file", result.stderr)

    def test_symlink_loop_is_a_clean_error(self):
        source = self.folder / "sessionui.rc"
        source.symlink_to(source.name)
        result = self.run_probe("--json")
        self.assertEqual(result.returncode, 2)
        self.assertEqual(result.stdout, "")
        self.assertNotIn("Traceback", result.stderr)

    def test_does_not_fetch_external_dtd(self):
        with socket.socket() as listener:
            listener.bind(("127.0.0.1", 0))
            listener.listen(1)
            listener.settimeout(0.05)
            port = listener.getsockname()[1]
            source = self.folder / "sessionui.rc"
            source.write_text(
                f'<!DOCTYPE gui SYSTEM "http://127.0.0.1:{port}/never-fetch"><gui/>'
            )
            result = self.run_probe("--json")
            self.assertEqual(result.returncode, 0, result.stderr)
            with self.assertRaises(socket.timeout):
                listener.accept()

    def test_external_entities_and_utf16_entities_rejected(self):
        secret = self.home / "not-for-probe.txt"
        secret.write_text("PRIVATE_SENTINEL_MUST_NOT_APPEAR")
        source = self.folder / "sessionui.rc"
        for encoding in ("utf-8", "utf-16"):
            with self.subTest(encoding=encoding):
                xml = f'<?xml version="1.0" encoding="{encoding}"?><!DOCTYPE gui [<!ENTITY x SYSTEM "{secret.as_uri()}">]><gui><ActionProperties><Action name="copy" shortcut="&x;"/></ActionProperties></gui>'
                source.write_bytes(xml.encode(encoding))
                result = self.run_probe("--json")
                self.assertEqual(result.returncode, 2)
                self.assertIn("entity declarations", result.stderr)
                self.assertNotIn(secret.read_text(), result.stdout + result.stderr)

    def test_read_only_file_and_directory_contents_unchanged(self):
        source = self.folder / "sessionui.rc"
        original = b'<gui><ActionProperties><Action name="copy" shortcut="Ctrl+C"/></ActionProperties></gui>'
        source.write_bytes(original)
        source.chmod(0o444)
        before = source.stat()
        files = sorted(p.relative_to(self.home) for p in self.home.rglob("*"))
        for args in ((), ("--json",)):
            result = self.run_probe(*args)
            self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(source.read_bytes(), original)
        after = source.stat()
        self.assertEqual(
            (before.st_mode, before.st_size, before.st_mtime_ns),
            (after.st_mode, after.st_size, after.st_mtime_ns),
        )
        self.assertEqual(
            sorted(p.relative_to(self.home) for p in self.home.rglob("*")), files
        )

    def test_randomized_shortcut_roundtrips(self):
        # Generated fixtures, NOT captured application data or device evidence.
        from xml.sax.saxutils import quoteattr

        rng = random.Random(20261130)
        source = self.folder / "sessionui.rc"
        alphabet = 'ABC012+;, <>"&Öא'
        for index in range(100):
            shortcut = "".join(
                rng.choice(alphabet) for _ in range(rng.randrange(0, 65))
            )
            source.write_text(
                f'<gui><ActionProperties><Action name="action_{index}" shortcut={quoteattr(shortcut)}/></ActionProperties></gui>',
                encoding="utf-8",
            )
            result = self.run_probe("--json")
            self.assertEqual(result.returncode, 0, result.stderr)
            entry = json.loads(result.stdout)["entries"][0]
            self.assertEqual(entry["action"], f"action_{index}")
            self.assertEqual(entry["shortcut"], shortcut)
            self.assertEqual(entry["disabled"], not shortcut)

    def test_empty_data_home_uses_home_default(self):
        fallback = self.home / ".local/share/kxmlgui5/konsole"
        fallback.mkdir(parents=True)
        (fallback / "sessionui.rc").write_text("<gui/>")
        env = dict(os.environ, HOME=str(self.home), XDG_DATA_HOME="")
        result = subprocess.run(
            [sys.executable, "-I", str(SCRIPT), "--json"],
            env=env,
            capture_output=True,
            text=True,
            timeout=5,
        )
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(
            json.loads(result.stdout)["sources"], [str(fallback / "sessionui.rc")]
        )

    def test_explicit_data_home_takes_precedence_over_environment(self):
        other = self.home / "other-data"
        result = self.run_probe("--data-home", str(other), "--json")
        self.assertEqual(result.returncode, 0, result.stderr)
        report = json.loads(result.stdout)
        self.assertEqual(report["data_home"], str(other))
        self.assertEqual(report["entries"], [])

    def test_unknown_cli_flag_fails_cleanly(self):
        result = self.run_probe("--not-a-real-flag")
        self.assertEqual(result.returncode, 2)
        self.assertEqual(result.stdout, "")
        self.assertIn("unrecognized arguments", result.stderr)

    def test_unknown_xml_encoding_is_a_clean_error(self):
        source = self.folder / "sessionui.rc"
        source.write_bytes(b'<?xml version="1.0" encoding="made-up-encoding"?><gui/>')
        result = self.run_probe("--json")
        self.assertEqual(result.returncode, 2)
        self.assertEqual(result.stdout, "")
        self.assertIn("invalid XML", result.stderr)
        self.assertNotIn("Traceback", result.stderr)

    def test_human_output_escapes_control_characters_but_json_preserves_raw(self):
        source = self.folder / "sessionui.rc"
        source.write_text(
            '<gui><ActionProperties scheme="Default&#10;FAKE"><Action name="copy&#10;FAKE" shortcut="Ctrl+C&#x9b;2J"/></ActionProperties></gui>',
            encoding="utf-8",
        )
        report = json.loads(self.run_probe("--json").stdout)
        self.assertEqual(report["entries"][0]["action"], "copy\nFAKE")
        self.assertEqual(report["entries"][0]["shortcut"], "Ctrl+C\u009b2J")
        result = self.run_probe()
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertNotIn("\u009b", result.stdout)
        self.assertNotIn("copy\nFAKE", result.stdout)
        self.assertIn("copy\\u000aFAKE", result.stdout)
        self.assertIn("Ctrl+C\\u009b2J", result.stdout)

    def test_broken_ancestor_symlinks_fail_instead_of_looking_empty(self):
        for level in ("data-home", "kxmlgui5", "konsole"):
            with self.subTest(level=level):
                data = self.home / f"broken-{level}"
                link = data
                if level in ("kxmlgui5", "konsole"):
                    link = link / "kxmlgui5"
                if level == "konsole":
                    link = link / "konsole"
                link.parent.mkdir(parents=True, exist_ok=True)
                link.symlink_to(
                    self.home / "nonexistent-target", target_is_directory=True
                )
                result = self.run_probe("--data-home", str(data), "--json")
                self.assertEqual(result.returncode, 2)
                self.assertEqual(result.stdout, "")
                self.assertIn("broken symlink", result.stderr)
                self.assertNotIn("Traceback", result.stderr)

    def test_valid_ancestor_symlink_reads_without_replacing_it(self):
        source = self.folder / "sessionui.rc"
        original = '<gui><ActionProperties><Action name="copy" shortcut="Alt+C"/></ActionProperties></gui>'
        source.write_text(original)
        alias = self.home / "linked-data-home"
        alias.symlink_to(self.data, target_is_directory=True)
        result = self.run_probe("--data-home", str(alias), "--json")
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(json.loads(result.stdout)["entries"][0]["shortcut"], "Alt+C")
        self.assertTrue(alias.is_symlink())
        self.assertEqual(source.read_text(), original)


if __name__ == "__main__":
    unittest.main()
