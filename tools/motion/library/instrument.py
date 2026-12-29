"""Install capture in a disposable editor project only."""

from pathlib import Path
import sys

root = Path(sys.argv[1]).resolve()
if (root / "Rushyard.uproject").exists() and not root.is_relative_to(
    Path(__file__).resolve().parents[3]
):
    file = root / "Source/Rushyard/MotionLab.cpp"
    s = file.read_text()
    assert "Takes::FTake" not in s and s.count("LabPose(TickIndex);") == 1
    hook = Path(__file__).with_name("Takes.inl").read_text()
    s = s.replace("void AYardHUD::LabTick", hook + "\nvoid AYardHUD::LabTick")
    s = s.replace(
        "            for (int TickIndex=0;TickIndex<FramesPerDrill-1;++TickIndex)",
        """        {
            Takes::FTake Take;
            for (int TickIndex=0;TickIndex<FramesPerDrill;++TickIndex)""",
    )
    s = s.replace(
        "                LabPose(TickIndex);\n            }",
        """                LabPose(TickIndex);
                Take.Sample(TickIndex, LabPlayer, Bodies, BallMesh);
            }
            Take.Write(LabDrill, LabPlayer, CastChecked<USkeletalMesh>(Bodies[LabPlayer]->GetSkinnedAsset()));
        }""",
    )
    file.write_text(s)
else:
    raise SystemExit("Use a temporary copy of Rushyard outside the source tree.")
