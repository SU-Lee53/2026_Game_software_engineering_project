"""Place delivered city assets against the existing streets, addresses and duties.

No rendering or game build. Source GLBs/catalogs are never modified.
"""
import json
import math
import re

from city_design import entrance, rects_overlap, segment_rect_distance


def integrate_city_assets(root, layout, manifest):
    assets = manifest['city_assets']
    catalog = json.loads((root / 'Resource/IndustrialLowPoly/Documentation/CityAssetCatalog.json').read_text(encoding='utf-8-sig'))
    definitions = {a['id']: a for a in catalog['assets']}
    buildings = layout['buildings']
    legacy = layout['legacy_buildings']
    props = layout['props']
    streets = layout['streets']
    fixtures = layout['quest_obstacles'] + layout['network_obstacles'] + layout['water']
    details = []
    protected = [p for d in layout['duties'] for p in [d['post'], d['entry'], d['work'], d['supply'], d['rest'], *d['patrol']]]
    protected += [l['stop'] for l in layout['landmarks']]
    original = (root/'SimpleGame/TutorialWorld.cpp').read_text(encoding='utf-8-sig')
    points_block = original.split('const Vec2 positions[] = {', 1)[1].split('};', 1)[0]
    quest_points = [[float(x), float(y)] for x, y in re.findall(r'\{([\d.]+),\s*([\d.]+)\}', points_block)]
    story = (root/'SimpleGame/StoryGame.cpp').read_text(encoding='utf-8-sig').split('BuildRegionWorld();', 1)[0]
    quest_points += [[float(x), float(y)] for x, y in re.findall(r'Vec2\(([\d.]+),\s*([\d.]+)\)', story)]
    quest_points += [[264+i*13, 228+(i % 2)*5] for i in range(3)] + [[196, 30], [290, 222]]
    layout['quest_points'] = quest_points
    protected += quest_points
    old_arrivals = [entrance(b, (v % 3 - 1) * 3.5, 4 + v // 3 * 3.5) for b in buildings + legacy for v in range(7)]

    def rect(item):
        return (*item['position'], *item['size'])

    def shape(name, position, yaw=0, scale=1, z=0):
        w, d, h = assets[name]['envelope']
        c, s = abs(math.cos(math.radians(yaw))), abs(math.sin(math.radians(yaw)))
        return {'position': [round(v, 5) for v in position], 'size': [round((w*c+d*s)*scale, 5), round((w*s+d*c)*scale, 5)],
                'footprint': [round(w*scale, 5), round(d*scale, 5)], 'height': round(h*scale+z, 5),
                'model': name, 'yaw': round(yaw % 360, 5), 'scale': round(scale, 7), 'z': round(z, 5)}

    def road_clear(item, gap=3):
        return all(segment_rect_distance(s['from'], s['to'], rect(item)) >= s['width']/2+gap-.0001 for s in streets)

    def free(item, obstacles, points, margin=.5):
        x, y = item['position']; w, d = item['size']
        if not (8+w/2 <= x <= 1350-w/2 and 8+d/2 <= y <= 856-d/2):
            return False
        if any(rects_overlap(rect(item), rect(o), margin) for o in obstacles):
            return False
        return not any(rects_overlap(rect(item), (*p, 0, 0), 1.1) for p in points)

    def replace_building(index, name):
        old = buildings[index]
        others = buildings[:index] + buildings[index+1:] + legacy + fixtures + props
        current_arrivals = [entrance(b, (v % 3 - 1)*3.5, 4+v//3*3.5) for b in buildings+legacy for v in range(7)]
        options = [(0, 0)]
        if old['landmark']:
            options += [(dx, dy) for distance in (2, 4, 6) for dx, dy in ((0, distance), (0, -distance), (-distance, 0), (distance, 0), (-distance, distance), (distance, distance))]
        for scale, offset in ((scale, offset) for scale in (1, .98, .95, .9, .85, .8, .75) for offset in options):
            position = [old['position'][k]+offset[k] for k in (0, 1)]
            candidate = dict(old, **shape(name, position, old['yaw'], scale))
            if not free(candidate, others, protected + old_arrivals + current_arrivals, .25) or not road_clear(candidate):
                continue
            arrivals = [entrance(candidate, (v % 3 - 1)*3.5, 4+v//3*3.5) for v in range(7)]
            if any(any(rects_overlap((*p, 0, 0), rect(o), 1) for o in others) for p in arrivals):
                continue
            candidate['replaced_model'] = old.get('replaced_model', old['model'])
            buildings[index] = candidate
            return True
        return False

    landmark_models = {1: 'C_Ironworks_Foundry', 2: 'C_CentralExchange', 4: 'C_Highland_CivicSchool'}
    for i, b in enumerate(buildings):
        if b['landmark'] and b['district'] in landmark_models:
            name = landmark_models[b['district']]
            if not replace_building(i, name):
                raise ValueError('Landmark cannot fit safely: '+name)
            landmark = next(l for l in layout['landmarks'] if l['district'] == b['district'])
            landmark['model'] = name
            landmark['position'] = buildings[i]['position']

    # Preserve address ordering, dwelling/job flags and all authored NPC stops.
    # Select massing by land use, with workshops and conversions in mixed belts.
    for i, b in enumerate(buildings):
        if b['landmark']:
            continue
        d = b['art_district']
        name = None
        if d == 2:
            if not b['housing'] and b['district'] == 2 and i % 3 == 0:
                name = ['C_Market_Office_A', 'C_Market_Office_B'][(i//3) % 2]
            else:
                name = ['C_MixedUse_Shop_A', 'C_MixedUse_Shop_B', 'C_MixedUse_Corner_A', 'C_MixedUse_Corner_B'][i % 4]
        elif d in (0, 4) and b['housing']:
            name = ['C_RowHouse_A', 'C_RowHouse_B', 'C_RowHouse_C'][i % 3]
        elif d == 1 and (b['housing'] or b['label'] in ('REPAIR YARD', 'MACHINE SHOP', 'TOOL DEPOT')) and i % 3:
            name = ['C_WorkshopResidence_A', 'C_WorkshopResidence_B'][i % 2]
        elif d == 3 and (b['housing'] or b['label'] in ('DOCK OFFICE', 'SHIP CHANDLER', 'DISPATCH OFFICE')) and i % 3:
            name = ['C_ConvertedWarehouse_A', 'C_ConvertedWarehouse_B'][i % 2]
        if name:
            replace_building(i, name)

    arrivals = [entrance(b, (v % 3 - 1)*3.5, 4+v//3*3.5) for b in buildings+legacy for v in range(7)]
    protected += arrivals + old_arrivals

    def add(name, position, yaw=0, scale=1, z=0, blocking=True, role='street furniture', gap=3, clearance=.25):
        item = shape(name, position, yaw, scale, z)
        if not free(item, buildings+legacy+fixtures+props, protected, clearance) or (gap is not None and not road_clear(item, gap)):
            return None
        item.update({'district': nearest_district(position), 'role': role})
        if blocking:
            item['style'] = 12
            props.append(item)
        else:
            details.append(item)
        return item

    def nearest_district(position):
        return min(layout['districts'], key=lambda d: math.dist(position, d['center']))['id']

    # Replace the temporary cargo stacks and chimneys with the delivered objects.
    props[:] = [p for p in props if not (p['position'][0] == 222 and p['style'] == 4)
                and not (1285 <= p['position'][0] <= 1310 and 220 <= p['position'][1] <= 260 and p['style'] == 7)]
    for position in ([222, 632], [222, 646]):
        if not add('C_Ironworks_Stack', position, role='foundry chimney'):
            raise ValueError('Foundry stack obstructed')
    if not add('C_Harbor_QuayCrane', [1298, 242], role='cargo quay landmark'):
        raise ValueError('Quay crane obstructed')
    # The requested x=32 anchor crossed the old-town sidewalk; use its garden side.
    for p in ([24, 238], [24, 220], [24, 254]):
        if add('C_Sinhang_GardenPavilion', p, role='reservoir garden landmark'):
            break
    else:
        raise ValueError('Garden pavilion obstructed')

    def near_point(name, point, radius=5, role='duty equipment'):
        for distance in (radius, radius+2, radius+4):
            for k in range(16):
                angle = k*math.pi/8
                p = [point[0]+math.cos(angle)*distance, point[1]+math.sin(angle)*distance]
                yaw = math.degrees(math.atan2(point[0]-p[0], -(point[1]-p[1])))
                result = add(name, p, yaw, role=role)
                if result:
                    return result
        return None

    for duty in layout['duties']:
        if duty['kind'] == 2:
            bench = near_point('C_ServiceWorkbench_A' if duty['slot'] % 2 else 'C_ServiceWorkbench_B', duty['work'], 1.6, 'maintenance station')
            near_point('C_ToolChest', duty['work'], 4, 'maintenance tool storage')
            near_point('C_Service_MeterBox' if duty['slot'] % 2 else 'C_Service_DistributionPanel', duty['work'], 3, 'equipment under maintenance')
            if bench:
                # Supplied tools sit on the bench surface, outside the actor's slot.
                name = ['C_Toolbox_Closed', 'C_Toolbox_Open', 'C_RepairTools_Set'][duty['slot'] % 3]
                notes = assets[bench['model']]['notes']
                marker = next(p['position'] for p in notes['interaction_points'] if p['name'] == 'tool_drop')
                bw, bd, _ = assets[bench['model']]['envelope']
                tw, td, _ = assets[name]['envelope']
                local = [max(-(bw-tw)/2+.02, min((bw-tw)/2-.02, marker[0])),
                         max(-(bd-td)/2+.02, min((bd-td)/2-.02, marker[1]))]
                angle = math.radians(bench['yaw']); c, s = math.cos(angle), math.sin(angle)
                position = [bench['position'][0]+local[0]*c-local[1]*s, bench['position'][1]+local[0]*s+local[1]*c]
                tool = shape(name, position, bench['yaw'], z=notes['work_surface_z'])
                tool.update({'district': duty['district'], 'role': 'workbench contents', 'parent_model': bench['model'], 'parent_position': bench['position']})
                details.append(tool)
        elif duty['kind'] == 3:
            name = ['C_HandCart_A', 'C_HandCart_B', 'C_Cargo_HandPalletJack', 'C_Unloading_PalletStack'][duty['slot'] % 4]
            near_point(name, duty['work'], 3, 'logistics loading station')
            near_point('C_Unloading_SackPile', duty['supply'], 4, 'supply stock')
        elif duty['slot'] == 8:
            name = ['C_ServiceYard_Dressing_A', 'C_ServiceYard_Dressing_B', 'C_ServiceYard_Dressing_C'][duty['district'] % 3]
            near_point(name, duty['work'], 6, 'service courtyard')

    # Street furniture follows real frontage setbacks, outside the clear sidewalk.
    furniture = [a['id'] for a in catalog['assets'] if a['family'] == 'StreetProps'
                 and not a['id'].startswith(('C_ServiceYard_', 'C_MarketStall_'))]
    for index, name in enumerate(furniture):
        definition = definitions[name]
        anchor = definition.get('recommended_position')
        placed = add(name, anchor[:2], definition.get('recommended_yaw', 0), role='frontage furniture') if anchor else None
        for repeat in range(3):
            if repeat == 0 and placed:
                continue
            for offset in range(len(streets)):
                street = streets[(index*19+repeat*37+offset) % len(streets)]
                a, b = street['from'], street['to']; length = math.dist(a, b)
                if length < 50 or street['kind'] in (2, 3):
                    continue
                dx, dy = (b[0]-a[0])/length, (b[1]-a[1])/length
                side = 1 if repeat % 2 else -1
                t = .27 if repeat % 2 else .68
                depth = assets[name]['envelope'][1]
                distance = street['width']/2 + 3.3 + depth/2
                p = [a[0]+dx*length*t-dy*distance*side, a[1]+dy*length*t+dx*distance*side]
                yaw = math.degrees(math.atan2(dy, dx)) + (0 if side > 0 else 180)
                if add(name, p, yaw, role='frontage furniture'):
                    break

    for i, park in enumerate(layout['parks']):
        for side in (-1, 1):
            name = 'C_MarketStall_A' if side < 0 else 'C_MarketStall_B'
            if park['district'] == 2:
                near_point(name, [park['position'][0]+side*10, park['position'][1]+10], 3, 'market square stall')

    # Walkable surface modules have no movement colliders. Coast barriers remain
    # physical and the continuous bay collider prevents walking into the water.
    for y in range(42, 839, 4):
        for x in (1343, 1347):
            item = shape('C_Promenade_4x4', [x, y], 90, z=-.14)
            item.update({'district': 3, 'role': 'waterfront paving'})
            details.append(item)
        edge = shape('C_QuayEdge_4m', [1349.4, y], 90, z=-1.82)
        edge.update({'district': 3, 'role': 'quay edge'})
        details.append(edge)
        add('C_Railing_4m', [1349, y], 90, z=.04, role='waterfront railing', gap=None, clearance=0)

    connections = json.loads((root/'Resource/IndustrialLowPoly/Documentation/CityStreetModuleConnections.json').read_text(encoding='utf-8-sig'))
    modules = {m['id']: m for m in connections['modules']}

    def curb(name, start, heading, role):
        sockets = modules[name]['sockets']
        first, last = sockets[0], sockets[1]
        heading -= math.degrees(math.atan2(-first['outward_tangent'][1], -first['outward_tangent'][0]))
        angle = math.radians(heading); c, s = math.cos(angle), math.sin(angle)
        def rotate(p): return [p[0]*c-p[1]*s, p[0]*s+p[1]*c]
        offset = rotate(first['position']); position = [start[k]-offset[k] for k in (0, 1)]
        item = shape(name, position, heading, z=.04)
        item.update({'district': nearest_district(position), 'role': role, 'socket_start': list(start)})
        end = rotate(last['position']); end = [position[k]+end[k] for k in (0, 1)]
        item['socket_end'] = end
        item['socket_top_start'] = first['top_z']+.04
        item['socket_top_end'] = last['top_z']+.04
        details.append(item)
        tangent = rotate(last['outward_tangent'])
        return end, math.degrees(math.atan2(tangent[1], tangent[0]))

    # Socket-connected rounded garden edges use the supplied radii without
    # stretching curves. Keep the cross-shaped park paths open at their ends.
    for park in layout['parks']:
        x, y = park['position']; w, h = park['size']
        radius, curve_name, steps = (8, 'C_Curb_Curve_R8_15', 6) if min(w, h) >= 30 else (4, 'C_Curb_Curve_R4_22p5', 4)
        w, h = int((w-2*radius)/2)*2+2*radius, int((h-2*radius)/2)*2+2*radius
        start = [x-w/2+radius, y-h/2]; heading = 0
        for side in range(4):
            count = int(((w if side % 2 == 0 else h)-2*radius)/2)
            for step in range(count):
                point, after = curb('C_Curb_Straight_2m', start, heading, 'garden curb')
                # Omit the middle six metres for the existing park paths.
                if abs(step-(count-1)/2) < 1.5:
                    details.pop()
                start, heading = point, after
            for _ in range(steps):
                start, heading = curb(curve_name, start, heading, 'garden curb')

    # Representative frontage runs are batched by spatial cell at load time.
    # Gaps at intersections and driveways preserve access instead of fencing roads.
    for index, street in enumerate(streets):
        if index % 11 or street['kind'] == 3:
            continue
        a, b = street['from'], street['to']; length = math.dist(a, b)
        if length < 45:
            continue
        dx, dy = (b[0]-a[0])/length, (b[1]-a[1])/length
        for side in (-1, 1):
            heading = math.degrees(math.atan2(dy*side, dx*side))
            for step in range(8, int(length)-8, 2):
                p = [a[0]+dx*step-dy*side*(street['width']/2+.2), a[1]+dy*step+dx*side*(street['width']/2+.2)]
                if any(j != index and segment_rect_distance(s['from'], s['to'], (*p, 2.5, 2.5)) < s['width']/2+.4 for j, s in enumerate(streets)):
                    continue
                name = 'C_Curb_Diagonal_2m' if abs(dx) > .2 and abs(dy) > .2 else 'C_Curb_Straight_2m'
                if step % 34 == 16 and step+4 < length-8:
                    centre = [p[0]+dx, p[1]+dy]
                    if any(j != index and segment_rect_distance(s['from'], s['to'], (*centre, 5, 5)) < s['width']/2+.4 for j, s in enumerate(streets)):
                        continue
                    start = [p[0]-dx*side*(2-side), p[1]-dy*side*(2-side)]
                    for module in ('C_Curb_Transition_Left', 'C_Curb_Driveway_2m', 'C_Curb_Transition_Right'):
                        start, heading = curb(module, start, heading, 'accessible driveway curb')
                elif step % 34 == 18 and step-2 >= 8:
                    continue
                else:
                    curb(name, [p[0]-dx*side, p[1]-dy*side], heading, 'street curb')

    layout['version'] = 3
    layout['details'] = details
    layout['asset_integration'] = {'city_models': len(assets), 'replaced_buildings': sum('replaced_model' in b for b in buildings),
        'solid_city_props': sum(p.get('model', '').startswith('C_') for p in props), 'batched_details': len(details),
        'source_models_unchanged': True, 'clock_tower': 'already included in C_CentralExchange; standalone module kept in runtime library',
        'reserve_module_policy': 'Standalone tower is embedded in exchange; corner/T-return modules remain stocked for matching road/coast junctions.',
        'unused_modules': sorted(set(assets)-{b['model'] for b in buildings}-{p.get('model') for p in props}-{d['model'] for d in details})}
    return layout
