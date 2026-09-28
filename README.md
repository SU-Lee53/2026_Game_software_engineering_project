# Level 1 hunting prototype

The application starts in Level 1. Esc, then T restarts the original tutorial;
Esc, then N starts a fresh randomized Level 1 run and resets progress.
Completing the tutorial and pressing Enter also starts a fresh Level 1 run.

- WASD moves, Shift runs, Space dodges, LMB attacks, RMB aims.
- 1/2/3 selects fists/pistol/baton. R reloads, Q uses a medkit.
- E collects loot within 4 world units when no obstacle blocks it.
- Tab pauses play and opens stats; 1-4 spends a point on the displayed stat.
- Defeats give 40 XP, medkits/ammo give 10 XP, crystals give 30 XP.
- Cumulative level thresholds are 100, 300, 600, 1000, ...; character cap is 50.
- Each level gives 10 max HP, 2 damage and one stat point.
- The stage goal is 300 XP plus one allocated point. Hunting continues afterward.
- Eight enemies spawn per wave, with an eight-second break after all are defeated.
- Death returns the player to camp, retaining XP, stats and collected items.
- Gameplay progress is session-only. Mesh caching is independent of map generation.

Randomized 24-unit blocks contain buildings, groves and storage yards with street
furniture. Block obstacles stay inside an 18-unit inset, leaving connected lanes
through the spawn intersections. The arrival plaza remains open around supplies.

Normalized box and circle vertices (also used for ellipses and tree crowns) are cached
beside the executable at Cache/primitives-v1.bin. A valid version/checksum loads the
mesh without regenerating its vertices. Missing/corrupt caches regenerate; write errors
are reported to the console and leave an in-memory fallback. Water ripples and campfire
motion use Shaders/Environment.vs and Environment.fs. Shader failure logs an error and
stops initialization; there is no fixed-function fallback. Project builds copy shaders beside the executable.

Rendering requires an OpenGL 3.3 core context. All shaders use GLSL 330 core.
RendererPipeline.cpp triangulates changing geometry into a streaming VAO/VBO,
orphaning its buffer once per frame and appending each draw with `glBufferSubData`,
while terrain batches use a static VBO rebuilt only when the level changes.
It uploads explicit MVP matrices and submits all passes through glDrawArrays. Lines and
points expand into screen-width triangles. Windows GDI creates the ASCII font
atlas once; HUD and world labels render as textured triangle batches per line.
The existing scene graph retains visibility culling, clipping and pass order.

The HUD shows a 0.5-second average FPS and the previous completed frame's actual
glDrawArrays count, split into geometry (including post-processing) and text.
The total includes the statistics HUD itself. Text now counts per submitted line,
not per character. These are application draw calls, not GPU driver batch counts.

## Performance profile log

The console prints one JSON object per line about once per second. Standard output
contains only profile JSON; startup diagnostics and errors use standard error.
Run from `SimpleGame/` and redirect output to retain a session, for example:

```powershell
..\x64\Release\SimpleGame.exe > profile.jsonl
```

Each line has `schema: "simplegame.profile.v1"`, `window_index`, `uptime_s`,
`window_s`, `frames`, `fps`,
`cpu_ms`, `gpu_ms`, `gauges`, and `counters`. Timing entries contain `avg`, `p95`,
`max`, and `samples`; all times are milliseconds. CPU draw sections include scene
building, collection, world submission, post submission, overlay, cleanup and
other work. GPU timers report world, post and overlay execution after asynchronous
queries complete, so their sample counts can lag the frame count. `frame.interval`
includes event-loop pacing, and `frame.swap`
can include presentation waiting. Counters report totals in that window, while
gauges report sampled values such as draw calls and visible scene entries.
`profile.write` reports the previous window's JSON serialization and console cost.
`render.mesh_build`, `render.stream_submit`, `render.text_build`, and `render.hud`
are nested measurements, so they should not be added to the top-level draw sections.
The first window can include startup work; use later windows for steady-state FPS.

To profile another section, include `ProfileLog.h` and place
`ProfileLog::Scope scope("subsystem.operation");` at its start. Use
`ProfileLog::Get().Count("subsystem.event", amount)` for event totals and
`Gauge` for sampled sizes. Keep metric names stable so JSONL sessions can be
compared by scripts or AI tools.

Manual verification (builds and screen checks are performed by the user):

1. Build Debug and Release x64; launch and check shader/cache console messages.
2. Walk around obstacles and water, reach all enemies, and collect the starting crystal.
3. Try each weapon, reload, dodge an attack, take damage and consume a medkit.
4. Reach 100 XP, spend each stat in separate runs, and check the displayed/effective values.
5. Reach 300 XP and allocate a point; confirm completion text and continued hunting.
6. Clear a wave, collect drops, and confirm the next wave after eight seconds.
7. Die and confirm camp respawn with retained progress; pause and check input is suspended.
8. Restart the application and confirm the cache-load message; remove or damage the cache
   while the game is closed and confirm regeneration on next launch.
9. Use Esc/N for a fresh map and Esc/T to exercise the original tutorial.

10. Check the FPS/draw-call HUD during movement, pause, combat and window resizing.
11. Check text, translucent roofs, shadows, water/fire, and post-processing in both levels.

The agent did not build or run the game or inspect rendered screens.
