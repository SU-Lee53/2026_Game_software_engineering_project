# Scene graph behavior checks

These tests do not create a window or use OpenGL. They cover inherited position,
visibility, nested clipping, children outside parent bounds, transparent ordering,
height-aware culling, early group culling, and independent hierarchy copies/removal.

Run manually in a Visual Studio 2022 Developer PowerShell from the repository root:

```powershell
msbuild tests/SceneGraphTests.vcxproj /p:Configuration=Debug /p:Platform=x64
& "$env:TEMP/SimpleGameSceneGraphTests/Debug/SceneGraphTests.exe"
```

Build and execution were intentionally left to the user, per AGENTS.md.

`StoryWorldTests.vcxproj` additionally covers the original quest behaviors and
the five-district population, unique IDs, continuous city routes, respawn
relocation, separate phone/traveler rumor paths, road/relay blocks and saved
treaties/network state. Build/run this project manually using the same x64
configuration; its executable is under `%TEMP%/SimpleGameStoryWorldTests/Debug/`.

Additional source cases cover populated city blocks and clear entrances, individual
resident addresses, arrival-based dwell timing, dispersed duties at startup,
public weapon warnings, protected public streets and delayed service-yard engagement, plus
version 7, 8 and 9 save migration to the new addresses and duty posts. C++ build and
execution remain manual per AGENTS.md.

The monitor's Python tests run without building the game or opening a window:

```powershell
python -B -m unittest discover -s tests -p test_monitor_server.py
node --check monitoring/app.js
```

## Resource data checks

With Python and numpy installed, run `python -B -m unittest discover -s tests -p test_resource_pack.py -v`.
The checks cover all current GLBs, source and generated-binding hashes, GPU
limits, geometry, shared animation libraries, routine loops, handset attachment,
resident part slots and actual courier assignments, 43 exact-label buildings,
measured bounds, water and mechanism endpoints, and project packaging. They do
not build, launch or capture the game. After resource edits, regenerate the pack
and ResourceBindings.h with `python tools/prepare_resources.py`, then rebuild the
game manually. The C++ arrival test uses the same asset collider metadata.

## Continuous city data checks

Run `python tools/prepare_city.py --check` and
`python -B -m unittest discover -s tests -p test_city_layout.py`. These verify
continuous district coverage, central commerce surrounded by four districts,
connected street geometry, mixed-use blocks, individual home/job lots, resource
envelope scales, sidewalk clearance, building overlap, accessible entrances,
courier routes and all five landmarks. No game build, launch or screen analysis
is performed. The authoring script generates both JSON and C++ data.

The city suite also checks oblique/curved road geometry, unequal road lengths,
physical street connectivity, rotated resource/collision bounds, every arrival
offset, clear duty/respawn entrances, distinct patrol/guard/maintenance/logistics
roles and four-unit navigation reachability. Guard tasks remain reachable inside
the assigned district. C++ source cases cover role cycles and migration of version
9 camp populations; those C++ cases are not built or executed by the agent.

## Delivered City asset integration

Run `python -B -m unittest discover -s tests -p test_city_asset_integration.py`.
Eight numerical cases cover every native Z-up City LOD, union envelopes, unchanged
address/duty ordering, appropriate landmarks and equipment, quest/sidewalk access,
cell-baked geometry limits, socket positions and driveway heights, bench surfaces
and the continuous waterfront railing. Run it with the existing 14 city layout
and 13 resource pack cases. These checks do not build or display the game.

The C++ source includes a version 10→11 save case checking refreshed home arrivals,
blocked-position correction and preserved health/faction. Its build and execution
remain manual. The authoring chain is `prepare_resources.py` then `prepare_city.py`;
`prepare_city.py --check` also checks the generated model-integration report.
