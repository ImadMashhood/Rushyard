# Running reference data

The data used in this project was obtained from mocap.cs.cmu.edu. The database was created with funding from NSF EIA-0196217.

Sources are the [CMU Graphics Lab](https://mocap.cs.cmu.edu/) running trials 127_08 and 143_01 from the [Bruce Hahne BVH conversion mirror](https://github.com/una-dinosauria/cmu-mocap). Do not sell the raw or converted data directly. Only normalized stride features enter the offline training reward. No BVH data is included in the game.

Run Training/cmu_stride.py to regenerate strides.npz from the two local BVHs. It discards the T pose, computes 3D joint paths from local rotations and estimates phase from the right ankle. Speed is estimated from displacement using CMU scale, not a timed race measurement. Neither clip documents a maximal sprint. Above the faster recording the reward uses the faster reference without inventing additional captures.
