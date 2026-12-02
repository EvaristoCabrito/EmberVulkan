# Random encounters: enemy level by region (plan)

A plan for the coder, written 2026-11-27 from what the game has today. **Nothing in the game changed with this document.**
The user's request: random encounters get better, and the enemies' level follows where on the world map the fight happens.
The user also pasted a draft from another AI (a base level by distance from the start, landmark pulls, ±1, a tier table, a
landmark table, a SmoothStep blend, a north-to-south ramp in the Tundra, a top-of-the-map threshold, enemy choice by region
and level, a heatmap). This plan keeps what fits the game and drops the draft's made-up coordinates: every landmark below is a
real place from `content/data/locations.json` and a real hex of the world board.

Read `AGENTS.md` first. The rules that bind this work: one code path (Modo teste is the same game with infinite resources,
no `if (test)`), nothing beyond what is asked (the optional parts below wait for the user's yes), and no map art is touched.

## 1. The layout the user wants

| Where | Level (user's words) | Default band in this plan |
|---|---|---|
| Near the start of the game | 1 | 1 – 2 |
| Near the Inn | 3, rising as the map spreads out on every side | 3, then rising |
| Around the cemetery regions | lower | 2 – 4 |
| Around the Tundra | mid | 10 – 15 (north edge 10, south edge 15) |
| Around the Village | high | 15 – 20 |
| South of the Tundra | higher than the Village, lower than the Ruins and the Temple | 21 – 25 |
| Near the Ruins and the Temple | higher | 26 – 35 |
| The top of the map | extremely high | 40 – 50 |

## 2. How the game does it today (checked in the code)

- **Where a fight is rolled.** `Overworld::step` (`engine/world/Overworld.cpp:704-735`): on each hex step, if no other event
  happened and the hex has no place (or the place has `encountersAllowed`, today only Mordavian Woods), a road battle starts
  with 10 % (`kBattleEncounterChance`, line 24), 30 % on alert days. The map is picked from the hex's pool, leaving out maps
  already won (`completed`) or already met (`roadEncountersSeen`): **each road map is fought at most once per campaign.** The
  event is `OverworldEvent{"battle", "", missionId}` (`engine/world/Overworld.h:56-59`).
- **The pools.** The board is `content/data/overworld-half.json` (`kOverworldData`, hex size 2.5 % of the picture, 490
  cells, start hex (1,16), Inn hex (12,16)). Each cell has a terrain `region` and its `encounters`: road (384 cells, 12 maps),
  mountain (77 cells, 10 maps), plains (15 cells, 12 maps), forest (14 cells, 2 maps). `content/maps/random-encounters.json`
  (the Map Editor's R-Encounter override) does not exist, so these pools are what the game plays.
- **Who opens it.** Only `OverworldStage::step` (`apps/sandbox/OverworldStage.h:629-646`) calls `world_.step`, for the
  campaign and for Modo teste's RPG map alike; a battle event goes to `openMission(id)` (line 543) → `campaignMission` /
  `testMission` (`apps/sandbox/CampaignUi.h:200-257`) → the briefing → `main.cpp` prepares the files when stale
  (`main.cpp:1728-1741`, `MapExport.h exportMapTo`) → `MapStage`.
- **Where the enemy level is decided.** At export, not at the roll: `exportBattle` (`engine/world/BattleExport.cpp:1056`)
  takes `enemyLevelFor[index + 1]` from `content/data/battle-rules.json` by the map's mission `index`, plus
  `notoriousLevelBonus` for named enemies (`Spawner::spawn`, line 541). The `level` written on each spawn inside the map files is
  **not read**. Today 28 of the 36 road maps fight at level 4, four at 8 and four at 12, anywhere on the map.
- **How the level becomes strength.** `Spawner::spawn` (`BattleExport.cpp:529-605`): the class's stats row for the level
  (`content/data/battle-rules.json` classes, 30 rows: levels 1-30; `Rules::row` clamps above 30), times the enemy boost
  `1 + floor(level / 5) × 0.1`; the spell pools (`enemyPools`: cultist, brigand, birolho, frost, fantomDice) by level; the
  spell list by level. When the battle loads, `applyRank` (`engine/world/Progression.cpp:120`, `docs/ENEMY_RANKS.md`) gives
  weapon skill, dodge and resistances = rank value × level. Experience per blow grows with the target's level
  (`expForHit`, `engine/world/Spells.cpp:998`). Heroes stop at level 30 (`kMaxLevel`, `Spells.cpp:987`).
- **The battle file is baked.** `build/campaign/battles/<stem>.battle.json` is made once per map and reused until it is stale
  (`missionFilesStale`, `CampaignUi.h:185`). So a level that depends on the hex cannot live in that one file: the same road map
  can be rolled on any of 384 road hexes.
- **Parity checks that must keep passing.** `Cooker check-overworld` replays seeded steps and compares the save after the step,
  the event and **how many random numbers were drawn** (`Overworld.cpp:1174-1197`). `Cooker check-battle-export` compares the
  export with reference files. So: no new `rng()` call and no new save key inside `Overworld::step`, and `exportBattle` must
  answer exactly as today when no level is given.

## 3. The rule

### 3.1 The data: `content/data/encounter-levels.json` (new; the user tweaks numbers here)

Read by `Overworld::load` beside `locations.json` and `undead-encounters.json` (same folder as the board). Positions are in
percent of the world-map picture, the same space as the board cells' `x`, `y` and the pins (y grows southward). A landmark is
named by its place id and stands on **that place's hex** (`col`, `row` in `locations.json`, i.e. the cell the party steps on),
so a place moved in the editor carries its zone with it. `"start"` is the board's `startHex`.

These defaults were checked against the real board (section 4):

```json
{
  "about": "Enemy level of a road battle by where it happens (docs/ENCOUNTER_LEVELS_PLAN.md).",
  "min": 1,
  "max": 50,
  "jitter": 1,
  "base": {"from": "start", "fromLevel": 1, "to": "estalagem", "toLevel": 3, "risePerPercent": 0.4},
  "zones": [
    {"id": "cemiterio",        "shape": "circle", "places": ["cemetery", "hablock"], "radius": 9,  "blend": 12, "level": [2, 4]},
    {"id": "tundra",           "shape": "circle", "places": ["frozen-swamp"],        "radius": 12, "blend": 3,  "level": [10, 15], "ramp": "northSouth"},
    {"id": "abaixo-da-tundra", "shape": "rect", "x0": 28, "x1": 76, "y0": 88, "y1": 101,          "blend": 3,  "level": [21, 25]},
    {"id": "vila",             "shape": "circle", "places": ["village"],             "radius": 10, "blend": 6,  "level": [20, 15]},
    {"id": "ruinas-templo",    "shape": "circle", "places": ["ruins"],               "radius": 10, "blend": 6,  "level": [35, 26]},
    {"id": "topo",             "shape": "rect", "x0": -5, "x1": 105, "y0": -5, "y1": 16,          "blend": 3,  "level": [50, 40]}
  ]
}
```

The real landmarks:

| Zone | Place id (name in `locations.json`) | Its hex | Notes |
|---|---|---|---|
| start | board `startHex` | (1,16) | Far west, by Stone Bridge (`stonebridge`, hex (3,17)). |
| Inn | `estalagem` (Inn) | (12,16) | Map centre, where the roads cross. |
| cemetery regions | `cemetery` (Cemetery) + `hablock` (Hablock, the chapel beside it, `docs/INTERLUDE.md`) | (20,14), (20,13) | East. The Cripta dos Ecos (`crypt-of-whispers`) has no pin. |
| Tundra | `frozen-swamp` (Frozen Swamp: its floors are `frozen-tundra-crossing` and the frozen swamp maps) | (12,20) | The frozen plateau south of the Inn. |
| Village | `village` (Village) | (5,7) | North-west. |
| Ruins and Temple | `ruins` (Ruins: missions `muralha`, `fortaleza`, `templo`, `cripta`) | (18,8) | North-east. |
| top of the map | rows −1..4 (y up to 16 %) | | The mountains and the castle (`vertente`, Fortified Temple Complex, hex (12,4)). |

### 3.2 The formula (one function, no branches)

```
smoothstep(e0, e1, v) = t²(3 − 2t), t = clamp((v − e0) / (e1 − e0), 0, 1)

base(p)  = fromLevel + (toLevel − fromLevel)·t + risePerPercent·d
           (d, t) = distance from p to the segment start→Inn, and where along it p falls (0..1)
           → 1 at the start, 3 at the Inn, rising in every direction away from that road.

L = base(p); for each zone, in file order:  L ← L + (zoneLevel − L)·w
  circle: c = average of its places' hexes, d = |p − c|
          w = 1 − smoothstep(radius, radius + blend, d)        (1 inside, fades to 0 over `blend`)
          zoneLevel = lerp(level[0], level[1], s)
            s = min(1, d / radius)                                 ("centerOut", default: level[0] at the centre)
            s = clamp((p.y − (c.y − radius)) / (2·radius), 0, 1)   ("northSouth": level[0] at the north edge)
  rect:   d = distance from p to the rectangle (0 inside)
          w = 1 − smoothstep(0, blend, d)
          zoneLevel = lerp(level[0], level[1], clamp((p.y − y0) / (y1 − y0), 0, 1))   (north → south)

levelAt(p) = clamp(round(L), min, max)
roll       = clamp(levelAt(p) + uniform integer in [−jitter, +jitter], min, max)   (one roll per fight)
```

The zone order matters: a later zone wins where two overlap (the top band is last, so the castle is always "top").

## 4. What these numbers give (checked on the real board, all 490 hexes)

Per place (the level on the place's own hex, before the ±1):

| Place | Level | | Place | Level |
|---|---|---|---|---|
| Start hex | 1 | | Mosteiro das Cinzas | 16 |
| Stone Bridge | 3 | | LightHouse | 16 |
| Wisp Forest | 2 | | Village | 20 |
| Inn | 3 | | The Verdant Refuge | 18 |
| Watchtower | 6 | | Frozen Swamp (Tundra) | 12 |
| Farm | 9 | | South of the Tundra (rows 24-27) | 22 – 25 |
| Misty Cave | 10 | | Ruins | 35 (26 at the edge) |
| Ashen Forest Crossing | 7 | | Fortified Temple Complex | 40 |
| Cemetery / Hablock | 2 | | Top rows | 40 – 49 |
| Mordavian Woods | 13 | | The Sunken Ruins | 10 |

The whole board (row, then each column 1..23; `.` = no cell):

```
 -1    49   .  49  49  49   .   .  49  49   .  49  49  49   .   .   .   .   .  49  49   .   .   .
  0   .  48  48  48  48  48  48  48  48  48  48  48  48  48  48   .   .   .  48  48  48   .   .
  1     .  46  46  46   .  46   .  46   .  46  46  46   .  46   .   .  46   .  46  46   .   .   .
  2   .   .   .   .   .   .   .   .   .   .   .   .   .   .   .  44  44  44   .   .   .   .  44
  3     .   .  42   .  42  42  42   .  42  42  42   .  42  42  42  42  42  42  42   .   .   .   .
  4   .   .   .  40  40  40  40  40  40  40  40  40  40  40  40  40  40  40  40  40   .   .   .
  5     .   .  16  16  17  16  16  19  19  20  20  20  20  20  21  24  26  26  25  25   .   .   .
  6   .  16  15  16  18  18  16  15  17  18  18  18  18  18  19  25  27  28  27  26  25   .   .
  7    15  15  16  18  20  18  16  15  16  16  16  17  17  17  25  28  31  31  28  26  24   .   .
  8   .  13  15  16  18  18  16  15  14  15  15  15  15  15  21  27  31  35  31  27  24  24   .
  9     .  12  15  16  16  16  15  13  13  13  13  14  14  14  24  28  31  31  28  25  19  23   .
 10   .   .  10  13  14  14  13  11  11  12  12  12  12  13  14  24  27  28  27  23  11  14   .
 11     9   9   9   9  10  10  10  10  10  10  10  11  11  12  13  19  24  23  15   4   5  10   .
 12   7   7   7   8   8   8   8   8   8   9   9   9   9  10  11  12   9   7   4   3   3   4   9
 13     6   6   6   6   6   6   7   7   7   7   7   8   8   9  11   9   6   4   3   2   3   4   .
 14   .   4   4   5   5   5   5   5   5   6   6   6   6   8   9  10   7   4   3   2   3   .   .
 15     3   3   3   3   3   4   4   4   4   4   4   5   6   8   9   9   6   4   3   3   .   .   .
 16   1   1   1   2   2   2   2   2   2   3   3   3   5   6   8  10  10   7   5   4   4   .   .
 17     .   3   3   3   .   4   4   4   4   9  10  10   9   8   9  11  11   9   8   8  10   .   .
 18   .   .   .   .   .   .   5   5   5  11  11  11  11  11   9  11  12  13  13  14  15  19   .
 19     .   .   6   .   .   .   7   7  12  12  12  12  12  12  11  12  14  15  17  18   .   .   .
 20   .   .   .   8   .   .   .   8  11  12  12  12  12  12  12  12  14  15  17  18   .   .   .
 21     .   .   9   9   .   .  10  10  13  13  13  13  13  13  13  14  15  17  18  20   .   .   .
 22   .  10  10  11  11  11  11  11  11  14  14  14  14  14  13  14  15  17  18  20  21   .   .
 23     .  12  12  12  12  16  16  16  16  17  17  17  17  17  17  18  19  18  20  21   .   .   .
 24   .   .  13  14  14  16  22  22  22  22  22  22  22  22  22  22  22  20  20  21  23   .   .
 25     .   .  15  15   .  23  23  23  23  23  23  23  23  23  23  23   .  21  22  23   .   .   .
 26   .   .  16   .   .   .  24  24  24  24  24  24  24  24  24   .   .   .   .   .   .   .   .
 27     .   .   .   .   .   .   .  25   .   .   .  25   .   .   .   .   .   .   .   .   .   .   .
```

Every line of section 1 holds: start 1, Inn 3 and rising on every side, cemetery 2-4, Tundra 11-14, Village 15-20, south of
the Tundra 22-25 (above the Village, below the Ruins), Ruins 26-35, top 40-49. The Sunken Ruins (bottom-left) stay outside
the "south of the Tundra" box (x 28-76 %) and follow the base rise (10-16); widen `x0` to take them in.

## 5. Enemies: which ones and how strong

- **How strong: the region's level through the same spawn as today.** No second stat formula: the rolled level goes into
  `exportBattle` and every enemy and neutral of the map spawns at it (plus its `notoriousLevelBonus`), so stats, boost, spell
  pools, spell list, rank skills and the experience they give all follow from the code that exists.
- **Above level 30 (the user decides, step 3).** The class tables stop at 30 and heroes stop at 30. Two ways, both one place
  in `Spawner::spawn`:
  - (a) today's rule as it is: the stats row stays at level 30 and only the boost keeps growing. A zombie at 30 / 40 / 50 has
    HP 246 / 277 / 308 (ATK 107 / 121 / 134).
  - (b) the class keeps its own growth past 30: row(L) = row(30) + (L − 30) × (row(30) − row(25)) / 5, then the boost. Zombie at
    30 / 40 / 50: HP 246 / 349 / 468 (ATK 107 / 157 / 214). The tables in `battle-rules.json` are not touched (they are
    exported from Ember by `tools/scripts/data/export_battle_rules.ts` and would lose added rows).
  Recommendation: (b), since the top must be "extremely high"; (a) changes nothing in the spawn.
- **Which maps (optional, only with the user's yes).** Today the pool is the terrain's (road / mountain / plains / forest), the
  same on the whole map. The draft's "enemy choice by region" would be a zone field, e.g. `"prefer": ["undead"]` for the
  cemetery zone (the undead maps are already listed in `content/data/undead-encounters.json`) or `"encounters": [ids]` added
  to a zone's hexes. It changes which fights appear, so it is not part of the steps below.

## 6. The steps, in order

1. **Data.** Add `content/data/encounter-levels.json` with the defaults of 3.1.
2. **Engine: the rule.** New `engine/world/EncounterLevels.h/.cpp` (add the .cpp to `engine/CMakeLists.txt` beside
   `world/Overworld.cpp`): `load(path, places, board)` resolving every place id to its hex's x, y (and `"start"` to
   `startHex`), `int levelAt(double x, double y) const` (3.2, no random numbers), `int roll(int level, Mulberry32& rng) const`
   (the ±jitter). `Overworld` reads it in `load` (after the places, like `undead-encounters.json`; no file = every hex at the
   map's own level, so nothing changes until the file exists) and exposes `const EncounterLevels& encounterLevels() const` and
   `int encounterLevelAt(OverworldHex) const` (the cell's x, y). `Overworld::step` is **not** changed.
3. **Engine: the level into the battle.** `exportBattle(mapFile, error, playerLevel, int enemyLevel = 0)`
   (`BattleExport.h:42`, `BattleExport.cpp:991`): at line 1056, `enemyLevel > 0 ? enemyLevel : r.row(enemyLevelFor, index + 1)`.
   Everything else as today. Add the choice of section 5 (a or b) for levels above the table in `Spawner::spawn` line 542.
4. **Game: the mission carries its level.** `MissionEntry` (`CampaignUi.h:75`) gains `int enemyLevel = 0`. A helper
   `void atEnemyLevel(MissionEntry& e, const CampaignPaths& paths, int level)` sets `e.enemyLevel`, points `e.battle` at
   `paths.campaign / "battles" / "<stem>-lvNN.battle.json"` (the map and scene files stay shared) and recomputes
   `e.prepare = missionFilesStale(e, e.source)`. One file per map and level, made on first use like any mission file.
5. **Game: the export takes it.** `MapExportTarget` (`MapExport.h:31`) gains `int enemyLevel = 0`, passed by `exportMapTo` to
   `exportBattle` (line 78). A new `exportMission(const MissionEntry&, const CampaignPaths&, enginePublic, log)` builds the
   target from the entry's own `map` / `scene` / `battle` and `enemyLevel`; `main.cpp:1739` (and the `--title-screen mission:`
   path at `main.cpp:963`) call it instead of `exportMap(entry.source, entry.id, ...)`.
6. **Game: the roll.** `OverworldStage::step` (`OverworldStage.h:641`): when the event is a battle, `const int level =
   world_.encounterLevels().roll(world_.encounterLevelAt({col, row}), rng)` with the stage's own `rng`, after `world_.step`
   returned (so the parity check's count is untouched); write `save_["roadBattle"] = {"missionId": id, "level": level}`, then
   `openMission`. In `openMission` (line 575) and `resumeSavedFight` (line 537): when `save_["roadBattle"].missionId == id`,
   `atEnemyLevel(*e, paths_, level)`. A lost fight comes back from its briefing (`main.cpp:1472`) at the same level.
7. **Game: forget it after the win.** In `foldFight` (`main.cpp` around line 1460, the victory branch) remove
   `save["roadBattle"]` when its `missionId` is the mission won. Campaign and Modo teste go through the same lines: no test branch
   anywhere.
8. **The level map picture (the user chooses: section 8, question 4).** Either way it calls `EncounterLevels::levelAt`, so the
   picture can never disagree with the game:
   - (A) **in the game**: a "Níveis" switch on the world map (`OverworldStage::drawMap`) for every player, in every mode,
     drawing each hex's level over the map;
   - (B) **outside the game**: `Cooker encounter-levels <out.png>` (beside `check-overworld` in `apps/cooker/main.cpp`), drawing
     the coloured hexes and numbers over `content/worldmap/world-map-v05.jpg` (stb_image_write is already in the engine).
   Recommendation: (B); the game screen stays as it is.
9. **Build and checks** (section 7), then commit.

## 7. How the coder checks it

- `Cooker check-overworld` and `Cooker check-battle-export` pass exactly as before (no level given = today's answers).
- A `Cooker encounter-levels` text run (also needed for B) prints each place's level; it must match section 4 (start 1, Inn 3,
  Cemetery 2, Tundra 12, Village 20, Ruins 35, Fortified Temple Complex 40).
- Export one road map at two levels with `Cooker export-battle` once the command takes `--enemy-level N` (an argument of the
  same function): the enemies' `level`, `hp`, `atk` follow the level; the map with no `--enemy-level` is byte-for-byte today's.
- In the game the user can check: walk from Stone Bridge toward the Inn until a road battle starts, open an enemy's status
  sheet (level beside "Classe"); then the same near the Ruins. This is for the user to see; the agent does not run the game.

## 8. Open questions for the user (defaults used above)

1. **"The Temple"**: default = the `templo` mission inside the Ruins (Ruins 26-35); the castle at the top (Fortified Temple
   Complex) counts as "the top of the map" (40-50). If the castle is the Temple of the request, it moves to 26-35 and the top
   band starts above it.
2. **Hablock** (the chapel beside the cemetery) counts as a cemetery region: default yes.
3. **Above level 30**: (a) or (b) of section 5.
4. **The level map**: (A) in the game or (B) a picture made outside it.
5. **Which maps by region** (section 5, last point): not done unless asked.

## 9. Not touched by this plan

The map art, every ground and mask (the Bosque Morto lock included), the pins and hexes, `battle-rules.json`, the map files'
own spawns, the 10 % / 30 % battle chance, the "each road map once" rule, the road texts, the sprites and `build/video-cut/`.

Noted while reading (not changed): `Overworld::step`, `canStep` and others already take a `test` flag that changes rules
(`Overworld.cpp:613-618`, `ages`); that is older code against the one-path rule and is not extended here.
