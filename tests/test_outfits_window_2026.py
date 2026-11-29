"""The redesigned Outfits & Appearance window is wired in. Never builds a viewer."""
import pathlib
import re
import unittest
import xml.etree.ElementTree as ET

NV = pathlib.Path(__file__).resolve().parents[1] / 'source' / 'indra' / 'newview'


class OutfitsWindow(unittest.TestCase):
    def test_window_opens_from_the_outfits_tool(self):
        commands = (NV / 'app_settings' / 'commands.xml').read_text(encoding='utf-8')
        line = next(l for l in commands.splitlines() if 'command name="appearance"' in l)
        self.assertIn('execute_parameters="aelo_outfits"', line)
        registry = (NV / 'llviewerfloaterreg.cpp').read_text(encoding='utf-8')
        self.assertIn('"aelo_outfits", "floater_aelo_outfits.xml"', registry)
        ET.parse(NV / 'skins' / 'default' / 'xui' / 'en' / 'floater_aelo_outfits.xml')
        self.assertIn('llaelooutfits.cpp', (NV / 'CMakeLists.txt').read_text(encoding='utf-8'))
        self.assertIn('<key>AeloFavoriteOutfits</key>', (NV / 'app_settings' / 'settings_per_account.xml').read_text(encoding='utf-8'))

    def test_window_does_what_the_design_shows(self):
        source = (NV / 'llaelooutfits.cpp').read_text(encoding='utf-8')
        for piece in ('wearInventoryCategory(folder, false, false)', 'wearInventoryCategory(folder, false, true)',  # Wear, Add on
                      'updateBaseOutfit()', '"SaveOutfitAs"', 'reorderWearable(link, U32(target))', 'findCOFItemLinks(mDragItem)', 'dropLayer(y)', 'removeItemFromAvatar(item)',
                      'LLAgentWearables::editWearable(item)', 'RPOutfitCards::openStill(outfit, save)',
                      'LLFloaterReg::showInstance("appearance")'):
            self.assertIn(piece, source)

    def test_picture_tool_has_poses_and_takes_dropped_animations(self):
        capture = (NV / 'rpoutfitcards' / 'llrpoutfitcapture.cpp').read_text(encoding='utf-8')
        self.assertIn('{"Wave", 8}, {"Walking", 9}', capture)
        self.assertIn('type != DAD_ANIMATION', capture)
        self.assertIn('gAgentAvatarp->startMotion(mDroppedAnimation)', capture)
        self.assertIn('stopDropped();', capture)
        xml = (NV / 'skins' / 'default' / 'xui' / 'en' / 'floater_aelo_outfit_capture.xml').read_text(encoding='utf-8')
        self.assertEqual(sorted(re.findall(r'name="pose_(\d)"', xml)), ['0', '1', '2', '3', '4', '5'])


if __name__ == '__main__':
    unittest.main()
