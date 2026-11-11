# Sinhang / Living City

The executable starts the story game in Sinhang's outskirts at 08:00. It is an
ongoing world rather than a tutorial or a sequence of completed stages. Residents
and field groups have jobs, knowledge, routes and schedules. Time advances
while the player explores. The evidence bag can be moved by the mechanic,
recovered by security, or taken by the player. Conversations, violence, witness
reports and phone calls change relationships and later events.

The currently playable district is the outskirts village and reservoir. The dock
ledger, internal affairs review and redevelopment announcement are simulated as
offscreen events; their districts are not yet explorable. The old hunting code
remains in the repository as rendering and collision infrastructure, but it is
not the application's starting game.

## Build and run

Install Visual Studio 2022's **Desktop development with C++** workload with the
v143 toolset and Windows SDK. Run these commands from the repository root in a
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

The build copies shaders, `Fonts/` and `licenses/` next to the executable.
Distribute those folders with the executable, and include `monitoring/` if using
the optional world monitor. Save files are relative to the working directory.
The game uses [Noto Sans KR Regular](https://github.com/notofonts/noto-cjk/tree/Sans2.004/Sans/SubsetOTF/KR)
for Korean HUD text, dialogue and world labels. [stb_truetype](https://github.com/nothings/stb/blob/31c1ad37456438565541f4919958214b6e762fb4/stb_truetype.h)
rasterizes glyphs into OpenGL texture atlases. The font's OFL license ships in the
Fonts folder.

Rendering requires an OpenGL 3.3 core context. Startup shader and resource errors
are printed to standard error. The renderer writes performance JSON to standard
output about once per second.

The vendored sources and licenses are under `SimpleGame/Dependencies/`.
Versions are [GLFW 3.5.1](https://github.com/glfw/glfw/releases/tag/3.5.1)
and [GLEW 2.3.1](https://github.com/nigels-com/glew/releases/tag/glew-2.3.1).

## Play

- WASD moves, Shift runs, Space dodges, LMB attacks, RMB aims.
- Scroll the mouse wheel up to zoom in or down to zoom out.
- E interacts or talks; number keys select a dialogue response.
- C opens contacts. Tab opens the journal with recent world events.
- 1/2/3 selects fists/pistol/baton. F uses a nonlethal strike or restrains a
  surrendering guard. R reloads, Q uses a medkit.
- Esc pauses; S saves, L loads and N starts a new world while paused.

The save file is `SimpleGame/story-world.sav` when running from `SimpleGame/`.
It includes the world clock, NPC positions and state, bag custody, knowledge,
relationships, recent events and player equipment. Generated saves are ignored
by Git.

## Local world monitor

After rebuilding, the game automatically starts a hidden local monitor server
when needed. Open <http://127.0.0.1:8765/>. Python 3.10+ must be installed.
The automatic server exits about 10 seconds after the last game stops sending.
A manually started `python monitoring/server.py` server remains open until stopped.
Live NPC and field combatant states are sent as JSON once per second. The HTML dashboard shows per-person
status, village summaries, active/total counts and stale connections. Multiple
world IDs are supported without committing to a future world-transfer protocol.
See [the monitor guide](monitoring/README.md) for setup, schema and integration boundaries.

## Implementation

`StoryGame` is the active game loop and player interaction layer. `StoryWorld`
owns the simulation state. It advances NPC routines, guard perception and combat,
bag competition, conversations, faction relationships and offscreen events.
NPCs navigate a collision-based grid with road preference and optional camera
avoidance. `TutorialGame` currently supplies the existing village map, collision
queries, actors and combat effects; its tutorial progression and hunting waves
are not called by the active loop. `RendererHud` shows the story journal and
dialogue choices.

Eighteen residents have authored names, jobs, daily visit points, caution,
courage, loyalty and individual conversation leads. Other residents continue
their ordinary routines. Nine field combatants belong to security, the local
organization or warehouse smugglers. They patrol their own areas, notice weapons
and trespass, search a last known position, fire, retreat when badly wounded and
call nearby members of their own faction for support. A reported driver can be
caught only if the collector physically reaches him. Save format version 4
includes these additional people and states; older story saves are not compatible.

The five Korean design documents in the repository describe the larger world,
NPCs and field enemies. The current code implements a playable starting district
and a subset of those plans. Additional city districts, characters, schedules,
quests and art are still to be built.

The headless world checks can be built separately with
`msbuild tests\StoryWorldTests.vcxproj /p:Configuration=Debug /p:Platform=x64`
and run from `%TEMP%\SimpleGameStoryWorldTests\Debug\StoryWorldTests.exe`.

## Manual verification

Per `AGENTS.md`, the user performs builds and screen checks.

1. Build Debug and Release x64; launch from `SimpleGame/` and check shader and
   resource messages.
2. Confirm the village starts at 08:00 without a tutorial or Level 1 transition.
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
