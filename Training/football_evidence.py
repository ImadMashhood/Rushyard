"""Small search terms from measurable football events, independent of pass gates."""

import json
from functools import lru_cache
from pathlib import Path

import numpy as np

DATA = Path(__file__).parent / "references/skills/football.json"


def ball_height(shoulders, hips, ball):
    axis = shoulders - hips
    return ((ball - hips) * axis).sum(-1) / np.maximum((axis * axis).sum(-1), 1e-6)


@lru_cache(maxsize=1)
def calibration():
    """Only use explicit ball marks and annotated shuttle plant intervals."""
    clips = json.loads(DATA.read_text())["clips"]
    heights, plants = [], []
    for clip in clips:
        if clip["source"] == "combine" and clip["gen"] == 6:
            start, end = clip["event"]
            plants.append((end - start) / clip["fps"])
        if clip["source"] != "629070" or clip["name"] != "Sideline carry":
            continue
        for frame in clip["frames"]:
            if not frame.get("ball"):
                continue
            p = np.array(frame["poses"][0])[[5, 6, 11, 12]]
            if p[:, 2].min() < 0.55:
                continue
            shoulders, hips = p[:2, :2].mean(0), p[2:, :2].mean(0)
            if np.linalg.norm(shoulders - hips) > 10:
                heights.append(ball_height(shoulders, hips, np.array(frame["ball"])))
    if len(heights) < 6 or len(plants) < 4:
        raise ValueError("Insufficient football measurements")
    return np.quantile(heights, [0.1, 0.9]), np.quantile(plants, [0.1, 0.9])


def band(x, limits, tolerance):
    return np.exp(-np.abs(x - np.clip(x, *limits)) / tolerance)


def plant_quality(support, tick, upright):
    """Sample ground contacts at 30 Hz. Use the nearest stance to the turn."""
    scores = np.zeros(support.shape[1])
    for i in range(len(scores)):
        events = []
        for foot in support[:, i].T:
            edges = np.flatnonzero(np.diff(np.r_[False, foot, False]))
            for a, b in edges.reshape(-1, 2):
                if a > 0 and b < len(foot) and upright[b, i]:
                    events.append((abs((a + b) / 2 - tick), b - a))
        if events:
            delta, duration = min(events)
            if delta <= 8:
                scores[i] = band(duration / 30, calibration()[1], 0.10) * np.exp(
                    -delta / 10
                )
    return scores


def carry_quality(arena, pos, upright):
    t, i = np.indices(arena.owners.shape)
    who = arena.owners
    player = pos[t, i, np.maximum(who, 0)]
    heights = ball_height(
        player[:, :, [22, 32]].mean(2), player[:, :, [39, 47]].mean(2), arena.balls
    )
    axis = player[:, :, 9] - player[:, :, 0]
    rel = arena.balls - player[:, :, 0]
    along = (axis * rel).sum(-1) / np.maximum((axis * axis).sum(-1), 1e-6)
    distance = np.linalg.norm(rel - axis * along.clip(0, 1)[..., None], axis=-1)
    held = (who >= 0) & upright & (player[:, :, 0, 2] > 0.6)
    # Ball height is camera-sensitive. Give a broad tolerance and check lateral
    # security separately in metres in the simulation.
    tuck = held * band(distance, [0, 0.32], 0.16)
    if arena.name in ("Carry", "Protect"):
        tuck *= band(heights, calibration()[0], 0.25)
    if arena.name in ("Switch hands", "Handoff"):
        receiver = int(arena.name == "Handoff")
        gap = np.maximum(
            np.linalg.norm(pos[:-1, :, 0, 26] - arena.balls, axis=2),
            np.linalg.norm(pos[:-1, :, receiver, 36] - arena.balls, axis=2),
        )
        exchange = held & (t > 45) & (t < 120) & (who == 0)
        mesh = np.where(exchange, band(gap, [0, 0.20], 0.12), 0).max(0)
        return 0.35 * mesh + 0.65 * tuck[-30:].mean(0) * arena.event * (
            who[-1] == receiver
        ) * (~arena.drop)
    return tuck[45:100].mean(0) if arena.name == "Protect" else tuck[20:].mean(0)


def body_hit(name, pairs):
    """Each pair contains one body from each actor, in either order."""
    attacker = int(name not in ("Grip", "Pull", "Push", "Stiff arm"))
    rows = np.arange(len(pairs))
    source = np.argmax((pairs - 1) // 53 == attacker, axis=1)
    target = (pairs[rows, 1 - source] - 1) % 53
    torso = (target <= 12) | np.isin(target, [39, 47])
    if name == "Stiff arm":
        arm = (pairs[rows, source] - 1) % 53
        return (torso & np.isin(arm, [23, 26, 33, 36])).any()
    if name == "Low tackle":
        return (target >= 37).any()
    if name in ("High tackle", "Push", "Pull", "Grip", "Wrap"):
        return torso.any()
    return (torso | (target >= 37)).any()


def contact_quality(arena, pos):
    """Only real body collisions open the window. Do not pay for duration or power."""
    hit = arena.body_contact
    start = hit.argmax(0)
    window = np.arange(len(hit))[:, None] - start
    near = hit & (window >= 0) & (window < 12)
    grabber = 0 if arena.name in ("Grip", "Pull", "Push", "Stiff arm") else 1
    other = 1 - grabber
    p = pos[:-1]
    target = p[:, :, other]
    low = arena.name == "Low tackle"
    # Measure distance from both wrists to the torso segment or the nearer thigh.
    hands = p[:, :, grabber, [26, 36], :]
    gap = np.full(hands.shape[:-1], np.inf)
    for a, b in [(39, 40), (47, 48)] if low else [(0, 9)]:
        base = target[:, :, a, None, :]
        axis = target[:, :, b, None, :] - base
        rel = hands - base
        u = (rel * axis).sum(-1) / np.maximum((axis * axis).sum(-1), 1e-6)
        gap = np.minimum(
            gap, np.linalg.norm(rel - axis * u.clip(0, 1)[..., None], axis=-1)
        )
    close = band(gap, [0, 0.30], 0.18)
    reach = (
        close.mean(2)
        if arena.name in ("Wrap", "High tackle", "Low tackle", "Grip", "Pull")
        else close.max(2)
    )
    support = arena.ground.any(2)
    active = p[:, :, arena.control, 0, 2] > 0.6
    if arena.name == "Stiff arm":
        # Credit extension only on real forearm/hand-to-torso contact while balanced.
        extension = np.linalg.norm(hands - p[:, :, 0, [22, 32], :], axis=-1)
        extended = np.clip((extension - 0.32) / 0.18, 0, 1)
        technique = (close * extended).max(2) * active * (0.5 + 0.5 * support)
        technique *= (~arena.down) & (~arena.drop) & arena.event
    elif arena.name in ("Dive", "Low tackle"):
        technique = reach
    elif arena.name in (
        "Escape",
        "Break tackle",
        "Resist",
        "Contest",
        "Fight for yards",
        "Run through contact",
    ):
        # A carrier should recover, never seek a tighter defender grip.
        k = np.minimum(start + 12, len(hit) - 1)
        lane = np.arange(len(k))
        recover = (p[k, lane, 0, 0, 2] > 0.6) & ~arena.down
        return hit.any(0) * recover * (0.5 + 0.5 * (near & support).any(0))
    else:
        technique = reach * (0.75 + 0.25 * support) * active
    if arena.name in ("Grip", "Pull", "Wrap"):
        # A single accidental brush cannot earn the same value as a maintained hold.
        return np.clip((near * technique * arena.gripping).sum(0) / 4, 0, 1)
    return (near * technique).max(0)


def shape(arena, pos, scores):
    """No matching on uncalibrated drills. Weight is deliberately small."""
    name = arena.name
    upright = np.logical_and.accumulate(pos[:-1, :, arena.control, 0, 2] > 0.6, axis=0)
    if name in ("Cut", "Juke"):
        turns = [52] if name == "Cut" else [40, 63]
        val = np.mean([plant_quality(arena.ground, t, upright) for t in turns], axis=0)
        label = "Plant timing"
        weight = 0.05
    elif arena.gen == 7:
        val = carry_quality(arena, pos, upright)
        label = "Ball security"
        weight = 0.08
    elif arena.gen in (8, 9) and arena.count == 2:
        val = contact_quality(arena, pos)
        label = "Contact mechanics"
        weight = 0.08
    else:
        return {}, scores
    details = {
        "mechanic": label,
        "mechanic_score": float(val.mean()),
        "mechanic_weight": weight,
        "mechanic_by_lane": val.tolist(),
    }
    return details, (1 - weight) * scores + weight * val
