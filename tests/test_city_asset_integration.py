"""City delivery integration checks: no build, window or screenshot required."""
from collections import Counter
import json
import math
from pathlib import Path
import unittest

import numpy as np

from test_resource_pack import read_pack
from test_city_layout import city

ROOT = Path(__file__).resolve().parents[1]


class CityAssetIntegrationChecks(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.manifest = json.loads((ROOT/'Resource/Runtime/manifest.json').read_text())
        cls.layout = json.loads((ROOT/'Resource/City/city-layout.json').read_text())
        docs = ROOT/'Resource/IndustrialLowPoly/Documentation'
        cls.catalog = json.loads((docs/'CityAssetCatalog.json').read_text(encoding='utf-8-sig'))
        connections = json.loads((docs/'CityStreetModuleConnections.json').read_text(encoding='utf-8-sig'))
        cls.sockets = {m['id']: m['sockets'] for m in connections['modules']}
        _, cls.models = read_pack((ROOT/'Resource/Runtime/game-assets.sgr').read_bytes())

    def test_every_delivered_lod_uses_the_declared_native_z_basis(self):
        self.assertEqual(len(self.manifest['city_assets']), self.catalog['asset_count'])
        for asset in self.catalog['assets']:
            name = asset['id']
            entry = self.manifest['city_assets'][name]
            self.assertEqual(entry['source_axis'], 'Z')
            for lod in asset['lods']:
                model_name = name if lod['level'] == 0 else name+'_LOD1'
                bounds, vertices, _, bones, clips, _ = self.models[model_name]
                np.testing.assert_allclose(bounds, lod['bounds']['min']+lod['bounds']['max'], atol=.0002)
                self.assertEqual(bones, 0)
                self.assertFalse(clips)
                self.assertGreater(float(bounds[5]), 0)
                self.assertGreaterEqual(float(vertices[:, 2].min()), -.0002)
                np.testing.assert_allclose(np.linalg.norm(vertices[:, 3:6], axis=1), 1, atol=.0002)
            lods = [self.models[n][0] for n in entry['lods']]
            low = np.min([b[:3] for b in lods], axis=0)
            high = np.max([b[3:] for b in lods], axis=0)
            np.testing.assert_allclose(entry['envelope'], [2*max(abs(low[0]), abs(high[0])), 2*max(abs(low[1]), abs(high[1])), high[2]], atol=.0002)

    def test_replacements_keep_address_order_and_duty_population(self):
        original = city.make_city(ROOT, {(b['district'], b['label']): b for b in self.manifest['building_bindings']},
                                  city.CENTERS, city.NAMES, city.LABELS, city.HOUSING, city.district_at)
        self.assertEqual(self.layout['duties'], original['duties'])
        self.assertEqual(len(self.layout['buildings']), len(original['buildings']))
        replaced = 0
        for before, after in zip(original['buildings'], self.layout['buildings']):
            for field in ('district', 'art_district', 'label', 'housing', 'landmark', 'yaw'):
                self.assertEqual(before[field], after[field])
            if not before['landmark']:
                self.assertEqual(before['position'], after['position'])
            if 'replaced_model' in after:
                replaced += 1
                self.assertEqual(after['replaced_model'], before['model'])
                self.assertGreaterEqual(after['scale'], .75)
                self.assertLessEqual(after['scale'], 1)
        self.assertGreater(replaced, 300)
        self.assertEqual(replaced, self.layout['asset_integration']['replaced_buildings'])

    def test_unique_landmarks_and_equipment_match_their_roles(self):
        buildings = self.layout['buildings']
        props = [p for p in self.layout['props'] if p.get('model', '').startswith('C_')]
        used = {b['model'] for b in buildings} | {p['model'] for p in props} | {d['model'] for d in self.layout['details']}
        self.assertNotIn('C_Exchange_ClockTower', used)
        self.assertEqual(sum(b['model'] == 'C_CentralExchange' for b in buildings), 1)
        self.assertEqual(sum(p['model'] == 'C_Ironworks_Stack' for p in props), 2)
        for name in ('C_Harbor_QuayCrane', 'C_Sinhang_GardenPavilion', 'C_ServiceWorkbench_A', 'C_ServiceWorkbench_B',
                     'C_HandCart_A', 'C_HandCart_B', 'C_Cargo_HandPalletJack', 'C_MarketStall_A', 'C_MarketStall_B'):
            self.assertIn(name, used)
        roles = Counter(p['role'] for p in props)
        self.assertGreater(roles['maintenance station'], 5)
        self.assertGreater(roles['logistics loading station'], 5)

    def test_city_prop_envelopes_do_not_block_quests_or_sidewalks(self):
        for p in self.layout['props']:
            if not p.get('model', '').startswith('C_'):
                continue
            w, d, h = self.manifest['city_assets'][p['model']]['envelope']
            angle = math.radians(p['yaw']); c, s = abs(math.cos(angle)), abs(math.sin(angle))
            np.testing.assert_allclose(p['size'], [(w*c+d*s)*p['scale'], (w*s+d*c)*p['scale']], atol=.00005)
            self.assertAlmostEqual(p['height'], h*p['scale']+p['z'], delta=.00005)
            rect = (*p['position'], *p['size'])
            for point in self.layout['quest_points']:
                self.assertFalse(city.rects_overlap(rect, (*point, 0, 0), 1))
            if p['role'] != 'waterfront railing':
                self.assertTrue(all(city.segment_rect_distance(s['from'], s['to'], rect) >= s['width']/2+2.9999 for s in self.layout['streets']), p)

    def test_batched_detail_transforms_enclose_lod_geometry(self):
        cells = Counter()
        for detail in self.layout['details']:
            model = self.models[detail['model']+'_LOD1']
            bounds, vertices = model[:2]
            angle = math.radians(detail['yaw']); c, s = math.cos(angle), math.sin(angle)
            v = vertices[:, :3].copy()
            x, y = v[:, 0].copy(), v[:, 1].copy()
            v[:, 0] = detail['position'][0]+detail['scale']*(x*c-y*s)
            v[:, 1] = detail['position'][1]+detail['scale']*(x*s+y*c)
            v[:, 2] = detail['z']+detail['scale']*v[:, 2]
            self.assertTrue(np.isfinite(v).all())
            self.assertTrue((np.abs(v[:, :2]-detail['position']) <= np.array(detail['size'])/2+.0002).all(), detail)
            self.assertLessEqual(float(v[:, 2].max()), detail['height']+.0002)
            self.assertGreaterEqual(float(v[:, 2].min()), detail['z']-.0002)
            key = (max(0, min(34, int(detail['position'][0]/40))), max(0, min(21, int(detail['position'][1]/40))))
            cells[key] += len(model[2])//3
        self.assertGreater(len(self.layout['details']), 1000)
        self.assertLess(len(cells), len(self.layout['details'])/6)
        self.assertLess(max(cells.values()), 100000)

    def test_curbs_use_authored_sockets_and_driveway_heights(self):
        driveways = []
        for detail in self.layout['details']:
            if 'socket_start' not in detail:
                continue
            angle = math.radians(detail['yaw']); c, s = math.cos(angle), math.sin(angle)
            def world(point):
                return [detail['position'][0]+point[0]*c-point[1]*s, detail['position'][1]+point[0]*s+point[1]*c]
            a, b = self.sockets[detail['model']]
            np.testing.assert_allclose(world(a['position']), detail['socket_start'], atol=.00005)
            np.testing.assert_allclose(world(b['position']), detail['socket_end'], atol=.00005)
            self.assertAlmostEqual(detail['socket_top_start'], detail['z']+a['top_z'])
            self.assertAlmostEqual(detail['socket_top_end'], detail['z']+b['top_z'])
            if detail['role'] == 'accessible driveway curb':
                driveways.append(detail)
        self.assertGreater(len(driveways), 12)
        for i in range(0, len(driveways), 3):
            a, b, c = driveways[i:i+3]
            self.assertEqual([p['model'] for p in (a, b, c)], ['C_Curb_Transition_Left', 'C_Curb_Driveway_2m', 'C_Curb_Transition_Right'])
            np.testing.assert_allclose(a['socket_end'], b['socket_start'], atol=.00005)
            np.testing.assert_allclose(b['socket_end'], c['socket_start'], atol=.00005)
            self.assertAlmostEqual(a['socket_top_end'], b['socket_top_start'])
            self.assertAlmostEqual(b['socket_top_end'], c['socket_top_start'])

    def test_tools_rest_on_the_authored_bench_surface(self):
        tools=[d for d in self.layout['details'] if d['role'] == 'workbench contents']
        self.assertGreater(len(tools), 5)
        for tool in tools:
            parent=next(p for p in self.layout['props'] if p.get('model') == tool['parent_model'] and p['position'] == tool['parent_position'])
            surface=self.manifest['city_assets'][parent['model']]['notes']['work_surface_z']
            self.assertAlmostEqual(tool['z'], surface)
            self.assertEqual(tool['yaw'], parent['yaw'])
            self.assertLess(math.dist(tool['position'],parent['position']), 1)

    def test_waterfront_has_continuous_native_length_modules(self):
        rails = sorted((p for p in self.layout['props'] if p.get('model') == 'C_Railing_4m'), key=lambda p: p['position'][1])
        self.assertEqual(len(rails), 200)
        for a, b in zip(rails, rails[1:]):
            self.assertAlmostEqual(b['position'][1]-a['position'][1], 4)
        self.assertTrue(all(p['scale'] == 1 and p['yaw'] == 90 for p in rails))


if __name__ == '__main__':
    unittest.main()
