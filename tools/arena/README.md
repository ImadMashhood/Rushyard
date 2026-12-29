# Foundry Park

[Inspect the new concourse, crowd, uniforms and turf in Unreal](../../docs/field-review.html)

The sideline middle decks open onto two restaurant terraces under the suites. The counters, soffits, service lights, exit aisles and rails come from [FoundryMarket.inl](../../Unreal/Rushyard/Source/Rushyard/FoundryMarket.inl). The four shop signs and menus share a single texture. Spectators use independently timed movement with different sleeve, hand and scarf positions. Food stands and crowd members are scenery.

Run `FOUNDRY_MARKET_ONLY=1 python3 tools/arena/surfaces.py` followed by `FOUNDRY_MARKET_ONLY=1 bash tools/arena/import.sh` to regenerate the shop artwork and crowd material. [Turf and paint checks](../../docs/turf-and-performance.md) cover the wet field.

[View the sunset](../../docs/screenshots/Foundry/Dusk/Bowl.png) · [See the team under the lights](../../docs/screenshots/Foundry/Dusk/Quarterback.png)

[Watch the stadium tour](../../docs/screenshots/Foundry/Grandstand/Foundry-Park.mp4) · [View the bowl](../../docs/screenshots/Foundry/Grandstand/Bowl.png) · [View the huddle from field level](../../docs/screenshots/Foundry/Grandstand/Quarterback.png)

The Rushyard game mode assembles the stadium at runtime using [Stadium.cpp](../../Unreal/Rushyard/Source/Rushyard/Stadium.cpp). Team selection, 7v7, throwing practice and one-on-one practice all use this stadium. The separate Breakaway practice project has its own venue.

## Sunset lighting

The dome uses [Industrial Sunset (Pure Sky)](https://polyhaven.com/a/industrial_sunset_puresky) from Poly Haven under [CC0](https://polyhaven.com/license). The generator verifies the 8K HDR source, then packs its sky hemisphere into Dusk.png. The packaged game reads the cooked texture offline. For a sky-only source rebuild, run `FOUNDRY_SKY_ONLY=1 python3 tools/arena/surfaces.py` with ImageMagick 7 and curl available, then import and package as usual. The low sun, cool stadium fill and shaded canopy edges are shared by every Foundry mode.

## Field coordinates

The [NFL field dimensions](https://operations.nfl.com/media/gsaaatbb/2023-rulebook.pdf#page=8) give seven players on each side the same space as an eleven-player team. The field is 100 × 53⅓ yards plus two 10-yard end zones. The helmeted athlete mesh stands 1.94 m tall in its reference pose. Five yards span about 2.36 player heights.

The simulation uses metres and the renderer uses centimetres. One yard spans 91.44 Unreal units. Goal lines are at X = 0 and 9144, with end lines 914.4 units beyond them. Sidelines run along Y = ±2438.4. Boards start 850 units past each sideline and 720 beyond each end line. Yard marks, goalposts, hash marks, the chain crew and the scoreboard follow these dimensions. The gameplay boundary remains the sideline. A wall vault can cross the apron and return in bounds.

Keep Drive.h and tools/arena/surfaces.py in sync when changing the field. Run tools/field-size-test.cpp to check both directions, series and scoring. Set FOUNDRY_PITCH_ONLY=1 for both generation and import to change the turf alone.

## Grandstand revision

[Compare the same quarterback view before and after the rebuild](../../docs/screenshots/Foundry/Grandstand/Comparison.jpg). The older tour is still available in [Regulation](../../docs/screenshots/Foundry/Regulation/).

Each straight and corner section carries three tiers of seating, two ribbons, a club concourse and a cantilevered roof. The roof shares its edge positions with its neighbors and uses world coordinates for the curved opening. Keep the roof out of the directional shadow pass so that field lighting remains consistent with the players. The floodlight trays use emissive panels. Field equipment and sideline staff cast shadows. The stands use batched spectator geometry with motion applied in the vertex shader. Sideline staff are stationary scenery.

The scoreboards, end zones and sideline ribbons follow team selection. Board and end-zone badges come from the four original PNGs in `art/identity`. The score, down, chain markers and touchdown message update independently of the stadium geometry. All new scenery is non-colliding. The grounded camera views in the new tour include the same snap perspective as the older tour. The overhead view now travels beneath the roof.

## Rebuild

The checked-in materials live in `Content/Yard/Foundry`. A normal C++ build can use them directly. To regenerate the graphics from scratch, run the following in the repository root with Python, NumPy, SciPy, Pillow and Unreal Engine 5.9 available.

```bash
python3 tools/arena/surfaces.py
python3 tools/arena/wear.py
bash tools/arena/import.sh
bash tools/ue-build.sh
```

The texture generator writes to `art/Arena` and uses the bundled Anton and Barlow fonts. Import replaces only Foundry's assets. The editor compiles the materials on first render. Use `bash tools/arena/capture.sh` for the 1080p stills and 30 fps tour. It requires FFmpeg. Run `bash tools/package-linux.sh` to refresh the desktop build after changes.
