"""Profile regression tests. Fixtures use private copies of the local game PE."""
from contextlib import contextmanager
import os
from pathlib import Path
import struct
import tempfile
import unittest

import pefile

from extract_gui import Pattern, ProfileError, extract, header, unique
from gui_signatures import SITE_ANCHORS
from index_gui import labels, operand_target


ROOT = Path(__file__).resolve().parent.parent
GAME = Path(os.getenv("WRSR_TEST_GAME", ROOT / "research" / "test-game"))
HAS_GAME = all((GAME / name).is_file() for name in ("SOVIET64.exe", "C3DDLL64.dll"))


class PatternTests(unittest.TestCase):
    def test_all_matches_and_bounds(self):
        self.assertEqual(list(Pattern("48 8d ?? aa").find(b"\x48\x8d\x07\xaa\x48\x8d\x00\xaa")), [0, 4])
        self.assertFalse(Pattern("?? 8d aa").matches(b"\x8d\xaa", -1))
        with self.assertRaisesRegex(ProfileError, "expected one match, found 2"):
            unique("example", [8, 12])

    def test_rip_operand_target_decoding(self):
        self.assertEqual(operand_target("rax, qword ptr [rip - 0x14]", 100), 80)
        self.assertEqual(operand_target("dword ptr [rip + 0x28]", 100), 140)
        self.assertEqual(operand_target("[rip]", 100), 100)
        self.assertIsNone(operand_target("[rax + 0x18]", 100))


@unittest.skipUnless(HAS_GAME, "set WRSR_TEST_GAME to a supported local game directory")
class ProfileTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.profile = extract(GAME)
        cls.image_path = GAME / "SOVIET64.exe"
        cls.engine_path = GAME / "C3DDLL64.dll"
        cls.image = pefile.PE(str(cls.image_path), fast_load=True)
        (ROOT / "research").mkdir(exist_ok=True)

    @contextmanager
    def fixture(self, game_bytes=None, engine_bytes=None):
        with tempfile.TemporaryDirectory(prefix="profile-fixture-", dir=ROOT / "research") as temporary:
            root = Path(temporary)
            for original, modified in ((self.image_path, game_bytes), (self.engine_path, engine_bytes)):
                copy = root / original.name
                if modified is None:
                    copy.symlink_to(original.resolve())
                else:
                    copy.write_bytes(modified)
            yield root

    def game_edit(self, rva, replacement):
        changed = bytearray(self.image_path.read_bytes())
        offset = self.image.get_offset_from_rva(rva)
        changed[offset:offset + len(replacement)] = replacement
        return changed

    def test_profile_is_reproducible_and_captures_exact_original_instructions(self):
        self.assertEqual(header(self.profile), header(extract(GAME)))
        for name, patch in self.profile["patches"].items():
            with self.subTest(site=name):
                expected = bytes.fromhex(patch["expected"])
                self.assertEqual(self.image.get_data(patch["rva"], len(expected)), expected)
                self.assertEqual(patch["rva"] + len(expected), patch["resume_rva"])

    def test_inspector_call_is_guarded_at_install_instead_of_plugin_startup(self):
        call = self.profile["patches"]["world_gui_call"]
        for guard in self.profile["code_guards"]:
            end = guard["rva"] + len(bytes.fromhex(guard["expected"]))
            with self.subTest(guard=guard["name"]):
                self.assertTrue(end <= call["rva"] or guard["rva"] >= call["resume_rva"])

    def test_game_update_with_shifted_data_reference_is_resolved(self):
        symbols = self.profile["symbols"]
        action = symbols["toolbar_activate"]
        stock = symbols["stock_tool_name"]
        name = b"worker_relocate\0"
        alternative = stock + len(name)
        if self.image.get_data(alternative, len(name)) != name:
            self.skipTest("executable no longer has the adjacent duplicate tool string")
        new_disp = struct.pack("<i", alternative - (action + 7))
        changed = self.game_edit(action + 3, new_disp)
        pe_at = struct.unpack_from("<I", changed, 0x3C)[0]
        struct.pack_into("<I", changed, pe_at + 8, self.profile["game"]["timestamp"] + 1)
        with self.fixture(changed) as game:
            revised = extract(game)
        self.assertEqual(revised["symbols"]["stock_tool_name"], alternative)
        self.assertEqual(revised["symbols"]["toolbar_activate"], action)
        self.assertEqual(revised["game"]["timestamp"], self.profile["game"]["timestamp"] + 1)
        self.assertNotEqual(revised["structure_sha256"], self.profile["structure_sha256"])
        self.assertNotEqual(revised["patches"]["toolbar_activate"]["expected"],
                            self.profile["patches"]["toolbar_activate"]["expected"])

    def test_reject_a_changed_replay_frame_layout(self):
        insert = self.profile["symbols"]["toolbar_insert"]
        changed = self.game_edit(insert + 3, b"\x64")
        with self.fixture(changed) as game:
            with self.assertRaisesRegex(ProfileError, "toolbar_insert: expected one match, found 0"):
                extract(game)

    def test_reject_wrong_branch_despite_matching_byte_pattern(self):
        insert = self.profile["symbols"]["toolbar_insert"]
        old_displacement = struct.unpack("<i", self.image.get_data(insert + 22, 4))[0]
        changed = self.game_edit(insert + 22, struct.pack("<i", old_displacement + 1))
        with self.fixture(changed) as game:
            with self.assertRaisesRegex(ProfileError, "toolbar visible count: expected target"):
                extract(game)

    def test_reject_ambiguous_native_layout_part_in_the_same_owner(self):
        layout = self.profile["symbols"]["building_toolbar"]
        advance = self.profile["symbols"]["toolbar_advance"]
        _, start_delta, _, pattern = SITE_ANCHORS["toolbar_advance"]
        signature = self.image.get_data(advance - start_delta, len(pattern.split()))
        changed = self.game_edit(layout + 0x2000, signature)
        with self.fixture(changed) as game:
            with self.assertRaisesRegex(ProfileError, "toolbar_advance: expected one match, found 2"):
                extract(game)

    def test_language_data_exposes_stock_title_and_menu_item(self):
        english = GAME / "media_soviet" / "sovietEnglish.btf"
        if not english.is_file():
            self.skipTest("no English table installed")
        words = dict(labels(english))
        self.assertIn("main menu", words[599].casefold())
        self.assertEqual(words[600].casefold(), "custom game")


if __name__ == "__main__":
    unittest.main()
