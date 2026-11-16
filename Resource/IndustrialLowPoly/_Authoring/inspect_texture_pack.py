from pathlib import Path
import json,struct
p=Path(__file__).resolve().parents[1]
for rel in ['Exports/Nature/N_Ground_Grass_2x2.glb','Exports/Architecture/A_House_Rowhouse.glb','Exports/Humans/Presets/H_Civilian.glb']:
 raw=(p/rel).read_bytes();n=struct.unpack_from('<I',raw,12)[0];d=json.loads(raw[20:20+n]);print(rel);print('IMAGES',d.get('images'));print('MATS',[(m.get('name'),m.get('pbrMetallicRoughness'),m.get('normalTexture')) for m in d.get('materials',[])][:6])
raw=(p.parent/'Runtime/game-assets.sgr').read_bytes();print('RUNTIME',struct.unpack_from('<8sIIII',raw))