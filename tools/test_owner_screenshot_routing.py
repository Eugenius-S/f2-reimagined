"""Guard the shared owner screenshot route until a graphical playtest runs."""
from pathlib import Path
import re
import unittest

SOURCE = Path(__file__).resolve().parents[1] / "ce" / "src"


def shared_input_route():
    source = (SOURCE / "input.cc").read_text(encoding="utf-8")
    return source.split("int inputPollEvents(bool runTickers)", 1)[1].split("int inputGetInput()", 1)[0]


class OwnerScreenshotRoutingTest(unittest.TestCase):
    def test_region_mark_is_dispatched_before_any_modal_window(self):
        shared = shared_input_route()
        self.assertLess(shared.index("v3 == KEY_CTRL_F12"), shared.index("_GNW_check_menu_bars(v3)"))
        mark = shared.split("v3 == KEY_CTRL_F12)", 1)[1].split("// Plain F12", 1)[0]
        self.assertIn("while (owner_shot::markMode())", mark)
        self.assertIn("owner_shot::handleKey(key)", mark)
        self.assertNotIn("_process_bk()", mark)
        self.assertNotIn("processBackground(", mark)
        self.assertNotIn("_win_check_all_buttons", mark)

    def test_shared_input_route_is_used_by_input_and_dialogue(self):
        source = (SOURCE / "input.cc").read_text(encoding="utf-8")
        wrapper = source.split("int inputGetInput()", 1)[1].split("\n}", 1)[0]
        self.assertRegex(wrapper, r"^\s*\{\s*return inputPollEvents\(true\);\s*$")
        dialog = (SOURCE / "game_dialog.cc").read_text(encoding="utf-8")
        dialog = dialog.split("int gameDialogProcessUI()\n", 1)[1].split("\n}", 1)[0]
        self.assertRegex(
            dialog,
            r"const bool split = scene::dialogueMaySplitPacing\(\s*"
            r"dialogMode == GAME_DIALOG_MODE_TALK && dialogSwitchMode == GAME_DIALOG_MODE_NONE\);\s*"
            r"int keyCode = inputPollEvents\(pacing.tick\(getTicks\(\), split\)\);",
        )

    def test_regions_keep_screen_rectangle_without_local_projection(self):
        source = (SOURCE / "devtools" / "owner_shot.cc").read_text(encoding="utf-8")
        mark = source.split("void enterMarkMode(", 1)[1].split("void exitMarkMode()", 1)[0]
        self.assertNotIn("mark failed: the 3D view is not up", mark)
        regions = source.split("std::string buildRegionsJson()", 1)[1].split("void drawMarkOnPixels", 1)[0]
        self.assertNotIn('return "null"', regions)
        self.assertIn("gMarkTilePositions.size()", regions)

    def test_local_options_keep_3d_but_transitions_still_block_it(self):
        view = (SOURCE / "scene" / "scene_view.cc").read_text(encoding="utf-8")
        state = view.split("PreviewRuntimeState runtimeState()", 1)[1].split("const char* blockReasonName", 1)[0]
        self.assertRegex(state, r"const bool modal = .*GameMode::kOptions")
        self.assertRegex(state, r"const bool coveringTransition = .*GameMode::kWorldmap.*GameMode::kSaveGame.*GameMode::kLoadGame")
        self.assertIn("coveringTransition, dialogueTransition", state)

    def test_game_hotkeys_pass_devtools_even_in_flight_and_mark_stays_modal(self):
        dev = (SOURCE / "devtools" / "devtools.cc").read_text(encoding="utf-8")
        handler = dev.split("bool handleKey(int key)", 1)[1]
        guard = "key == KEY_CTRL_F12 || key == KEY_CTRL_F11 || (gFlying && key == KEY_CTRL_F10)"
        self.assertLess(handler.index(guard), handler.index("if (!gEnabled)"))
        self.assertNotIn("if (key == KEY_CTRL_F12)", handler)
        game = (SOURCE / "game.cc").read_text(encoding="utf-8").split("int gameHandleKey(", 1)[1]
        self.assertLess(game.index("owner_shot::markMode()"), game.index("devtools::handleKey(eventCode)"))
        self.assertLess(game.index("devtools::handleKey(eventCode)"), game.index("owner_shot::handleKey(eventCode)", game.index("devtools::handleKey(eventCode)")))

    def test_plain_f12_runs_before_modal_dispatch_and_preserves_region_mark(self):
        shared = shared_input_route()
        route = re.search(
            r"if\s*\(!gameIsMapper\(\) && v3 == KEY_F12 && !owner_shot::markMode\(\)\)\s*"
            r"\{\s*owner_shot::requestPresentedShot\(\);\s*return -1;",
            shared,
        )
        self.assertIsNotNone(route)
        self.assertLess(route.start(), shared.index("_GNW_check_menu_bars(v3)"))

    def test_f2_keeps_original_volume_and_mapper_keeps_its_keys(self):
        shared = shared_input_route()
        self.assertNotIn("v3 == KEY_F2", shared)
        self.assertIn("!gameIsMapper() && v3 == KEY_CTRL_F12", shared)
        game = (SOURCE / "game.cc").read_text(encoding="utf-8")
        self.assertIn("gIsMapper = isMapper", game)
        self.assertIn("case KEY_F2:\n        gameSoundSetMasterVolume(gameSoundGetMasterVolume() - 2047);", game)

    def test_plain_f12_does_not_confirm_region(self):
        source = (SOURCE / "devtools" / "owner_shot.cc").read_text(encoding="utf-8")
        mark = source.split("bool handleKey(int key)", 1)[1].split("if (key == KEY_CTRL_F9", 1)[0]
        save = mark.split("if (key == KEY_RETURN", 1)[1].split("if (key == KEY_ESCAPE", 1)[0]
        self.assertIn("key == KEY_CTRL_F12", save)
        self.assertNotIn("key == KEY_F12", save)

    def test_f12_captures_the_composited_frame_before_swap(self):
        source = (SOURCE / "svga.cc").read_text(encoding="utf-8")
        ogl = source.split("static void swapSceneFrame()", 1)[1].split("\n}", 1)[0]
        self.assertLess(ogl.index("captureRequestedPresentedShot"), ogl.index("scene_renderer::swap"))
        self.assertIn("captureRequestedPresentedShot();\n    SDL_RenderPresent", source)
        shot = (SOURCE / "devtools" / "owner_shot.cc").read_text(encoding="utf-8")
        self.assertIn("capturePresentedFrameBuffer(pixels", shot)

    def test_held_f12_does_not_create_new_requests(self):
        source = (SOURCE / "input.cc").read_text(encoding="utf-8")
        self.assertIn("e.key.repeat && (rawKey == SDL_SCANCODE_F12", source)
        self.assertIn("key == SDL_SCANCODE_F12 || owner_shot::suppressKeyRepeat(key)", source)

    def test_modal_loops_do_not_have_separate_legacy_f12_paths(self):
        for name in ("automap", "options", "pipboy", "preferences"):
            with self.subTest(menu=name):
                source = (SOURCE / (name + ".cc")).read_text(encoding="utf-8")
                self.assertIn("inputGetInput()", source)
                self.assertNotIn("KEY_F12", source)


if __name__ == "__main__":
    unittest.main()
