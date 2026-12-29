# AFD South emblems

These four original vector marks use the fictional clubs’ existing motifs and the new uniform palettes. Houston wears a star on the brim of a charro hat. Indianapolis pairs a speedway monogram with a racing blood cell. Jacksonville keeps the silver hair, gold hoop and cat-eye shades. Tennessee uses a red star on a powder-blue revolver.

The SVGs are the editable masters. Every shape is a path. The emblems use no fonts, linked images or external graphics. Run `python3 art/identity/render.py` to regenerate the PNGs with PyGObject, pycairo and librsvg. The preview labels use a system font.

| Output | Use |
| --- | --- |
| `houston.png`, `indianapolis.png`, `jacksonville.png`, `tennessee.png` | Individual transparent 1536 × 1536 marks |
| `crests.png` | Transparent 2508 × 2508 atlas with the original layout |
| `cougars.png` | Separate transparent 2508 × 2508 Jacksonville portrait |
| `preview.png` | Design and color reference |

To refresh the shipped marks, copy both atlas files into `Unreal/Rushyard/Content/Data`, reimport through `tools/helmet_import.py`, and recook the content. The helmet UVs and HUD rectangles use the same normalized coordinates as the previous sheets. The original 1254-unit design grid is rendered at twice the resolution. Keep the coordinate divisor in the HUD and shell generator at 1254.
