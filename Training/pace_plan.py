"""The training schedule and the read-only projection shown on the dashboard."""

from copy import deepcopy

# Ten rounds per cycle. Swap adjacent durations every other cycle so
# alternating candidates receive the same mix of short and long runs.
DURATIONS = (5, 3, 8, 5, 10, 5, 3, 8, 5, 5)


def seconds(index):
    cycle, i = divmod(index, len(DURATIONS))
    return DURATIONS[i ^ (cycle % 2)]


def practice(top, source, round_no):
    # The original 5.0 pass finished at 4.44, so establish a closer foundation.
    low = 4.5 if top == 6 else source
    return {
        "goal": top,
        "speed": low,
        "passed": None,
        "start": round_no,
        "delta": 0.25 if top == 6 else 0.15,
        "retries": 0,
        "wins": [],
        "stall": [0, 0],
        "trials": [0, 0],
        "resets": [0, 0],
    }


def step_speed(a, rnd, passed):
    """Adaptive steps within the stage. Never skip 5.0 or the final speed."""
    age = rnd - a["start"]
    speed = a["speed"]
    if passed:
        if speed == a["goal"]:
            return False
        a["wins"].append({"speed": speed, "round": rnd})
        a["passed"] = speed
        delta = (
            0.25
            if speed < 5
            else 0.15
            if speed == 5
            else min(0.25, a["delta"] + 0.05)
            if age <= 5
            else max(0.05, a["delta"] - 0.05)
            if age > 20
            else a["delta"]
        )
        if speed < a.get("retryTarget", 0):
            delta = 0.01
        elif a.pop("retryTarget", None) is not None:
            delta = 0.05
        speed = min(5 if speed < 5 else a["goal"], speed + delta)
    elif age >= 24 and a["passed"] is not None and speed - a["passed"] > 0.051:
        delta = max(0.05, round((speed - a["passed"]) * 10) * 0.05)
        speed = a["passed"] + delta
        a["retries"] += 1
    elif age >= 24 and a["passed"] is not None and speed - a["passed"] > 0.011:
        # A 0.05 m/s gap used to be the floor, even after repeated failures.
        a["retryTarget"] = speed
        delta = 0.01
        speed = a["passed"] + delta
        a["retries"] += 1
    else:
        return False
    a.update(
        speed=round(speed, 2),
        delta=round(delta, 2),
        start=rnd,
        stall=[0, 0],
        trials=[0, 0],
    )
    return True


def forecast(state):
    """Project practice targets without modifying training or predicting a pass."""
    if not state.get("pace") or state.get("graduated"):
        return None
    now = state["round"]
    a = deepcopy(state["pace"])
    out = {"targets": [], "fallback": None, "review": None}
    if a["speed"] != state.get("practiceSpeed"):
        out["targets"].append(a["speed"])
    elif a["passed"] is not None:
        retry = deepcopy(a)
        review = max(now + 1, a["start"] + 24)
        if step_speed(retry, review, False):
            out.update(fallback=retry["speed"], review=review)
    # First projection assumes a pass next round. Later ones assume the
    # current step size holds, subject to the trainer's 5.00 and goal caps.
    rnd = now + 1
    while step_speed(a, rnd, True):
        out["targets"].append(a["speed"])
        rnd += 10
    return out
