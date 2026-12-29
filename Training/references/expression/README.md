# Football gestures

Each NPZ stores one continuously tracked player from public-domain DVIDS football footage. The filenames are short take identifiers. See [the source map](../../../art/MotionLab/Expressions.json) for the exact source URL, inclusive frame numbers, alternate takes and digest used by each performance. Running also uses the [carrier take](../field/README.md).

The [tracker](../../../tools/motion/expression_track.py) reads silent movies named by DVIDS number, e.g. `947000.mp4`. The manually traced actor crops use the 240×135 scouting grid. It decodes every source frame in each retained window at 1024×576 and stores the fitted 3D body and the original 77 two-dimensional detections from [GEM-X](https://github.com/NVlabs/GEM-X). The depth and hidden joints are estimates. The stationary performances can borrow a separate step when a camera crops out the legs. Local contact, game cues, ball choreography, retiming and participant spacing happen after tracking.

Source credits and rebuild instructions appear in [Captured movement](../../../docs/expression-capture.md). The appearance of U.S. Department of Defense visual information does not imply or constitute DoD endorsement.
