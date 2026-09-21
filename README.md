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

Each randomized map has at most one isolated rectangular obstacle per 24-unit cell.
Maximum size is 8, center jitter is at most 2, and actor radius is 0.65.
The minimum gap between expanded obstacles is 24 - 4 - 8 - 1.3 = 10.7 units.
Obstacles never meet the outer boundary. All walkable areas are consequently connected;
solid building interiors and water are intentionally excluded from walkable terrain.
Spawn positions use grid intersections outside these expanded footprints.

Normalized box and circle vertices (also used for ellipses and tree crowns) are cached
beside the executable at Cache/primitives-v1.bin. A valid version/checksum loads the
mesh without regenerating its vertices. Missing/corrupt caches regenerate; write errors
are reported to the console and leave an in-memory fallback. Water ripples and campfire
motion use Shaders/Environment.vs and Environment.fs. Shader failure logs an error and
falls back to static rendering. Project builds copy shaders beside the executable.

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

The agent did not build or run the game or inspect rendered screens.
