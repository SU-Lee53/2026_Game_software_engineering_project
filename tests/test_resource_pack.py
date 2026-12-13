"""Numerical resource checks; never build, launch or capture the game."""
import hashlib
import json
from pathlib import Path
import struct
import unittest
import xml.etree.ElementTree as ET

import numpy as np

ROOT = Path(__file__).resolve().parents[1]
RUNTIME = ROOT / "Resource/Runtime"


def read_pack(data):
    offset = 0
    def take(size):
        nonlocal offset
        if offset + size > len(data):
            raise ValueError("Truncated pack")
        result = data[offset:offset+size]; offset += size
        return result
    def u32(): return struct.unpack("<I", take(4))[0]
    def string():
        length = u32()
        if not 0 < length <= 128: raise ValueError("Invalid name")
        return take(length).decode("utf-8")
    if take(8) != b"SGRPACK1" or u32() != 2: raise ValueError("Invalid header")
    size, layers, count = u32(), u32(), u32()
    if size != 256 or not 0 < layers <= 64 or not 0 < count <= 512: raise ValueError("Invalid counts")
    names = [string() for _ in range(layers)]
    take(size * size * layers * 4)
    models = {}
    for _ in range(count):
        name = string()
        bounds = np.frombuffer(take(24), "<f4")
        source = string()
        nv, ni, nb, nc = u32(), u32(), u32(), u32()
        if nv > 500000 or ni > 1500000 or nb > 32 or nc > 32: raise ValueError("Invalid model counts")
        vertices = np.frombuffer(take(nv * 84), "<f4").reshape(nv, 21)
        indices = np.frombuffer(take(ni * 4), "<u4")
        clips = {}
        for _ in range(nc):
            clip = string(); frames = u32(); duration = struct.unpack("<f", take(4))[0]
            matrices = np.frombuffer(take(frames * (nb + 1) * 64), "<f4").reshape(frames, nb+1, 4, 4).transpose(0, 1, 3, 2)
            clips[clip] = (duration, matrices)
        if name in models: raise ValueError("Duplicate asset")
        models[name] = (bounds, vertices, indices, nb, clips, source)
    if offset != len(data): raise ValueError("Trailing data")
    return names, models


class ResourcePackChecks(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.data = (RUNTIME / "game-assets.sgr").read_bytes()
        cls.manifest = json.loads((RUNTIME / "manifest.json").read_text(encoding="utf-8-sig"))
        cls.textures, cls.models = read_pack(cls.data)

    def test_pack_matches_manifest_and_sources(self):
        self.assertEqual(hashlib.sha256(self.data).hexdigest(), self.manifest["pack_sha256"])
        self.assertEqual(set(self.models), set(self.manifest["assets"]))
        self.assertEqual(self.textures, self.manifest["texture_layers"])
        self.assertEqual(hashlib.sha256((ROOT / "SimpleGame/ResourceBindings.h").read_bytes()).hexdigest(), self.manifest["bindings_sha256"])
        for path, digest in self.manifest["sources"].items():
            with self.subTest(path=path):
                self.assertEqual(hashlib.sha256((ROOT / path).read_bytes()).hexdigest(), digest)

    def test_facade_ao_follows_the_overhang_footprints(self):
        pixel_offset = 24 + sum(4 + len(name.encode("utf-8")) for name in self.textures)
        pixels = np.frombuffer(self.data, np.uint8, count=len(self.textures) * 256 * 256 * 4,
                               offset=pixel_offset).reshape(-1, 256, 256, 4)
        maps = {}
        for name, (_, vertices, indices, _, _, _) in self.models.items():
            tags = np.modf(vertices[:, 12])[0]
            marked = tags >= .5
            if not marked.any():
                continue
            self.assertTrue(name.startswith("V_"))
            faces = tags[indices.reshape(-1, 3)]
            self.assertTrue((faces == faces[:, :1]).all(), name)
            layer, = np.unique(np.rint((tags[marked] - .5) * 128).astype(int))
            self.assertTrue(self.textures[layer].startswith("FacadeAO_"))
            maps[name] = pixels[layer, :, :, 3]

        def visibility(name, x, z):
            return maps[name][int((z + 1) * 16), int((x + 8) * 16)]

        cafe = "V_Market_Cafe"
        self.assertLess(visibility(cafe, 0, 2.20), visibility(cafe, 0, 1.60))
        self.assertLess(visibility(cafe, 0, 1.60), visibility(cafe, 0, 1.00))
        self.assertEqual(visibility(cafe, 0, 2.55), 255)  # Above the fabric.
        apartments = "V_Market_Apartments"
        self.assertLess(visibility(apartments, -2, 2.68), 180)
        self.assertEqual(visibility(apartments, 0, 2.68), 255)  # Gap between balconies.

    def test_row_house_window_panels_keep_their_identity_across_lods(self):
        atlas = self.textures.index("City_SharedAtlas")
        for variant, count in (("A", 18), ("B", 30), ("C", 30)):
            panel_sets = []
            for suffix in ("", "_LOD1"):
                name = f"C_RowHouse_{variant}{suffix}"
                _, vertices, indices, *_ = self.models[name]
                faces = indices.reshape(-1, 3)
                windows = (vertices[:, 12] == atlas) & (vertices[:, 6:8] < 0.25).all(axis=1)
                self.assertTrue((windows[faces] == windows[faces[:, :1]]).all(), name)
                corners = vertices[faces[windows[faces[:, 0]]]]
                # Match the shader's local panel center and storey on all three corners.
                right = np.stack((-corners[:, :, 4], corners[:, :, 3]), axis=2)
                center = corners[:, :, :2] - right * (corners[:, :, 6:7] * 256 - 32) * (1.5 / 58)
                keys = np.floor(np.concatenate((center + 0.5, corners[:, :, 2:3] / 3), axis=2))
                self.assertTrue((keys == keys[:, :1]).all(), name)
                panels, frequency = np.unique(keys[:, 0], axis=0, return_counts=True)
                self.assertEqual(len(panels), count, name)
                self.assertTrue((frequency == 2).all(), name)
                panel_sets.append(panels)
            np.testing.assert_array_equal(*panel_sets)

    def test_scooter_pack_has_seated_rider_and_centered_wheels(self):
        textures, parts = read_pack((RUNTIME / "scooter.sgr").read_bytes())
        self.assertEqual(textures, self.textures[:1])
        self.assertEqual(set(parts), {"ScooterBody", "ScooterRider", "ScooterFrontWheel", "ScooterRearWheel"})
        for name, (bounds, vertices, indices, _, _, _) in parts.items():
            with self.subTest(part=name):
                self.assertTrue(np.isfinite(vertices).all())
                self.assertLess(indices.max(), len(vertices))
                np.testing.assert_allclose(bounds[:3], vertices[:, :3].min(axis=0))
                np.testing.assert_allclose(bounds[3:], vertices[:, :3].max(axis=0))
                np.testing.assert_allclose(np.linalg.norm(vertices[:, 3:6], axis=1), 1, atol=1e-4)
                self.assertTrue((vertices[:, 12] == 0).all())
                if name.endswith("Wheel"):
                    np.testing.assert_allclose(bounds[[1, 2, 4, 5]], [-.25, -.25, .25, .25], atol=.002)
        self.assertGreater(parts["ScooterRider"][0][5], parts["ScooterBody"][0][5])

    def test_indices_weights_normals_and_gpu_limits(self):
        for name, (bounds, v, ids, bones, clips, source) in self.models.items():
            with self.subTest(asset=name):
                self.assertTrue(np.isfinite(v).all())
                self.assertTrue(np.isfinite(bounds).all())
                self.assertTrue((bounds[:3] <= bounds[3:]).all())
                self.assertEqual(len(ids) % 3, 0)
                self.assertLess(int(ids.max()), len(v))
                self.assertTrue((v[:, 12] >= 0).all() and (v[:, 12] < len(self.textures)).all())
                np.testing.assert_allclose(np.linalg.norm(v[:, 3:6], axis=1), 1, atol=1e-4)
                np.testing.assert_allclose(v[:, 17:21].sum(axis=1), 1, atol=1e-5)
                self.assertTrue((v[:, 17:21] >= 0).all())
                self.assertTrue((v[:, 13:17] >= 0).all() and (v[:, 13:17] < max(1, bones)).all())
                self.assertLessEqual(bones, 32)
                for duration, matrices in clips.values():
                    self.assertGreater(duration, 0)
                    self.assertTrue(np.isfinite(matrices).all())
                    np.testing.assert_allclose(matrices[:, :, 3, :], np.broadcast_to([0, 0, 0, 1], matrices[:, :, 3, :].shape), atol=1e-5)

    def test_every_world_category_and_district_has_a_resource(self):
        required = {"H_Civilian", "H_Worker", "H_Security", "H_Survivor", "G_Camera", "G_Bag", "G_Pistol", "G_Baton", "G_Car",
            "G_Bench", "G_FieldQuarters", "V_PhoneRelay", "V_Checkpoint_Barrier", "R_Handset", "R_CarryBox", "G_Medicine", "G_Ammunition", "G_Crystal", "G_Planter", "G_Chimney", "G_Wall", "G_Cargo",
            "N_AshTree", "N_PineTree", "N_DeadTree", "P_Crate_Wood", "P_Streetlight", "P_ConcreteBarrier", "N_Water_2x2", "N_CanalWater_2x2", "N_Log", "N_Ground_Soil_2x2"}
        required |= {f"N_Rock_{i}" for i in range(1, 4)}
        required |= {x["model"] for x in self.manifest["building_bindings"]}
        required |= {f"R_Resident_{d}_{slot}" for d in range(5) for slot in range(20)}
        required |= {f"R_Field_{f}_{slot}" for f in range(1, 6) for slot in range(6)}
        required |= {f"R_Garrison_{f}_{slot}" for f in range(1, 6) for slot in range(4)}
        presets = json.loads((ROOT / "Resource/IndustrialLowPoly/Documentation/NPCDistrictAssembly.json").read_text(encoding="utf-8-sig"))["presets"]
        required |= set(presets)
        self.assertFalse(required - self.models.keys())
        self.assertTrue({"grass", "asphalt", "concrete", "brick", "rust", "water", "wood"} <= {n.removesuffix("_BaseColor") for n in self.textures})

    def test_human_locomotion_loops_and_hand_attachment(self):
        expected = {"H_Idle", "H_Walk", "H_Run", "H_Attack", "H_TurnBase", "H_Surrender", "H_AimIdle", "H_AimWalk", "H_AimRun", "H_WorkIdle", "H_Talk", "H_CarryWalk", "H_GuardIdle", "H_PhoneCall", "H_Shelter"}
        for name in ("H_Civilian", "H_Worker", "H_Security", "H_Survivor"):
            bounds, vertices, _, bones, clips, source = self.models[name]
            if source != "-": clips = self.models[source][4]
            with self.subTest(model=name):
                self.assertEqual(bones, 24)
                self.assertTrue(expected <= clips.keys())
                for clip in ("H_Idle", "H_Walk", "H_Run", "H_AimIdle", "H_AimWalk", "H_AimRun", "H_WorkIdle", "H_Talk", "H_CarryWalk", "H_GuardIdle", "H_PhoneCall", "H_Shelter"):
                    duration, matrices = clips[clip]
                    np.testing.assert_allclose(matrices[0], matrices[-1], atol=2e-5)
                    # Skin every vertex numerically; check coordinates, foot
                    # height and the socket remain inside the exported bounds.
                    for frame in matrices:
                        blend = np.einsum("nv,nvij->nij", vertices[:, 17:21], frame[vertices[:, 13:17].astype(int)])
                        posed = np.einsum("nij,nj->ni", blend, np.c_[vertices[:, :3], np.ones(len(vertices))])[:, :3]
                        self.assertTrue((posed.min(axis=0) >= bounds[:3] - 1e-4).all())
                        self.assertTrue((posed.max(axis=0) <= bounds[3:] + 1e-4).all())
                        self.assertGreater(float(posed[:, 2].min()), -.35)
                        self.assertTrue(np.isfinite(frame[-1]).all())

    def test_water_ripple_has_thickness_and_loops(self):
        for name in ("N_Water_2x2", "N_CanalWater_2x2"):
            bounds, _, _, _, clips, _ = self.models[name]
            self.assertGreater(float(bounds[5] - bounds[2]), .01)
            self.assertLess(float(bounds[5] - bounds[2]), .3)
            for _, matrices in clips.values():
                np.testing.assert_allclose(matrices[0], matrices[-1], atol=1e-5)

    def test_all_current_exports_are_audited(self):
        root = ROOT / "Resource/IndustrialLowPoly"
        actual = {p.relative_to(root).as_posix() for p in (root / "Exports").rglob("*.glb")}
        self.assertEqual(set(self.manifest["audit"]["files"]), actual)
        self.assertEqual(self.manifest["audit"]["export_count"], len(actual))
        self.assertFalse(self.manifest["audit"]["screen_review"])
        self.assertEqual(len([x for x in actual if x.startswith("Exports/Dogs/Presets/")]), 4)

    def test_animation_libraries_are_shared_without_chains(self):
        shared = 0
        for name, (_, _, _, bones, clips, source) in self.models.items():
            if source == "-": continue
            shared += 1
            self.assertIn(source, self.models)
            library = self.models[source]
            self.assertEqual(library[5], "-")
            self.assertEqual(bones, library[3])
            self.assertTrue(library[4])
            self.assertFalse(clips)
        self.assertGreaterEqual(shared, 170)

    def test_exact_building_labels_and_asymmetric_detail_bounds(self):
        docs = ROOT / "Resource/IndustrialLowPoly/Documentation"
        villages = json.loads((docs / "VillageAssetMap.json").read_text(encoding="utf-8-sig"))
        expected = {(d["district_id"], label, value["id"]) for d in villages["districts"] for label, value in d["buildings_by_exact_game_label"].items()}
        actual = {(x["district"], x["label"], x["model"]) for x in self.manifest["building_bindings"]}
        self.assertEqual(expected, actual)
        self.assertEqual(len(actual), 43)
        for binding in self.manifest["building_bindings"]:
            low, high = self.models[binding["model"]][0][:3], self.models[binding["model"]][0][3:]
            np.testing.assert_allclose(binding["envelope"], [2*max(abs(low[0]), abs(high[0])), 2*max(abs(low[1]), abs(high[1])), high[2]], atol=1e-5)
        self.assertFalse(any(name.startswith("G_Block") for name in self.models))
        buildings = json.loads((docs / "VillageBuildings.json").read_text(encoding="utf-8-sig"))
        for district in buildings["districts"].values():
            for building in district:
                bounds = self.models[building["id"]][0]
                np.testing.assert_allclose(bounds, building["bounds_m"]["min"] + building["bounds_m"]["max"], atol=2e-4)
                # All details must fit a centred game parcel without moving the
                # authored door away from X=0; scaling is uniform on all axes.
                sx = sy = min(1.65, 12 / max(abs(bounds[0]), abs(bounds[3])), 12 / max(abs(bounds[1]), abs(bounds[4])))
                self.assertLessEqual(max(abs(bounds[0]*sx), abs(bounds[3]*sx)), 12.00001)
                self.assertLessEqual(max(abs(bounds[1]*sy), abs(bounds[4]*sy)), 12.00001)
                self.assertEqual(building["entrance_m"][0] * sx, 0)

    def test_mechanism_endpoints_are_distinct_and_finite(self):
        for name in ("V_PhoneRelay", "V_Checkpoint_Barrier"):
            _, vertices, _, bones, clips, _ = self.models[name]
            self.assertEqual(bones, 2)
            _, matrices = next(iter(clips.values()))
            self.assertGreater(float(np.abs(matrices[0]-matrices[-1]).max()), .2)

    def test_recipe_slots_and_couriers_match_the_simulation(self):
        root = ROOT / "Resource/IndustrialLowPoly"
        paths = {p.stem: p for directory in ("Humans/Parts", "NPCs/Parts") for p in (root / "Exports" / directory).glob("*.glb")}
        slots = {}
        for name, entry in self.manifest["assets"].items():
            if not name.startswith("R_Resident_"): continue
            _, _, district, slot = name.split("_")
            courier = int(slot) in (15, 16) if int(district) == 0 else int(slot) < 2
            self.assertEqual("H_Accessory_CourierSatchel" in entry["parts"], courier)
            occupied = set()
            for part in entry["parts"]:
                if part not in slots:
                    data = paths[part].read_bytes(); size = struct.unpack_from("<I", data, 12)[0]
                    glb = json.loads(data[20:20+size])
                    slots[part] = next(n["extras"]["slot"] for n in glb["nodes"] if "mesh" in n)
                self.assertNotIn(slots[part], occupied)
                occupied.add(slots[part])

    def test_handset_follows_the_phone_hand(self):
        _, vertices, _, _, _, library = self.models["R_Handset"]
        _, poses = self.models[library][4]["H_PhoneCall"]
        for frame in poses:
            blend = np.einsum("nv,nvij->nij", vertices[:, 17:21], frame[vertices[:, 13:17].astype(int)])
            posed = np.einsum("nij,nj->ni", blend, np.c_[vertices[:, :3], np.ones(len(vertices))])[:, :3]
            self.assertLess(float(np.linalg.norm(posed.mean(axis=0)-frame[-1, :3, 3])), .35)

    def test_bad_header_truncation_and_trailing_data(self):
        for damaged in (b"BADPACK!" + self.data[8:], self.data[:1000], self.data[:-100], self.data + b"junk"):
            with self.assertRaises((ValueError, struct.error)):
                read_pack(damaged)

    def test_project_copies_pack_and_includes_loader_and_shaders(self):
        namespace = {"m": "http://schemas.microsoft.com/developer/msbuild/2003"}
        project = ET.parse(ROOT / "SimpleGame/SimpleGame.vcxproj")
        source = {n.attrib["Include"] for n in project.findall(".//m:ClCompile[@Include]", namespace)}
        self.assertTrue({"ResourcePack.cpp", "RendererAssets.cpp"} <= source)
        target = project.find(".//m:Target[@Name='CopyGameResources']", namespace)
        self.assertIsNotNone(target)
        self.assertEqual(target.attrib["AfterTargets"], "Build")
        shaders = {n.attrib["Include"] for n in project.findall(".//m:None", namespace)}
        self.assertTrue({"Shaders\\Resource.vs", "Shaders\\Resource.fs"} <= shaders)


if __name__ == "__main__":
    unittest.main()
