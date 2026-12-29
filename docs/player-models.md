# Rushyard player models

## AFD South uniforms

[Browse all 40 players](south-uniforms.html) · [Editable team emblems](../art/identity/) · [Blender and FBX sources](../art/pro/south/)

Each club has four fitted body meshes. The pocket build is for quarterbacks, speed for receivers and cover players, burst for running backs and linebackers and power for the line. The original roster index selects the physique, face proportions and skin tone. Switching a player's assignment or borrowing a guest keeps that build and applies the current team's uniform. The league uses shared face shapes under visors, with no separate facial animation system.

The [new field equipment](../tools/field_gear.py) adds a vented jaw cup with two strap anchors per side, fabric side inserts, belt webbing, guards, a quarterback play card and a tucked towel. Compression sleeves follow the underlying elbow skinning. The contoured knee and thigh padding uses the weights of the trousers directly underneath. The [field review](field-review.html#kits) shows the rebuilt models in Unreal.

The 16 meshes share the 55-bone Pro skeleton from `SK_AthletePro`. It includes the base, trunk, clavicles, forearm roll, wrists, three links per digit, and toes. Helmet, central shirt panel, wrist and cleat coordinates stay in the original bind space. These are visual changes. Existing contact shapes, player ratings and animations are unchanged.

| Club | Original uniform | Design reference |
|---|---|---|
| Houston | Crimson jersey, plum helmet, amber shoulder sweeps and star-brimmed hat | [Houston shoulder striping](https://www.houstontexans.com/news/all-of-our-new-fan-inspired-uniforms-have-now-been-worn-on-field) |
| Indianapolis | Indigo with pale racing bars, frost helmet and speedway monogram | [Indianapolis shoulder bars](https://www.colts.com/team/indiana-nights/) |
| Jacksonville | Jade shell, brass cage, spotted shoulders and silver-haired cougar | [Jacksonville helmet and spots](https://www.jaguars.com/news/nike-the-nfl-and-jacksonville-jaguars-reveal-the-team-s-2026-rivalries-uniform) |
| Tennessee | Pale sky jersey, ink shoulder panels, coral striping and ivory shell | [Tennessee 2026 uniform](https://www.tennesseetitans.com/news/titans-unveil-new-uniforms-logo-to-represent-the-next-chapter-of-franchise-history) |

Road uniforms use light jerseys with dark numbers unless the home shirt is already light. The kickoff screen renders the actual dressed models. In lineup editing, change the highlighted player to inspect another build. The club designs are original to this project.

## Asset credits

| Part | Source | Adaptation |
|---|---|---|
| Body, targets and weighting | [MakeHuman MPFB assets](https://github.com/makehumancommunity/mpfb2/tree/30c159e4632ce72a6c0c6ec9650987cf432608cc/src/mpfb/data) under [CC0](https://github.com/makehumancommunity/mpfb2/blob/master/LICENSE.md) | Combined adult build targets, removed covered faces, rebound arms, simplified weights, shaped the lower uniform and gloves. |
| Skin | Mindfront, [MakeHuman Skins 02](https://static.makehumancommunity.org/assets/assetpacks/skins02.html), CC0 | Diffuse and normal maps for the visible head, neck and arms. |
| Football helmet | [Football helmet by Poly by Google](https://poly.pizza/m/8Htf9hrbXkE), [CC BY 3.0](https://creativecommons.org/licenses/by/3.0/) | Scaled and repositioned, removed inner pieces, assigned team colors and materials, added a chin guard and visor, bound to a separate helmet bone. |
| Shoes | [Mint football cleats](https://mint.gg/free-3d-models/football-cleats), CC0 | Fitted to both feet, split sole and upper, rebound to ankle joints. |
| Textile | [Poly Haven Denim Fabric 03](https://polyhaven.com/a/denim_fabric_03), CC0 | Tiled microstructure from the normal map on the fabric, without its blue dye. |
| Lighting | [Poly Haven Stadium 01](https://polyhaven.com/a/stadium_01), CC0 | Stadium light and reflections from an HDR environment. |
| Shirt and marks | Rushyard jersey, tape, guards, belt and piping. [Anton](https://fonts.google.com/specimen/Anton) under the SIL Open Font License | Generated curved city and family names. Original athletic numbers are drawn by tools/kit_numbers.py. |

## Build and review

The current meshes and letter surfaces are already exported. To rebuild them from source, run the following from the project root. The South builder refreshes all sixteen editable Blender files, FBXs, uniform printing, helmet materials and Unreal skeletal assets. Keep separate copies of manual changes to generated assets.

```bash
python3.11 -m venv /tmp/rushyard-model
/tmp/rushyard-model/bin/python -m pip install -r tools/athlete-requirements.txt
PLAYER_PYTHON=/tmp/rushyard-model/bin/python tools/build-south.sh
/tmp/rushyard-model/bin/python tools/check_physiques.py
bash tools/ue-build.sh
bash tools/package-linux.sh
```

To refresh imports from existing FBXs, use `tools/build-south.sh --import-only`. Set `LETTER_PYTHON` to run the typography step in a separate environment with Shapely and FontTools. If changing SVG designs, first run `python3 art/identity/render.py` in the environment described in [the identity notes](../art/identity/README.md). The older `tools/rebuild-player.sh` regenerates the base rig and shared materials.

For visual checks, launch `"./Play Rushyard.sh" -YardKitCheck -ResX=1920 -ResY=1080 -RenderOffscreen -unattended -nosound` to capture the four matchups and all players front and back. Run `python3 tools/south-review.py Builds/OneHit/Linux/Rushyard/Saved/Screenshots/Linux` with FFmpeg installed to update the portable viewer. Standard gameplay does not run the capture.

## Other candidates

These alternatives are based on the sellers' descriptions. No marketplace products were purchased or imported.

- [American Football Player – Rigged Animated Game Ready](https://www.fab.com/listings/f3deb085-5462-4cb1-a299-a7d47df4e9c1) is the best candidate for football-specific movement. Its listing describes an A-pose, 54 bones, a ball joint, 4K maps and eight clips including throwing, catching and tackling. Confirm the rig hierarchy, raw gameplay mesh and redistribution terms before committing. The seller mentions subdivision on the promotional renders.
- [American Football player sport](https://www.fab.com/listings/f7cc4cec-34c4-4f9d-a233-d38240f36985) lists 20 in-place clips and an Epic UE4 skeleton with IK bones. It requires a retargeting pass. The listing does not confirm Linux support.
- Two free [Mint](https://mint.gg/free-3d-models/american-football-player) [players](https://mint.gg/free-3d-models/american-football-player-running) were opened in Blender. Both have fixed poses with fused gear. They were excluded from gameplay.

## Capture option

[Epic RealityScan Mobile](https://dev.epicgames.com/documentation/realityscan-mobile/realityscan-step-by-step-guide) reconstructs geometry from overlapping views. For a custom kit, photograph physical gear mounted on a stationary torso form from several heights with the sides and underside visible. Remove identifying marks, retopologize the scan, bake texture detail onto the game mesh and transfer skin weights. Check the fit in sprint, overhead catch and deep crouch poses. The current screenshots do not contain a scan sequence.

[Mesh to MetaHuman](https://dev.epicgames.com/documentation/metahuman/from-mesh) is useful for a separate head and face workflow. The South players currently use sculpted variants of the same base face.
