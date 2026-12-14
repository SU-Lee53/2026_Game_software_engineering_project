"""Convert the supplied GLBs to the game's indexed, Z-up GPU resource pack.

This is data conversion only: no game build, Blender invocation or rendering.
Requires numpy; all PNG decoding and pack I/O use the Python standard library.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import math
from pathlib import Path
import struct
import zipfile
import zlib

import numpy as np

ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / "Resource/IndustrialLowPoly"
OUTPUT = ROOT / "Resource/Runtime"
AXIS = np.array([[1, 0, 0, 0], [0, 0, -1, 0], [0, 1, 0, 0], [0, 0, 0, 1]], float)
TEXTURES = [np.full((256, 256, 4), 255, dtype=np.uint8)]
TEXTURE_IDS = {}
TEXTURE_NAMES = ["white"]
ASSETS = {}
SOURCES = {}
CANONICAL_JOINTS = []
CANONICAL_BIND = None
BINDINGS = []
CITY_ASSETS = {}
AUDIT = {}
MASTER = "NPC_Sinhang_Resident"
ROUTINE_CLIPS = {"H_WorkIdle", "H_Talk", "H_PhoneCall", "H_GuardIdle", "H_Shelter", "H_CarryWalk"}


def png_pixels(data):
    """Read non-interlaced 8-bit RGB/RGBA PNGs exported by Blender."""
    assert data[:8] == b"\x89PNG\r\n\x1a\n"
    offset, compressed = 8, bytearray()
    while offset < len(data):
        size = struct.unpack_from(">I", data, offset)[0]
        kind, body = data[offset + 4:offset + 8], data[offset + 8:offset + 8 + size]
        if kind == b"IHDR":
            width, height, depth, color, _, _, interlace = struct.unpack(">IIBBBBB", body)
            assert (width, height, depth, interlace) == (256, 256, 8, 0)
            channels = {2: 3, 6: 4}[color]
        if kind == b"IDAT":
            compressed.extend(body)
        offset += size + 12
    raw = zlib.decompress(compressed)
    stride = width * channels
    rows = np.zeros((height, stride), dtype=np.uint8)
    for y in range(height):
        method = raw[y * (stride + 1)]
        row = bytearray(raw[y * (stride + 1) + 1:(y + 1) * (stride + 1)])
        previous = rows[y - 1] if y else np.zeros(stride, dtype=np.uint8)
        for x in range(stride):
            a = row[x - channels] if x >= channels else 0
            b = int(previous[x])
            c = int(previous[x - channels]) if x >= channels else 0
            if method == 1:
                row[x] = (row[x] + a) & 255
            elif method == 2:
                row[x] = (row[x] + b) & 255
            elif method == 3:
                row[x] = (row[x] + (a + b) // 2) & 255
            elif method == 4:
                p = a + b - c
                distances = [abs(p - a), abs(p - b), abs(p - c)]
                row[x] = (row[x] + [a, b, c][distances.index(min(distances))]) & 255
            else:
                assert method == 0
        rows[y] = np.frombuffer(row, dtype=np.uint8)
    rgb = rows.reshape(height, width, channels)
    return rgb if channels == 4 else np.concatenate([rgb, np.full((height, width, 1), 255, np.uint8)], axis=2)


def trs(translation, rotation, scale):
    x, y, z, w = rotation
    result = np.eye(4)
    result[:3, :3] = np.array([
        [1-2*(y*y+z*z), 2*(x*y-z*w), 2*(x*z+y*w)],
        [2*(x*y+z*w), 1-2*(x*x+z*z), 2*(y*z-x*w)],
        [2*(x*z-y*w), 2*(y*z+x*w), 1-2*(x*x+y*y)]]) @ np.diag(scale)
    result[:3, 3] = translation
    return result


def slerp(a, b, weight):
    dot = float(np.dot(a, b))
    if dot < 0:
        b, dot = -b, -dot
    if dot > .9995:
        value = a + (b-a) * weight
        return value / np.linalg.norm(value)
    angle = math.acos(max(-1, min(1, dot)))
    return (math.sin((1-weight)*angle)*a + math.sin(weight*angle)*b) / math.sin(angle)


class Glb:
    def __init__(self, path, axis=None):
        self.axis = AXIS if axis is None else axis
        data = path.read_bytes()
        magic, version, size = struct.unpack_from("<4sII", data)
        assert (magic, version, size) == (b"glTF", 2, len(data))
        length = struct.unpack_from("<I", data, 12)[0]
        self.doc = json.loads(data[20:20 + length])
        length_bin, kind = struct.unpack_from("<I4s", data, 20 + length)
        assert kind == b"BIN\x00"
        self.binary = data[28 + length:28 + length + length_bin]
        self.parents = {}
        for i, node in enumerate(self.doc["nodes"]):
            for child in node.get("children", []):
                self.parents[child] = i
        SOURCES[path.relative_to(ROOT).as_posix()] = hashlib.sha256(data).hexdigest()

    def view(self, index):
        view = self.doc["bufferViews"][index]
        start = view.get("byteOffset", 0)
        return self.binary[start:start + view["byteLength"]]

    def accessor(self, index):
        entry = self.doc["accessors"][index]
        assert "sparse" not in entry
        view = self.doc["bufferViews"][entry["bufferView"]]
        dtype = np.dtype({5120: "i1", 5121: "u1", 5122: "<i2", 5123: "<u2", 5125: "<u4", 5126: "<f4"}[entry["componentType"]])
        columns = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4, "MAT4": 16}[entry["type"]]
        result = np.ndarray((entry["count"], columns), dtype, self.binary,
            view.get("byteOffset", 0) + entry.get("byteOffset", 0),
            (view.get("byteStride", columns * dtype.itemsize), dtype.itemsize)).copy()
        if entry.get("normalized"):
            result = result.astype(float) / np.iinfo(dtype).max
        return result

    def transforms(self, animation=None, time=0):
        nodes = self.doc["nodes"]
        values = [{"translation": np.array(n.get("translation", [0, 0, 0]), float),
            "rotation": np.array(n.get("rotation", [0, 0, 0, 1]), float),
            "scale": np.array(n.get("scale", [1, 1, 1]), float)} for n in nodes]
        if animation:
            for channel in animation["channels"]:
                sampler = animation["samplers"][channel["sampler"]]
                assert sampler.get("interpolation", "LINEAR") in ("LINEAR", "STEP")
                times = self.accessor(sampler["input"])[:, 0]
                samples = self.accessor(sampler["output"])
                upper = min(len(times)-1, max(1, int(np.searchsorted(times, time))))
                lower = max(0, upper-1)
                mix = min(1, max(0, (time-times[lower]) / max(1e-8, times[upper]-times[lower])))
                if sampler.get("interpolation") == "STEP":
                    mix = 0
                target = channel["target"]
                a, b = samples[lower].astype(float), samples[upper].astype(float)
                values[target["node"]][target["path"]] = slerp(a, b, mix) if target["path"] == "rotation" else a+(b-a)*mix
        matrices = {}
        def world(i):
            if i not in matrices:
                node = nodes[i]
                local = np.array(node["matrix"]).reshape(4, 4).T if "matrix" in node else trs(**values[i])
                matrices[i] = world(self.parents[i]) @ local if i in self.parents else local
            return matrices[i]
        return [world(i) for i in range(len(nodes))]

    def texture(self, material):
        pbr = material.get("pbrMetallicRoughness", {})
        if "baseColorTexture" not in pbr:
            return 0
        image_id = self.doc["textures"][pbr["baseColorTexture"]["index"]]["source"]
        image = self.doc["images"][image_id]
        data = self.view(image["bufferView"])
        key = hashlib.sha256(data).hexdigest()
        if key not in TEXTURE_IDS:
            TEXTURE_IDS[key] = len(TEXTURES)
            TEXTURES.append(png_pixels(data))
            TEXTURE_NAMES.append(image["name"])
        return TEXTURE_IDS[key]

    def extract(self, name, with_animations=True, register=True, facade=False):
        human = name.startswith(("H_", "NPC_", "R_"))
        # Rest-space geometry; node transforms are baked exactly once. Skinned
        # meshes retain the shared origin, with axis conversion on both sides.
        worlds = self.transforms()
        skin = self.doc.get("skins", [None])[0]
        joints = skin["joints"] if skin else []
        inverse = self.accessor(skin["inverseBindMatrices"]).reshape(-1, 4, 4).transpose(0, 2, 1) if skin else []
        vertices, indices, offset = [], [], 0
        reachable = set()
        def visit(i):
            reachable.add(i)
            for child in self.doc["nodes"][i].get("children", []): visit(child)
        for i in self.doc["scenes"][self.doc.get("scene", 0)]["nodes"]: visit(i)
        facade_parts = []
        for ni, node in enumerate(self.doc["nodes"]):
            if ni not in reachable or "mesh" not in node: continue
            first_vertex = offset
            for primitive in self.doc["meshes"][node["mesh"]]["primitives"]:
                assert primitive.get("mode", 4) == 4
                attr = primitive["attributes"]
                position = self.accessor(attr["POSITION"])
                v = np.zeros((len(position), 21), float)
                transform = self.axis if "skin" in node else self.axis @ worlds[ni]
                v[:, :3] = (transform @ np.c_[position, np.ones(len(position))].T).T[:, :3]
                normals = self.accessor(attr["NORMAL"])
                v[:, 3:6] = (np.linalg.inv(transform[:3, :3]).T @ normals.T).T
                v[:, 3:6] /= np.maximum(1e-9, np.linalg.norm(v[:, 3:6], axis=1))[:, None]
                if "TEXCOORD_0" in attr: v[:, 6:8] = self.accessor(attr["TEXCOORD_0"])
                material = self.doc.get("materials", [{}])[primitive.get("material", 0)]
                v[:, 8:12] = material.get("pbrMetallicRoughness", {}).get("baseColorFactor", [1, 1, 1, 1])
                v[:, 12] = self.texture(material)
                if human and material.get("name", "") in ("MAT_canvas", "MAT_cloth_blue", "MAT_cloth_dark"):
                    # Fractional layer tags clothing; integer part addresses
                    # the original texture, preserving skin and face colours.
                    v[:, 12] += .25
                if "skin" in node:
                    assert node["skin"] == 0
                    v[:, 13:17] = self.accessor(attr["JOINTS_0"])
                    v[:, 17:21] = self.accessor(attr["WEIGHTS_0"])
                    v[:, 17:21] /= np.maximum(1e-9, v[:, 17:21].sum(axis=1))[:, None]
                else: v[:, 17] = 1
                ids = self.accessor(primitive["indices"])[:, 0] if "indices" in primitive else np.arange(len(v))
                vertices.append(v); indices.append(ids + offset); offset += len(v)
            if facade:
                facade_parts.append((node["name"], slice(first_vertex, offset)))
        clips = {}
        socket = next((i for i, n in enumerate(self.doc["nodes"]) if n.get("name") == "socket_hand.R"), None)
        if skin and with_animations:
            for animation in self.doc.get("animations", []):
                clip_name = animation["name"]
                if human and clip_name not in {"H_Idle", "H_Walk", "H_Run", "H_Attack", "H_TurnBase"} | ROUTINE_CLIPS: continue
                duration = max(float(self.accessor(s["input"])[-1, 0]) for s in animation["samplers"])
                frames = max(2, round(duration * 30) + 1)
                palettes, sockets = [], []
                for time in np.linspace(0, duration, frames):
                    pose = self.transforms(animation, time)
                    palettes.append([self.axis @ pose[j] @ inverse[k] @ self.axis.T for k, j in enumerate(joints)])
                    attachment = np.eye(4)
                    if socket is not None:
                        attachment[:3, 3] = (AXIS @ pose[socket])[:3, 3]
                        hand = self.parents[socket]
                        direction = attachment[:3, 3] - (AXIS @ pose[hand])[:3, 3]
                        direction /= max(1e-9, np.linalg.norm(direction))
                        y_axis = -direction
                        up = np.array([0, 0, 1]) if abs(direction[2]) < .95 else np.array([1, 0, 0])
                        x_axis = np.cross(y_axis, up); x_axis /= np.linalg.norm(x_axis)
                        attachment[:3, :3] = np.column_stack([x_axis, y_axis, np.cross(x_axis, y_axis)])
                    sockets.append(attachment)
                clips[clip_name] = (duration, np.array(palettes), np.array(sockets))
            if human:
                # Add held-weapon and surrender poses to the original locomotion.
                # Rotate each complete arm chain in rest/world space, including
                # its hand socket; this avoids disconnected weapon attachments.
                def descendant(i, root):
                    return i == root or (i in self.parents and descendant(self.parents[i], root))
                names = {n.get("name"): i for i, n in enumerate(self.doc["nodes"])}
                for original in ("H_Idle", "H_Walk", "H_Run", "H_TurnBase"):
                    duration, base, sockets = clips[original]
                    for mode in ("Aim", "Surrender"):
                        if mode == "Surrender" and original != "H_TurnBase": continue
                        palettes, out_sockets = base.copy(), sockets.copy()
                        for f in range(len(base)):
                            for side, sign in (("L", 1), ("R", -1)):
                                joint = names["upperarm." + side]
                                k = joints.index(joint)
                                # Recover current joint world matrix from skin matrix.
                                world = base[f, k] @ AXIS @ np.linalg.inv(inverse[k]) @ AXIS.T
                                pivot = world[:3, 3]
                                hand_k = joints.index(names["socket_hand." + side])
                                hand_world = base[f, hand_k] @ AXIS @ np.linalg.inv(inverse[hand_k]) @ AXIS.T
                                before = hand_world[:3, 3] - pivot
                                before /= np.linalg.norm(before)
                                after = np.array([sign*.08, 0, .6]) if mode == "Surrender" else np.array([-sign*.10, -.6, -.04])
                                after /= np.linalg.norm(after)
                                axis = np.cross(before, after)
                                c = float(np.dot(before, after))
                                skew = np.array([[0, -axis[2], axis[1]], [axis[2], 0, -axis[0]], [-axis[1], axis[0], 0]])
                                rotate = np.eye(4)
                                rotate[:3, :3] = np.eye(3) + skew + skew @ skew / max(1e-8, 1+c)
                                rotate[:3, 3] = pivot - rotate[:3, :3] @ pivot
                                for k, j in enumerate(joints):
                                    if descendant(j, joint): palettes[f, k] = rotate @ base[f, k]
                                if side == "R": out_sockets[f] = rotate @ sockets[f]
                        key = "H_Surrender" if mode == "Surrender" else original.replace("H_", "H_Aim")
                        clips[key] = (duration, palettes, out_sockets)
        result = {"vertices": np.concatenate(vertices), "indices": np.concatenate(indices).astype(np.uint32), "bones": len(joints), "clips": clips}
        if facade_parts:
            result["facade_parts"] = facade_parts
        result["joint_names"] = [self.doc["nodes"][i]["name"] for i in joints]
        result["inverse_bind"] = np.array([self.axis @ matrix @ self.axis.T for matrix in inverse])
        if human and CANONICAL_JOINTS:
            order = [CANONICAL_JOINTS.index(j) for j in result["joint_names"]]
            np.testing.assert_allclose(result["inverse_bind"], CANONICAL_BIND[order], atol=2e-5)
            result["vertices"][:, 13:17] = np.array(order)[result["vertices"][:, 13:17].astype(int)]
            result["joint_names"] = CANONICAL_JOINTS.copy()
            result["inverse_bind"] = CANONICAL_BIND.copy()
            result["animation_source"] = MASTER
        if register:
            ASSETS[name] = result
        return result


def compose(name, pieces):
    vertices, indices, offset = [], [], 0
    for asset, position, size, yaw, pitch in pieces:
        original = ASSETS[asset]
        assert not original["bones"] or not original["clips"]
        v = original["vertices"].copy()
        low, high = v[:, :3].min(axis=0), v[:, :3].max(axis=0)
        scale = np.array(size) / np.maximum(.001, high-low)
        c, s = math.cos(math.radians(yaw)), math.sin(math.radians(yaw))
        rotate = np.array([[c, -s, 0], [s, c, 0], [0, 0, 1]])
        c, s = math.cos(math.radians(pitch)), math.sin(math.radians(pitch))
        rotate = rotate @ np.array([[1, 0, 0], [0, c, -s], [0, s, c]])
        v[:, :3] = (((v[:, :3] - (low + high) / 2) * scale) @ rotate.T) + position
        v[:, 3:6] = (v[:, 3:6] / scale) @ rotate.T
        v[:, 3:6] /= np.maximum(1e-9, np.linalg.norm(v[:, 3:6], axis=1))[:, None]
        v[:, 13:21] = 0; v[:, 17] = 1
        vertices.append(v); indices.append(original["indices"] + offset); offset += len(v)
    ASSETS[name] = {"vertices": np.concatenate(vertices), "indices": np.concatenate(indices).astype(np.uint32), "bones": 0, "clips": {}}


def assemblies():
    def p(asset, position, size, yaw=0, pitch=0): return asset, position, size, yaw, pitch
    compose("G_Bench", [p("P_Chair_Metal", (x, 0, .65), (.85, .85, 1.3)) for x in (-1, 0, 1)])
    compose("G_FieldQuarters", [p("A_House_WorkerShack", (x, 0, 1.6), (4.2, 4, 3.2)) for x in (-2.2, 2.2)])
    compose("G_Cargo", [p("P_Pallet", (x, 0, .12), (1.2, 1, .24)) for x in (-1.3, 0, 1.3)] +
        [p("P_Crate_Wood", (x, 0, .75 + level*1.05), (1.2, .95, 1.05)) for x in (-1.3, 0, 1.3) for level in range(2)])
    compose("G_Camera", [p("P_Streetlight", (0, 0, 2.5), (.45, .5, 5)), p("P_Lantern", (0, -.35, 5), (.65, 1, .6)), p("A_Pipe_Drain_2p8m", (0, -.8, 5), (.25, .35, .25))])
    compose("G_Bag", [p("P_TrashBag", (0, 0, .4), (1.3, .8, .8)), p("P_Sandbag", (0, 0, .45), (1.6, .9, .7))])
    compose("G_Medicine", [p("P_Cabinet", (0, 0, .4), (.85, .6, .8)), p("P_Bottle", (.2, -.35, .32), (.17, .17, .55))])
    compose("G_Ammunition", [p("P_Crate_Wood", (0, 0, .3), (.8, .6, .6)), p("P_Bottle", (0, 0, .65), (.12, .12, .3))])
    compose("G_Crystal", [p("N_Rock_3", (0, 0, .55), (.65, .65, 1.1))])
    compose("G_Planter", [p("P_ConcreteBarrier", (0, 0, .3), (3, 1.4, .6)), p("N_Shrub", (0, 0, .9), (2.6, 1.15, 1.1))])
    compose("G_Chimney", [p("A_Column_Corner", (0, 0, 5), (2, 2, 10)), p("P_Barrel_Rusted", (0, 0, 11), (2.4, 2.4, 2))])
    compose("G_Wall", [p("A_Wall_Concrete_2m", (0, 0, 1.4), (2, .22, 2.8))])
    # Missing dedicated props are derived from supplied metal, wood and rubber
    # geometry, rather than retaining the game's old box models.
    compose("G_Pistol", [p("P_Hammer", (0, -.23, .06), (.13, .58, .14)), p("P_Hammer", (0, .02, -.1), (.12, .14, .28))])
    compose("G_Baton", [p("P_Hammer", (0, -.4, 0), (.12, .9, .12))])
    compose("G_Car", [p("P_Cabinet", (0, 0, .7), (4.2, 1.8, .9)), p("P_Locker", (-.2, 0, 1.32), (2.1, 1.55, .65))] +
        [p("P_Barrel_Rusted", (x, y, .4), (.72, .72, .28), pitch=90) for x in (-1.3, 1.3) for y in (-.85, .85)])


def write_pack():
    OUTPUT.mkdir(parents=True, exist_ok=True)
    path = OUTPUT / "game-assets.sgr"
    manifest = {"format": "SGRPACK1", "version": 2, "axis": "Z up, -Y forward", "sources": SOURCES, "assets": {}, "texture_layers": TEXTURE_NAMES, "building_bindings": BINDINGS, "city_assets": CITY_ASSETS, "bindings_sha256": hashlib.sha256((ROOT / "SimpleGame/ResourceBindings.h").read_bytes()).hexdigest(), "audit": AUDIT}
    temporary = path.with_suffix(".sgr.tmp")
    with temporary.open("wb") as stream:
        def u32(value): stream.write(struct.pack("<I", value))
        def string(value):
            data = value.encode("utf-8"); u32(len(data)); stream.write(data)
        stream.write(b"SGRPACK1"); u32(2); u32(256); u32(len(TEXTURES)); u32(len(ASSETS))
        for name in TEXTURE_NAMES: string(name)
        for pixels in TEXTURES: stream.write(pixels.tobytes())
        for name, asset in ASSETS.items():
            v, ids = asset["vertices"], asset["indices"]
            # Repeated modular corners and triangle seams share indexed vertices.
            v, remap = np.unique(v.astype("<f4"), axis=0, return_inverse=True)
            ids = remap[ids].astype(np.uint32)
            low, high = v[:, :3].min(axis=0), v[:, :3].max(axis=0)
            # Animated planes have zero bind-pose thickness. Include their
            # deformed extent so fitting a water tile never magnifies ripples.
            if asset.get("animation_source"):
                # A shared human library avoids duplicating palettes per face.
                # Conservative bounds cover every routine and all accessories.
                low = np.minimum(low, [-1.8, -1.8, -.35]); high = np.maximum(high, [1.8, 1.8, 2.5])
            elif asset["bones"]:
                positions = np.c_[v[:, :3], np.ones(len(v))]
                for _, palettes, _ in asset["clips"].values():
                    for palette in palettes:
                        blended = np.einsum("nv,nvij->nij", v[:, 17:21], palette[v[:, 13:17].astype(int)])
                        posed = np.einsum("nij,nj->ni", blended, positions)[:, :3]
                        low = np.minimum(low, posed.min(axis=0)); high = np.maximum(high, posed.max(axis=0))
            bounds = np.r_[low, high]
            string(name); stream.write(bounds.astype("<f4").tobytes()); string(asset.get("animation_source", "-"))
            for value in (len(v), len(ids), asset["bones"], len(asset["clips"])): u32(value)
            stream.write(v.astype("<f4").tobytes()); stream.write(ids.astype("<u4").tobytes())
            for clip_name, (duration, palettes, sockets) in asset["clips"].items():
                string(clip_name); u32(len(palettes)); stream.write(struct.pack("<f", duration))
                for palette, socket in zip(palettes, sockets):
                    stream.write(palette.transpose(0, 2, 1).astype("<f4").tobytes())
                    stream.write(socket.T.astype("<f4").tobytes())
            assert np.isfinite(v).all() and ids.max() < len(v)
            manifest["assets"][name] = {"vertices": len(v), "triangles": len(ids)//3, "bounds": bounds.tolist(), "bones": asset["bones"], "animation_source": asset.get("animation_source"), "parts": asset.get("parts", []),
                "clips": {k: {"seconds": x[0], "frames": len(x[1])} for k, x in asset["clips"].items()}}
    manifest["pack_sha256"] = hashlib.sha256(temporary.read_bytes()).hexdigest()
    temporary.replace(path)
    archive = OUTPUT / "EXTRACT-HERE-BEFORE-BUILD.zip"
    temporary_archive = archive.with_suffix(".zip.tmp")
    with zipfile.ZipFile(temporary_archive, "w") as output:
        # A fixed timestamp gives identical packs a reproducible archive.
        entry = zipfile.ZipInfo(path.name)
        output.writestr(entry, path.read_bytes(), compress_type=zipfile.ZIP_DEFLATED, compresslevel=6)
    temporary_archive.replace(archive)
    temporary_manifest = OUTPUT / "manifest.json.tmp"
    temporary_manifest.write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")
    temporary_manifest.replace(OUTPUT / "manifest.json")
    print(f"Prepared {len(ASSETS)} assets, {len(TEXTURES)} texture layers, {path.stat().st_size / 1048576:.1f} MiB")



def audit_exports():
    """Audit every current export, including revised dogs which have no actor yet."""
    catalogs = json.loads((SOURCE / "Documentation/AssetCatalog.json").read_text(encoding="utf-8-sig"))
    if isinstance(catalogs, dict):
        catalogs = catalogs.get("assets", catalogs.get("catalog", []))
    declared = {x["file"]: x for x in catalogs}
    # Separate deliveries keep their own catalog and coordinate contract. Audit
    # them without treating a new export directory as an implicit runtime binding.
    for catalog_name in ("Catalog_city.json", "Catalog_city_streets.json"):
        city_catalog = SOURCE / "Documentation" / catalog_name
        if not city_catalog.exists():
            continue
        SOURCES[city_catalog.relative_to(ROOT).as_posix()] = hashlib.sha256(city_catalog.read_bytes()).hexdigest()
        for entry in json.loads(city_catalog.read_text(encoding="utf-8-sig")):
            if entry["file"] in declared:
                assert declared[entry["file"]]["triangles"] == entry["triangles"], entry["file"]
            declared[entry["file"]] = entry
    actual = {p.relative_to(SOURCE).as_posix(): p for p in (SOURCE / "Exports").rglob("*.glb")}
    assert set(actual) == set(declared), (set(actual)-set(declared), set(declared)-set(actual))
    triangles = 0
    files = {}
    for relative, path in sorted(actual.items()):
        glb = Glb(path); count = 0
        for skin in glb.doc.get("skins", []):
            assert len(skin["joints"]) <= 32, relative
            assert np.isfinite(glb.accessor(skin["inverseBindMatrices"])).all()
        for node in glb.doc["nodes"]:
            if "mesh" not in node: continue
            for primitive in glb.doc["meshes"][node["mesh"]]["primitives"]:
                attributes = {k: glb.accessor(v) for k, v in primitive["attributes"].items()}
                assert all(np.isfinite(v).all() for v in attributes.values()), relative
                ids = glb.accessor(primitive["indices"])[:, 0]
                assert len(ids) % 3 == 0 and ids.max() < len(attributes["POSITION"]), relative
                count += len(ids)//3
                if "skin" in node:
                    assert attributes["JOINTS_0"].max() < len(glb.doc["skins"][node["skin"]]["joints"])
                    np.testing.assert_allclose(attributes["WEIGHTS_0"].sum(axis=1), 1, atol=1e-4)
        assert count == declared[relative]["triangles"], (relative, count, declared[relative]["triangles"])
        for animation in glb.doc.get("animations", []):
            for sampler in animation["samplers"]:
                times = glb.accessor(sampler["input"])[:, 0]
                assert np.isfinite(times).all() and (np.diff(times) >= 0).all()
                assert np.isfinite(glb.accessor(sampler["output"])).all()
        files[relative] = {"triangles": count, "animations": [x["name"] for x in glb.doc.get("animations", [])]}
        triangles += count
    AUDIT.update({"export_count": len(files), "triangles": triangles, "files": files,
        "dogs": "All four revised presets and their parts audited; no dog actor exists in the current game.",
        "screen_review": False})


def prepare_districts():
    global CANONICAL_JOINTS, CANONICAL_BIND
    master_glb = Glb(SOURCE / f"Exports/NPCs/Presets/{MASTER}.glb")
    master = master_glb.extract(MASTER)
    CANONICAL_JOINTS = master["joint_names"].copy()
    CANONICAL_BIND = master["inverse_bind"].copy()
    for folder in ("Humans/Presets", "NPCs/Presets"):
        for path in sorted((SOURCE / "Exports" / folder).glob("*.glb")):
            if path.stem != MASTER:
                Glb(path).extract(path.stem, with_animations=False)
    for folder in ("Villages/Buildings", "Villages/Props"):
        for path in sorted((SOURCE / "Exports" / folder).glob("*.glb")):
            Glb(path).extract(path.stem, facade=folder == "Villages/Buildings")
    village_map = json.loads((SOURCE / "Documentation/VillageAssetMap.json").read_text(encoding="utf-8-sig"))
    npc_map = json.loads((SOURCE / "Documentation/NPCDistrictAssembly.json").read_text(encoding="utf-8-sig"))
    part_paths = {p.stem: p for folder in ("Humans/Parts", "NPCs/Parts") for p in (SOURCE / "Exports" / folder).glob("*.glb")}
    part_cache = {}
    slot_cache = {}
    def slot_of(name):
        if name not in slot_cache:
            glb = Glb(part_paths[name])
            slot_cache[name] = next(n["extras"]["slot"] for n in glb.doc["nodes"] if "mesh" in n)
        return slot_cache[name]
    def part(name):
        if name not in part_cache:
            part_cache[name] = Glb(part_paths[name]).extract(name, with_animations=False, register=False)
        return part_cache[name]
    def character(name, names):
        vertices, indices, offset, slots = [], [], 0, set()
        for piece in names:
            slot = slot_of(piece)
            assert slot not in slots, (name, slot)
            slots.add(slot)
            model = part(piece)
            vertices.append(model["vertices"]); indices.append(model["indices"]+offset); offset += len(model["vertices"])
        ASSETS[name] = {"vertices": np.concatenate(vertices), "indices": np.concatenate(indices).astype(np.uint32),
            "bones": len(CANONICAL_JOINTS), "clips": {}, "animation_source": MASTER, "parts": names}
    for district in village_map["districts"]:
        index = district["district_id"]
        for label, binding in district["buildings_by_exact_game_label"].items():
            v = ASSETS[binding["id"]]["vertices"][:, :3].astype(np.float32)
            low, high = v.min(axis=0), v.max(axis=0)
            envelope = [float(2*max(abs(low[0]), abs(high[0]))), float(2*max(abs(low[1]), abs(high[1]))), float(high[2])]
            BINDINGS.append({"district": index, "label": label, "model": binding["id"], "envelope": envelope})
        for slot, recipe in enumerate(district["residents"]):
            names = [x for x in recipe["parts"] if x != "H_Accessory_CourierSatchel"]
            courier = slot in (15, 16) if index == 0 else slot < 2
            if courier:
                names = [x for x in names if slot_of(x) != slot_of("H_Accessory_CourierSatchel")]
                names.append("H_Accessory_CourierSatchel")
            character(f"R_Resident_{index}_{slot}", names)
        for slot, recipe in enumerate(district["garrison"]):
            names = npc_map["presets"][recipe["preset"]].copy()
            names = [f'H_Head_{recipe["head_shape"]}' if x.startswith("H_Head_") else
                f'H_Face_{recipe["face"]}' if x.startswith("H_Face_") else x for x in names]
            character(f"R_Garrison_{index+1}_{slot}", names)
        for slot in range(6):
            preset = f'NPC_{district["ruling_faction"]}_Field'
            names = npc_map["presets"][preset].copy()
            shape = ["Standard", "Broad", "Gaunt"][slot % 3]
            face = ["Neutral", "Stern", "Scarred"][slot % 3]
            skin = "_Dark" if slot >= 3 else ""
            names = [f'H_Head_{shape}{skin}' if x.startswith("H_Head_") else
                f'H_Face_{face}{skin}' if x.startswith("H_Face_") else x for x in names]
            character(f"R_Field_{index+1}_{slot}", names)
    ASSETS["R_Handset"] = part("H_Accessory_Handset").copy()
    # Carry the supplied crate between the authored CarryWalk hand positions.
    animation = next(a for a in master_glb.doc["animations"] if a["name"] == "H_CarryWalk")
    pose = master_glb.transforms(animation, 0)
    names = {n.get("name"): i for i, n in enumerate(master_glb.doc["nodes"])}
    center = ((AXIS @ pose[names["socket_hand.L"]])[:3, 3] + (AXIS @ pose[names["socket_hand.R"]])[:3, 3]) * .5
    chest = CANONICAL_JOINTS.index("chest")
    crate = ASSETS["P_Crate_Wood"]
    v = crate["vertices"].copy(); low, high = v[:, :3].min(axis=0), v[:, :3].max(axis=0)
    v[:, :3] = (v[:, :3]-(low+high)*.5) * np.array([.44, .30, .28]) / (high-low) + center + [0, -.03, -.06]
    inverse_pose = np.linalg.inv(master["clips"]["H_CarryWalk"][1][0, chest])
    v[:, :3] = (inverse_pose @ np.c_[v[:, :3], np.ones(len(v))].T).T[:, :3]
    v[:, 3:6] = (inverse_pose[:3, :3] @ v[:, 3:6].T).T
    v[:, 3:6] /= np.linalg.norm(v[:, 3:6], axis=1)[:, None]
    v[:, 13:21] = 0; v[:, 13] = chest; v[:, 17] = 1
    ASSETS["R_CarryBox"] = {"vertices": v, "indices": crate["indices"].copy(), "bones": 24, "clips": {}, "animation_source": MASTER}

def prepare_city_assets():
    """Import the new native Z-up exports without rotating or recentering them."""
    path = SOURCE / "Documentation/CityAssetCatalog.json"
    catalog = json.loads(path.read_text(encoding="utf-8-sig"))
    SOURCES[path.relative_to(ROOT).as_posix()] = hashlib.sha256(path.read_bytes()).hexdigest()
    for name in ("CityStreetModuleConnections.json",):
        path = SOURCE / "Documentation" / name
        SOURCES[path.relative_to(ROOT).as_posix()] = hashlib.sha256(path.read_bytes()).hexdigest()
    for definition in catalog["assets"]:
        name = definition["id"]
        assert definition["up"] == [0, 0, 1] and definition["front"] == [0, -1, 0], name
        bounds = []
        for lod in definition["lods"]:
            model_name = name if lod["level"] == 0 else name + "_LOD1"
            model = Glb(SOURCE / lod["file"], axis=np.eye(4)).extract(model_name)
            assert not model["bones"] and not model["clips"], model_name
            v = model["vertices"][:, :3].astype(np.float32)
            low, high = v.min(axis=0), v.max(axis=0)
            np.testing.assert_allclose(np.r_[low, high], lod["bounds"]["min"] + lod["bounds"]["max"], atol=2e-4)
            bounds.append(np.r_[low, high])
        # One parcel encloses both LODs, including asymmetric signs and awnings.
        low = np.min(np.array(bounds)[:, :3], axis=0)
        high = np.max(np.array(bounds)[:, 3:], axis=0)
        CITY_ASSETS[name] = {"family": definition["family"], "envelope": [float(2*max(abs(low[0]),abs(high[0]))),
            float(2*max(abs(low[1]),abs(high[1]))), float(high[2])], "bounds": np.r_[low, high].tolist(),
            "lods": [name, name + "_LOD1"], "doors": definition["doors"], "source_axis": "Z",
            "collision_boxes": definition["collision_boxes"], "notes": definition["notes"]}
    AUDIT["city_runtime_bindings"] = {"models": len(CITY_ASSETS), "lod_models": len(CITY_ASSETS)*2,
        "basis": "identity; source is already Z-up/-Y forward"}


def bake_facade_maps():
    catalog = json.loads((SOURCE / "Documentation/VillageBuildings.json").read_text(encoding="utf-8-sig"))
    layers = {}
    for definition in (row for rows in catalog["districts"].values() for row in rows):
        name = definition["id"]
        model = ASSETS[name]
        vertices = model["vertices"]
        awnings, balconies, receivers = [], [], []
        for part, span in model["facade_parts"]:
            kind = part.split(".")[0]
            if kind in ("awning", "balcony"):
                points = vertices[span, :3]
                bounds = (points.min(axis=0), points.max(axis=0))
                (awnings if kind == "awning" else balconies).append(bounds)
            elif part.startswith((name + "_Front_", "sign_board", "Sign_", "medical_cross", "medical_sign")):
                receivers.append(span)
        if not awnings and not balconies:
            continue

        # Fabric strips tile one sloping rectangle. Balcony slabs cast from
        # their underside. The authored front wall faces model-space -Y.
        panels = [(lo, hi, 0.0) for lo, hi in balconies]
        if awnings:
            lo = np.min([b[0] for b in awnings], axis=0)
            hi = np.max([b[1] for b in awnings], axis=0)
            panels.append((lo, hi, (hi[2] - lo[2]) / (hi[1] - lo[1])))
        wall_y = -definition["dimensions_m"][1] * .5 - .10
        alpha = facade_visibility(panels, wall_y)
        key = alpha.tobytes()
        if key not in layers:
            layers[key] = len(TEXTURES)
            assert layers[key] < 64
            image = np.zeros((256, 256, 4), dtype=np.uint8)
            image[:, :, 3] = alpha  # Alpha stays linear in the sRGB texture array.
            TEXTURES.append(image)
            TEXTURE_NAMES.append("FacadeAO_" + name)
        assert receivers
        for span in receivers:
            pos = vertices[span, :3]
            assert np.all(np.abs(pos[:, 0]) < 8) and pos[:, 2].min() > -1 and pos[:, 2].max() < 15
            # Integer = base texture; fraction .5 + AO layer / 128 is exact in float32.
            vertices[span, 12] += .5 + layers[key] / 128


def facade_visibility(panels, wall_y):
    # 16 m square in facade-local X/Z; pixel centres match Resource.vs.
    axis = (np.arange(256) + .5) * (16 / 256)
    x, z = axis[None, :] - 8, axis[:, None] - 1
    occluded = np.zeros((256, 256))
    samples = 512
    for i in range(samples):
        # Cosine-weighted hemisphere about the wall normal. Lower rays still
        # count in the full integral but cannot see the overhead sky blockers.
        radius = math.sqrt((i + .5) / samples)
        angle = i * math.pi * (3 - math.sqrt(5))
        dx, dy, dz = radius * math.cos(angle), -math.sqrt(1 - radius**2), radius * math.sin(angle)
        if dz <= 0:
            continue
        blockage = np.zeros_like(occluded)
        for lo, hi, slope in panels:
            # Underside plane z = lo.z + slope * (y - lo.y).
            distance = (lo[2] + slope * (wall_y - lo[1]) - z) / (dz - slope * dy)
            hit_y = wall_y + dy * distance
            hit_x = x + dx * distance
            hit = (distance > 0) & (distance < 2.4) & (lo[1] <= hit_y) & (hit_y <= hi[1])
            hit = hit & (lo[0] <= hit_x) & (hit_x <= hi[0])
            fade = np.maximum(0, 1 - (distance / 2.4)**2)**2
            np.maximum(blockage, np.where(hit, fade, 0), out=blockage)
        occluded += blockage
    return np.rint(255 * (1 - occluded / samples)).astype(np.uint8)


def write_bindings():
    lines = ['#pragma once', '', '// Generated by tools/prepare_resources.py from the supplied asset catalogs.', 'namespace DistrictResources', '{',
        '\tstruct Building', '\t{', '\t\tint m_District;', '\t\tconst char* m_Label;', '\t\tconst char* m_Model;', '\t\tfloat m_Width;', '\t\tfloat m_Depth;', '\t\tfloat m_Height;', '\t};', '\tstatic const Building Buildings[] =', '\t{']
    def literal(value): return str(float(value)) + "f"
    lines += [f'\t\t{{ {x["district"]}, "{x["label"]}", "{x["model"]}", '+", ".join(literal(v) for v in x["envelope"])+" }," for x in BINDINGS]
    lines += ['\t};', '\tstatic const Building CityModels[] =', '\t{']
    lines += [f'\t\t{{ -1, "{name}", "{name}", ' + ', '.join(literal(v) for v in entry['envelope']) + ' },' for name,entry in CITY_ASSETS.items()]
    lines += ['\t};', '}', '']
    (ROOT / "SimpleGame/ResourceBindings.h").write_bytes(b"\xef\xbb\xbf" + '\r\n'.join(lines).encode())


def main():
    for name in ("AssetCatalog", "VillageAssetMap", "VillageBuildings", "NPCDistrictAssembly", "NPCRoutineAnimation", "Revision02"):
        path = SOURCE / "Documentation" / (name + ".json")
        SOURCES[path.relative_to(ROOT).as_posix()] = hashlib.sha256(path.read_bytes()).hexdigest()
    audit_exports()
    for category in ("Architecture", "Props", "Nature"):
        for path in sorted((SOURCE / "Exports" / category).glob("*.glb")):
            asset = Glb(path).extract(path.stem)
            # Mechanisms are placed closed; their imported rest matrices can be
            # posed by future interactions. Foliage and water keep loop clips.
            if category != "Nature":
                if asset["bones"]:
                    clip = next(iter(asset["clips"].values()))
                    palette = clip[1][0]
                    v = asset["vertices"]
                    blended = np.einsum("nv,nvij->nij", v[:, 17:21], palette[v[:, 13:17].astype(int)])
                    v[:, :3] = np.einsum("nij,nj->ni", blended, np.c_[v[:, :3], np.ones(len(v))])[:, :3]
                    v[:, 3:6] = np.einsum("nij,nj->ni", blended[:, :3, :3], v[:, 3:6])
                    v[:, 3:6] /= np.maximum(1e-9, np.linalg.norm(v[:, 3:6], axis=1))[:, None]
                asset["bones"], asset["clips"] = 0, {}
                asset["vertices"][:, 13:21] = 0
                asset["vertices"][:, 17] = 1
    # Static derivatives use the zero-time nature pose.
    for name in ("N_Shrub",):
        ASSETS[name]["bones"], ASSETS[name]["clips"] = 0, {}
        ASSETS[name]["vertices"][:, 13:21] = 0
        ASSETS[name]["vertices"][:, 17] = 1
    prepare_districts()
    assemblies()
    prepare_city_assets()
    bake_facade_maps()
    write_bindings()
    # Keep only models actually used by the game. Source modules remain available
    # for authoring, and all exports are covered by the numerical audit.
    keep_props = {"P_Streetlight", "P_Crate_Wood", "P_ConcreteBarrier"}
    for name in list(ASSETS):
        if not name.startswith(("G_", "V_", "NPC_", "R_", "H_", "N_", "C_")) and name not in keep_props:
            del ASSETS[name]
    write_pack()


if __name__ == "__main__":
    argparse.ArgumentParser(description=__doc__).parse_args()
    main()
