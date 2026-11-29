#!/usr/bin/env python3
"""Source-level safeguards; Android interaction/visual testing is still required."""
import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
JAVA = ROOT / "android/launcher/app/src/main/java/com/revc/game"


def section(text, start, end):
    return text.split(start, 1)[1].split(end, 1)[0]


class MobileUIContract(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.controls = (JAVA / "TouchControlsView.java").read_text(encoding="utf-8")
        cls.activity = (JAVA / "GameActivity.java").read_text(encoding="utf-8")

    def test_context_labels_are_english_and_match_actions(self):
        cutscene = section(self.controls, "private void layoutCutscene()", "private void layoutMenu(")
        menu = section(self.controls, "private void layoutMenu(", "private void layoutOnFoot(")
        foot = section(self.controls, "private void layoutOnFoot(", "private void layoutVehicle(")
        vehicle = section(self.controls, "private void layoutVehicle(", "private void placeCircle(")
        for body, button, label in [
            (cutscene, "CROSS", "SKIP"), (menu, "TRIANGLE", "BACK"),
            (foot, "L3", "CROUCH"), (foot, "R3", r"LOOK\nBACK"),
            (foot, "DPAD_RIGHT", "SHOULDER"),
            (vehicle, "L2", r"LOOK\nLEFT"), (vehicle, "R2", r"LOOK\nRIGHT"),
            (vehicle, "R3", r"SIDE\nMISSION"),
        ]:
            self.assertIn('b(BTN_%s).label = "%s";' % (button, label), body)
        self.assertIn('editMode ? "DONE" :', self.controls)
        self.assertNotRegex(self.controls, r'"(?:ATRAS|SALTAR|CORRER|AGACHAR|LISTO|MISIÓN)')

    def test_control_mapping_and_editor_contract(self):
        self.assertIn('getSharedPreferences("touch_controls_layout"', self.controls)
        self.assertIn('nativeSetButton(btn.id, pressed)', self.controls)
        self.assertIn('setPressed(btn, true)', self.controls)
        self.assertIn('setPressed(btn, false)', self.controls)
        self.assertIn('nativeSkipCutscene()', self.controls)
        self.assertIn('rightStick.grabZone.set(midX, areaTop, areaRight, areaBottom)', self.controls)
        self.assertIn('nativeIsControllerConnected()', self.controls)
        self.assertIn('cutout.getSafeInsetLeft()', self.controls)
        self.assertIn('cutout.getSafeInsetRight()', self.controls)

    def test_legible_text_controls_and_english_permission_message(self):
        self.assertIn('SURFACE_COLOR = Color.rgb(12, 25, 35)', self.controls)
        self.assertIn('btn.pressed ? PRESSED_COLOR : SURFACE_COLOR', self.controls)
        self.assertIn('btn.hitRect.height() - 8f, baseLabelSize', self.controls)
        self.assertIn('setShadowLayer', self.controls)
        self.assertIn('Allow access to all files, then reopen reVC.', self.activity)
        self.assertIn('Copy your game files to: Internal storage/', self.activity)
        self.assertNotRegex(self.activity, r'Concedé|Copiá|Almacenamiento interno')

    def test_text_surface_contrast_on_white_scene(self):
        # Conservative static check: no shadow, white background behind the
        # translucent surfaces. This is not a substitute for device validation.
        def luminance(rgb):
            components = [c / 255.0 for c in rgb]
            linear = [v / 12.92 if v <= 0.04045 else ((v + 0.055) / 1.055) ** 2.4 for v in components]
            return sum(v * weight for v, weight in zip(linear, (0.2126, 0.7152, 0.0722)))

        for name, alpha in [("SURFACE_COLOR", 190), ("PRESSED_COLOR", 235)]:
            match = re.search(name + r" = Color\.rgb\((\d+), (\d+), (\d+)\)", self.controls)
            self.assertIsNotNone(match)
            rgb = [int(c) for c in match.groups()]
            blended = [(c * alpha + 255 * (255 - alpha)) / 255 for c in rgb]
            self.assertGreaterEqual(1.05 / (luminance(blended) + 0.05), 4.5)
        self.assertIn('fillPaint.setAlpha(btn.pressed ? 235 : 190)', self.controls)

    def test_readme_no_longer_has_the_spanish_fork_section(self):
        readme = (ROOT / "README.md").read_text(encoding="utf-8")
        self.assertIn('About this fork: revc-android-port-evolved', readme)
        self.assertNotRegex(readme, r'Sobre este fork|Arreglos aplicados|Problemas conocidos')
        self.assertIn('angle_gl_driver_selection_pkgs/values', readme)
        self.assertIn('`ANDROID_x32`', readme)


if __name__ == "__main__":
    unittest.main()
