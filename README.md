# Sinhang / Living City

The executable starts the story game in Sinhang Old Town at 08:00. It is an
ongoing world rather than a tutorial or a sequence of completed stages. Residents
and field groups have jobs, knowledge, routes and schedules. Time advances
while the player explores. The evidence bag can be moved by the mechanic,
recovered by security, or taken by the player. Conversations, violence, witness
reports and phone calls change relationships and later events.

The playable area is one continuous mainland port city, 1400 by 880 world
units. Central Market sits in the middle, surrounded by Sinhang Old Town to the
southwest, Ironworks to the northwest, Harborfront to the east and Highland
Gardens to the northeast. The original reservoir, evidence quest and named
characters remain in Old Town. The dock ledger, internal affairs review and
redevelopment announcement retain their existing offscreen quest scripts.

The city adds 505 buildings to the original neighborhood and its 14-building
extension. The shared road network has radial avenues, a ring boulevard, a
commercial diagonal, unequal central blocks, large industrial blocks and T
junctions, dock access spurs, garden crescents and pedestrian links. Its 274
segments include 191 oblique segments; buildings follow their street frontage
with varied spacing and setbacks. Road rendering, minimap and navigation use
the actual segment shape rather than its axis-aligned bounding rectangle. Commercial apartments and local shops blend
through a two-block mixed-use belt into houses, repair shops, worker housing
and dock offices. Heavy industry stays on the outer industrial blocks. Five
small parks and an eastern waterfront promenade connect daily activities.
Central Market is surrounded by the other four districts. District ownership
covers the city continuously, including transitional streets.

Landmarks are Reservoir Gardens, Twin Stack Foundry, Central Exchange with
Exchange Square, Cargo Quay, and Civic Green School with its park. Current
landmarks combine existing Resource models. The next asset brief requests
purpose-built landmarks and mid-rise mixed-use buildings. See
[the city design and resource brief](Resource/CITY_ASSET_REQUESTS.md) for real
city references, coordinates and delivery requirements. The design draws on
Downtown Brooklyn's commercial-to-residential transition, Greenpoint–Williamsburg's
mixed-use waterfront, and Yokohama's commercial/cultural waterfront redevelopment.

Each district has 20 registered residents and four additional faction garrison
NPCs. Another 100 faction NPCs work across the city, in addition to the nine
original story combatants. Each district assigns eight street patrols, four
facility guards, four maintenance workers and four supply runners. Four further
garrison guards cover independent local posts. All 120 regional combatants have
dispersed posts, supply/rest locations and inspection stops, rather than
congregating at five camps. Work, inspection, deliveries and staggered breaks
use different routines. Maintenance and supply workers wear existing job models;
weapons are holstered during routine work/rest and crates appear during deliveries.
Neutral routine paths stay inside their assigned district. Pursuit and support
can leave it when the situation requires. The five rulers remain Security,
Organization, Smugglers, Rangers and Union. Hostile patrols can meet at the Old Town road junction
and on the approach to Cargo Quay. They engage after sustained line of sight and resume
their patrols if contact breaks or their factions make peace. Service yards also allow faction combat.
Carrying a weapon on a public street produces a warning, while
aggression, hostile standing and restricted areas can still provoke guards.
Pursuit stays within the unit's duty area. Allied factions can answer nearby
support calls. Talk to a regional
patrol to change player standing or arrange faction alliances and hostilities.
The patrols' two treaty targets together cover all ten faction pairs. C / 5
negotiates a player truce with the current or most recently visited ruler.

## Build and run

Install Visual Studio 2022's **Desktop development with C++** workload with the
v143 toolset and Windows SDK. The checkout includes the prepared game assets
in `Resource/Runtime/game-assets.zip`. MSBuild extracts the pack automatically.
Run these commands from the repository root in a
Developer PowerShell:

```powershell
msbuild SimpleGame.sln /p:Configuration=Debug /p:Platform=x64
msbuild SimpleGame.sln /p:Configuration=Release /p:Platform=x64
cd SimpleGame
..\x64\Debug\SimpleGame.exe
```

The Windows solution supports Debug and Release on x64 and x86. The build
compiles the vendored GLFW and GLEW sources with the game and links the MSVC
runtime statically. A clean build needs no network access or separate GLFW,
GLEW, or MSVC runtime DLL. Windows and an OpenGL 3.3-capable graphics driver
provide the system libraries.

The build copies shaders, `Fonts/`, `UI/`, `Resource/Runtime` and `licenses/` next to the executable.
Distribute those folders with the executable, and include `monitoring/` if using
the optional world monitor. If the prepared resource pack is missing, follow
the resource preparation steps below. Save files are relative to the working
directory. The game uses [Noto Sans KR Regular](https://github.com/notofonts/noto-cjk/tree/Sans2.004/Sans/SubsetOTF/KR)
for Korean HUD text, dialogue and world labels. [stb_truetype](https://github.com/nothings/stb/blob/31c1ad37456438565541f4919958214b6e762fb4/stb_truetype.h)
rasterizes glyphs into OpenGL texture atlases. The font's OFL license ships in the
Fonts folder.

Rendering requires an OpenGL 3.3 core context. Startup shader and resource errors
are printed to standard error. Performance JSON collection and console output
are disabled by default. Set `SIMPLEGAME_PROFILE_LOG=1` before launching the game
to enable the once-per-second performance log when diagnosing an issue.

The vendored sources and licenses are under `SimpleGame/Dependencies/`.
Versions are [GLFW 3.5.1](https://github.com/glfw/glfw/releases/tag/3.5.1)
and [GLEW 2.3.1](https://github.com/nigels-com/glew/releases/tag/glew-2.3.1).

## Play

- WASD moves, Shift runs, Space dodges, LMB attacks, RMB aims.
- The scooter starts beside you. Press V beside it to mount, steer and accelerate with WASD, and hold Space to brake. Press V while riding to stop and dismount. The map marks its parked position.
- At low speed pedestrians step aside. Faster scooter impacts slow you down and can injure or knock down residents and guards. Witnesses react to the collision.
- Tap Space again when the turquoise ring appears under your feet to burst forward.
  Hold a new movement direction on the second press to cut around a corner.
- Scroll the mouse wheel up to zoom in or down to zoom out.
- E interacts or talks; number keys select a dialogue response.
- E beside a blue PHONE RELAY toggles phone communication. E beside an orange
  ROAD CHECKPOINT toggles NPC travel along that road. Players can still pass.
- C opens contacts. J opens the journal with recent events, evidence recipients
  and the results of the investigation. Press 4 to leave a conversation or put
  the phone away.
- M cycles the minimap through local view, city overview and hidden. It shows
  buildings, roads, the player and facing direction, nearby NPCs, the current
  lead, phone relays, road checkpoint states, parks and the bay. The overview
  names the districts; violet marks their landmarks. Cyan marks the player, yellow the lead, and NPC
  colors distinguish civilians, neutral troops, allies and hostile troops.
- Tap Tab to switch back to the previous weapon. Hold Tab to open the weapon wheel, point toward a slot with the mouse, then
  release Tab to equip it. Esc cancels. The game pauses while the wheel is open.
- 1–6 selects fists, pistol, bat, SMG, AR or shotgun. Getting the pistol from
  the mechanic or evidence bag also unlocks the other firearms.
- Every firearm has its own magazine and reserve. R reloads the equipped gun.
  F uses a nonlethal strike or restrains a surrendering guard. Q uses a medkit.
- Esc pauses; S saves, L loads and N starts a new world while paused.

The save file is `SimpleGame/story-world.sav` when running from `SimpleGame/`.
It includes the world clock, NPC positions and state, bag custody, knowledge,
relationships, recent events and player equipment. A failed save preserves the
previous file, and a failed load lets you continue the current session.
World format 15 stores the evidence lead, cargo investigation, parcel, cans and
reporter follow-up alongside the city's
district moods, rumor knowledge and deliveries, road/relay switches, treaties,
courier trips, assigned home/work/errand/social locations, arrival/dwell state,
patrol posts and respawn generations. Version 6, 7, 8 and 9 worlds are upgraded to the continuous
city layout. Regional NPC addresses, posts and routines are reassigned, and
player positions in the former districts are relocated. Old Town positions stay
put, and old checkpoint closures conservatively close routes touching their
former endpoint districts. Old circular paths are
discarded. Generated saves are ignored by Git.

Residents commute between individual home/work addresses, shops and places to
rest. Shift hours and staggered dwell times keep them from moving in lockstep.
Dwell time starts after arrival rather than counting down during travel.
Couriers follow connected city streets and their route corners, wait at delivery stops and return
to their home district; they rest at home outside working hours. Regional
residents seek shelter at home when threatened instead of disappearing there.

Two residents per district carry rumors on physical trips. Local conversations
share knowledge; phone calls move it one road connection every eight real
seconds when both relays and a living participant at each end are available.
Closing a checkpoint stops its couriers, including trips already in progress.
Disable phone relays and close every connecting road to isolate a district;
other open routes can still carry information. Existing reports are remembered.
Violence, evidence, camera interference, aid and the initial search are distinct
rumor types. Violence raises tension, which gradually settles. Regional field
units and garrisons respawn after about three real seconds at another valid
position, away from the player; field units use a separate clear entrance near another local post and resume
their assigned job. Occupied entries are rejected instead of stacking actors.
Original named story combatants keep their existing persistent defeat behavior.

## Local world monitor

After rebuilding, the game automatically starts a hidden local monitor server
when needed. Press **F1** in the game to open the dashboard in your default browser.
The default address is <http://127.0.0.1:8765/>. Python 3.10+ must be installed.
The automatic server exits about 10 seconds after the last game stops sending.
A manually started `python monitoring/server.py` server remains open until stopped.
Live NPC and field combatant states are sent as JSON once per second. The HTML dashboard shows per-person
status, district moods and tension, rulers, active/total counts, registered home
populations, building counts, phone/road blocks, rumor deliveries, respawns, faction treaties and
stale connections. District cards also show their landmark, mixed-use building
count and district duty count. Troops count toward their current district;
the city edge and bay retain a separate fallback area. Multiple
world IDs are supported without committing to a future world-transfer protocol.
Person details include their routine, whether they are traveling or dwelling,
remaining dwell time, and assigned home and work coordinates.
See [the monitor guide](monitoring/README.md) for setup, schema and integration boundaries.

## Implementation

`StoryGame` is the active game loop and player interaction layer. `StoryWorld`
owns the simulation state. It advances NPC routines, guard perception and combat,
bag competition, conversations, faction relationships and offscreen events.
`StoryRegion.cpp` owns district population, diplomacy, rumor transport and respawns.
`CityLayout.h` declares the city arrays used by simulation, rendering, collision and the
minimap. `CityLayout.cpp` defines the shared data once. Run `python tools/prepare_city.py`
to regenerate both files and the city JSON outputs. Use `--check` to verify them.
NPCs navigate a collision-based grid with road preference and optional camera
avoidance. `TutorialGame` supplies the original map and region dressing, collision
queries, actors and combat effects; its tutorial progression and hunting waves
are not called by the active loop. `RendererHud` shows the story journal and
dialogue choices.

The original resident profiles keep authored names, jobs, caution, courage,
loyalty and individual conversation leads. Additional residents follow district
routines and courier routes. Combatants patrol, notice weapons, search last
known positions, retreat and call allies. A reported driver can be caught only
if the collector physically reaches him. The original story quests remain
concentrated in Sinhang; the additional districts provide population, faction
and communication simulation alongside distinct building and street dressing.

The headless world checks can be built separately with
`msbuild tests\StoryWorldTests.vcxproj /p:Configuration=Debug /p:Platform=x64`
and run from `%TEMP%\SimpleGameStoryWorldTests\Debug\StoryWorldTests.exe`.

## Resource meshes

The City delivery is connected alongside the version 0.2 assets. All 476 current
GLB exports are numerically audited. The 69 City models and their 138 LOD exports
retain their native Z-up/-Y-forward coordinates; older Y-up exports keep their
original conversion. The runtime contains 395 models and 16 base-color texture
layers (124.2 MiB), including shared skeletal palettes. Source Blender/GLB files
and the author's catalogs remain untouched.

City buildings replace 332 of the 505 generated buildings while retaining address
indices, job/home assignments and the dispersed NPC duty stops. Dedicated exchange,
foundry, school, pavilion and cargo crane models establish district landmarks.
There are 316 new solid City props and 3,093 walkable/surface details. The latter
are baked into 172 spatial cell meshes, rather than submitted individually.
Small solid City models choose LOD1 below 48 projected pixels; static detail
batches use the supplied LOD1 geometry. Full envelopes include both LODs.
See [integration notes](Resource/CITY_MODEL_INTEGRATION.md) and the generated
[placement report](Resource/City/model-integration.json). Version 11 saves accept
versions 6–10; version 10 restores new arrival addresses and clears blocked actor,
player and bag positions. Game build and visual checking remain manual.

The 43 dedicated building prefabs are matched by district and exact game label,
including separate clinics, offices, housing, shops, foundries and warehouses.
Original story labels such as GARAGE and PUMP HOUSE have explicit compatible
mappings. Buildings retain their authored origin, door centre and proportions.
Measured outside-detail envelopes determine their uniform scale, collider,
shadow and culling height. NPC arrival positions use the same dimensions, so
shrinking a prefab does not leave the old parcel as an invisible wall. The kits
supply exteriors; building interiors are not navigable.

| Location / actor | Resource use |
| --- | --- |
| Sinhang | Dedicated row houses, laundry, grocery, workshop and public offices |
| Ironworks | Foundry, machine shop, depot, mill, canteen and workers' housing |
| Market | Market hall, cafe, pharmacy, tailor, trading house and apartments |
| Harbor | Terminal, warehouses, fish market, dock offices and canal water |
| Highland | Clinic, cooperative, school, community hall, bakery and family homes |
| Residents | 100 district appearance recipes with skin, head, clothing and accessory variation |
| Factions | Separate garrison/field outfits, four garrison faces and six field variations per faction |
| Original named jobs | Dedicated mechanic, shopkeeper and fisher presets |

Residents' bags follow the simulation's actual courier assignments. One item
occupies each part slot; a courier satchel replaces any conflicting backpack.
All human appearances share one verified animation library rather than copying
palettes for each face. Idle, walk, run, attack, aim and surrender remain joined
by work, conversation, carrying, guard duty, shelter and phone routines. Crates
and handsets follow the skeleton. Phone poses are transient and accompany real
phone rumor reports; disabled relays do not generate those reports. Relay panels
and checkpoint booms open/close with network state rather than looping.

Other props, nature, pickups, cameras and campfire logs continue using supplied
geometry. Vehicles, weapons and cameras use assemblies of the pack's parts where
no dedicated model exists. HUD marks, shadows, tracers, fire and mist remain
generated effects. The shader uses base color and diffuse lighting; original
normal/roughness maps remain available. Revised dogs are audited but the current
game has no dog actors or handler AI, so the revision does not spawn new dogs.

To run asset tests before the first game build, extract the prepared pack once
from the repository root in PowerShell:

```powershell
Expand-Archive -LiteralPath Resource/Runtime/game-assets.zip -DestinationPath Resource/Runtime -Force
```

Normal game builds extract the pack and copy it with the manifest beside the executable;
Python is not a game runtime dependency. After editing/exporting GLBs or their
assembly data, prepare the pack and generated ResourceBindings.h again, then
build the game and restart it:

```powershell
python tools/prepare_resources.py
python -m unittest discover -s tests -p test_resource_pack.py -v
```

Python with numpy is needed only for conversion and numerical tests. The checks
cover all current exports, source hashes, geometry, shared skeletons, loop
boundaries, handset attachment, part slots, collider bounds and project copying.
They do not compile or render the game. Builds and screen review remain manual.

## Manual verification

Per `AGENTS.md`, the user performs builds and screen checks.

1. Build Debug and Release x64; launch from `SimpleGame/` and check shader and
   resource messages.
2. Confirm Old Town starts at 08:00 without a tutorial or Level 1 transition.
3. Ask the mechanic about the bag; wait until security receives its lead and
   observe the chief travel to the pump house. Repeat with an early warning.
4. Walk around buildings and water while NPCs travel. Check that they follow
   open paths and that sight lines and gunshots affect guard behavior.
5. Take the bag before security in one run; allow security to take it in another.
   Recover it by speaking to internal affairs and then the chief.
6. Deliver medicine, speak to the driver and send the drive to different contacts.
   Check the journal and relationships after each choice.
7. Fight, flee, restrain a surrendering guard and return after injury. Verify the
   clock and NPC state keep advancing.
8. Visit the motel, road and warehouse; watch each faction patrol. Provoke one
   combatant, then verify nearby allies respond to its support call. Injure an
   enforcer and check that it retreats toward its faction post.
9. Save and load in different situations; confirm NPC positions, bag custody,
   events, player equipment and relationships persist.
10. Check rendering and FPS during movement, conversation, combat and resizing.
11. Walk from Old Town through mixed-use streets to Central Market, then to the
    industrial blocks, waterfront and garden neighborhood. Check continuous
    sidewalks, changing building types, all five landmarks and the quay.
    Confirm M cycles local/city/hidden maps and follows the player and network states.
12. Use relays and checkpoints separately and together. In the monitor, compare
    phone deliveries with traveler deliveries and verify blocked routes stop NPCs.
13. Defeat a regional field unit; verify a new generation appears at another local entry after
    about three seconds. Check that a garrison replacement stays in its district.
14. Negotiate alliances/hostilities and player truces. Save/load with a blocked
    road, disabled relay and traveling courier; check the monitor retains them.
15. Observe residents at home, work and errands; check that they stop after
    arrival and couriers return home. Compare the routine and dwell fields in
    the monitor. Confirm troops start spread across streets and facilities, with individual
    inspection, work, delivery and break stops,
    public weapon carrying warns without automatic firing, and restricted-facility faction
    encounters require observation rather than immediate fire.
16. Inspect each district's building theme, crescents and service facilities. Check door sides,
    building fade, lamp glow positions, tree bases and the bay surface. Inspect
    idle/walk/run transitions, aiming, melee, surrender, death and hand-held
    weapons; check faction colors do not recolor faces. Compare camera, loot,
    evidence bag and props with their interaction positions. These screen checks
    and Debug/Release x64 builds are performed by the user.
17. Check the revision's exact-label buildings in every district. Approach the
    walls and outside props, compare NPC arrival positions with the new collision
    envelopes, and inspect window/door proportions and building fade. Observe
    work, talk, carrying, shelter and actual phone reports. Toggle relays and road
    checkpoints, checking panel/boom endpoints and the unchanged communication
    rules. Save/load and verify transient phone props disappear cleanly.

## City layout checks (no game build)

Run `python -B -m unittest discover -s tests -p test_city_layout.py` and
`python tools/prepare_city.py --check`. They check connected streets, continuous
district coverage, resource envelope/scale agreement, sidewalk clearance,
clear entrances, mixed-use distribution, dispersed duty posts, courier routes and
landmarks. C++ compilation, game launch and visual acceptance remain manual
under AGENTS.md. New assets should be cooked before regenerating city data.

Street research and the current patrol/work allocation are documented in
[the streets and duties note](Resource/CITY_STREETS_AND_DUTIES.md). This includes
the Edinburgh, Boston and Barcelona references, resource follow-ups and acceptance
checks. NPC details in the monitor include `duty` separately from the current
routine and task. Version 9 saves reassign their former camp populations.
