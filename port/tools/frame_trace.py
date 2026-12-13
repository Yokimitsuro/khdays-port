"""Reads a KHDAYS_PROFILE frame trace (frametrace-N.txt, runtime/core/frame_trace.c) and says where the slow
game frames' time went: frames by the screen engine A drew for and the VBlanks they took, their time running,
waiting and in the VBlanks' work, their phases, and the functions on the game's and the window's stacks that
are on more of the slow frames' samples than of the quick ones'.

    py port/tools/frame_trace.py frametrace-1.txt [--mode 2] [--top 40] [--timeline 120]
"""

from __future__ import annotations

import argparse
import bisect
import collections
import sys
from dataclasses import dataclass, field

NESTED = {
    "VBlank cover",
    "VBlank HUD parts",
    "VBlank 2D",
    "VBlank capture",
    "software 3D",
    "VBlank package",
    "capture wait",
}


@dataclass
class Frame:
    at: int
    number: int
    powcnt: int
    mode: int
    rate: float
    refreshes: int
    phases: list[list[int]]
    end: int = 0
    vblanks: int = 0
    late_us: list[int] = field(default_factory=list)
    waiting: float = 0.0
    vblank_work: float = 0.0
    waits: int = 0
    wakes: collections.Counter = field(default_factory=collections.Counter)
    phase_ms: list[dict[str, float]] = field(default_factory=list)

    @property
    def span(self) -> float:
        return self.end - self.at

    @property
    def upper(self) -> bool:
        return bool(self.powcnt & 0x8000)


@dataclass
class Trace:
    frequency: int = 10_000_000
    why: str = ""
    phase_names: list[str] = field(default_factory=list)
    frames: list[Frame] = field(default_factory=list)
    events: list[tuple[int, str, int, int]] = field(default_factory=list)
    samples: list[tuple[int, str, int, int, list[int]]] = field(default_factory=list)
    symbols: dict[int, tuple[str, str, str]] = field(default_factory=dict)


def read(path: str) -> Trace:
    t = Trace()
    with open(path, encoding="utf-8", errors="replace") as f:
        for line in f:
            line = line.rstrip("\n")
            if line.startswith("S "):
                p = line.split(" ")
                t.samples.append((int(p[1]), p[2], int(p[3]), int(p[4]), [int(x) for x in p[5:]]))
            elif line.startswith("E "):
                p = line.split(" ")
                t.events.append((int(p[1]), p[2], int(p[3]), int(p[4])))
            elif line.startswith("F "):
                p = line.split(" ")
                n = len(t.phase_names)
                values = [int(x) for x in p[7:]]
                t.frames.append(
                    Frame(
                        int(p[1]),
                        int(p[2]),
                        int(p[3]),
                        int(p[4]),
                        float(p[5]),
                        int(p[6]),
                        [values[:n], values[n : 2 * n]],
                    )
                )
            elif line.startswith("Y\t"):
                p = line.split("\t")
                t.symbols[int(p[1])] = (p[2], p[3], p[5] if len(p) > 5 else "?")
            elif line.startswith("frequency\t"):
                t.frequency = int(line.split("\t")[1])
            elif line.startswith("why\t"):
                t.why = line.split("\t", 1)[1]
            elif line.startswith("phases\t"):
                t.phase_names = line.split("\t")[1:]
    t.frames.sort(key=lambda f: f.at)
    t.events.sort()
    t.samples.sort(key=lambda s: s[0])
    measure(t)
    return t


def measure(t: Trace) -> None:
    """Each frame's span (to the next frame's start), VBlanks, waits and phases."""
    ms = 1000.0 / t.frequency
    frames = t.frames
    for a, b in zip(frames, frames[1:]):
        a.end = b.at
        a.phase_ms = [
            {name: (b.phases[k][i] - a.phases[k][i]) * ms for i, name in enumerate(t.phase_names)} for k in range(2)
        ]
    if frames:
        frames.pop()  # the last has no end
    i = 0
    wait_from = vblank_from = None
    for at, kind, a, b in t.events:
        while i < len(frames) and frames[i].end <= at:
            i += 1
        if i >= len(frames):
            break
        f = frames[i] if frames[i].at <= at else None
        if kind == "W":
            wait_from = at
        elif kind == "R":
            if wait_from is not None:
                # a wait across a frame's start is the earlier frame's (the frame ends when it is let go)
                g = f if f is not None else (frames[i - 1] if i > 0 else None)
                if g is not None:
                    g.waiting += (at - wait_from) * ms
                    g.waits += 1
                    g.wakes["no interrupt" if a == 0xFFFFFFFF else irq_names(a)] += 1
            wait_from = None
        elif kind == "V":
            vblank_from = at
            if f is not None:
                f.vblanks += 1
                f.late_us.append(b)
        elif kind == "D":
            if vblank_from is not None and f is not None:
                f.vblank_work += (at - vblank_from) * ms
            vblank_from = None


def irq_names(bits: int) -> str:
    names = {0: "VBlank", 1: "HBlank", 2: "VCount", 3: "timer0", 4: "timer1", 5: "timer2", 6: "timer3", 8: "DMA0"}
    names.update({16: "IPC sync", 17: "IPC send", 18: "IPC recv", 19: "card", 21: "GXFIFO"})
    return "+".join(names.get(b, f"irq{b}") for b in range(32) if bits >> b & 1) or "none"


def mean(values) -> float:
    values = list(values)
    return sum(values) / len(values) if values else 0.0


def report(t: Trace, mode: int | None, top: int, timeline: int, out=sys.stdout) -> None:
    ms = 1000.0 / t.frequency
    frames = [f for f in t.frames if mode is None or f.mode == mode]
    print(f"trace written for: {t.why}; {len(t.frames)} frames, {len(frames)} in mode {mode}", file=out)
    if not frames:
        return
    seconds = (frames[-1].end - frames[0].at) * ms / 1000.0
    vblanks = sum(f.vblanks for f in frames)
    print(
        f"{seconds:.1f} s: {len(frames) / seconds:.1f} game frames and {vblanks / seconds:.1f} VBlanks a second; "
        f"clock rate {mean(f.rate for f in frames):.4f}, screen lock refreshes {collections.Counter(f.refreshes for f in frames)}",
        file=out,
    )
    groups: dict[tuple[str, int], list[Frame]] = collections.defaultdict(list)
    for f in frames:
        groups[("upper" if f.upper else "lower", min(f.vblanks, 3))].append(f)
    print("\nFrames by engine A's screen at their start and the VBlanks they took (ms each, means):", file=out)
    for key in sorted(groups):
        g = groups[key]
        late = [x for f in g for x in f.late_us]
        print(
            f"  {key[0]:5} {key[1]}{'+' if key[1] == 3 else ' '} VBlank: {len(g):5} frames; span {mean(f.span * ms for f in g):6.2f}, "
            f"running {mean(f.span * ms - f.waiting for f in g):6.2f}, waiting {mean(f.waiting for f in g):6.2f} "
            f"in {mean(f.waits for f in g):.1f} waits, VBlanks' work {mean(f.vblank_work for f in g):5.2f}; "
            f"VBlank taken late {mean(late) / 1000:.2f} ms (longest {max(late, default=0) / 1000:.2f})",
            file=out,
        )
        wakes = collections.Counter()
        for f in g:
            wakes.update(f.wakes)
        print(f"        waits ended by: {dict(wakes.most_common(6))}", file=out)
        for k, who in ((0, "game's thread"), (1, "other threads")):
            phases = {n: mean(f.phase_ms[k][n] for f in g) for n in t.phase_names}
            shown = ", ".join(f"{n} {v:.2f}" for n, v in sorted(phases.items(), key=lambda x: -x[1]) if v >= 0.02)
            print(f"        phases on the {who}: {shown}", file=out)
    stacks(t, frames, top, out)
    if timeline:
        print(
            f"\nThe last {timeline} frames (ms): frame, screen, span, VBlanks, running, waiting, VBlanks' work",
            file=out,
        )
        for f in frames[-timeline:]:
            print(
                f"  {f.number:7} {'U' if f.upper else 'L'} {f.span * ms:6.2f} {f.vblanks} "
                f"{f.span * ms - f.waiting:6.2f} {f.waiting:6.2f} {f.vblank_work:5.2f}",
                file=out,
            )


def frame_kind(t: Trace, frames: list[Frame]):
    """A sample's frame by its time, or None outside the frames."""
    starts = [f.at for f in frames]

    def kind(at: int):
        i = bisect.bisect_right(starts, at) - 1
        if i < 0 or at >= frames[i].end:
            return None
        return frames[i]

    return kind


def name(t: Trace, sid: int) -> str:
    module, function, _ = t.symbols.get(sid, ("?", "?", "?"))
    return function if module.lower().startswith("khdays") else f"{module}!{function}"


def stacks(t: Trace, frames: list[Frame], top: int, out) -> None:
    kind = frame_kind(t, frames)
    for thread, title in (("g", "the game's thread"), ("w", "the window's thread")):
        counts = {
            True: (collections.Counter(), collections.Counter(), [0]),
            False: (collections.Counter(), collections.Counter(), [0]),
        }
        waiting = {True: 0, False: 0}
        spans = {True: 0.0, False: 0.0}
        for f in frames:
            spans[f.vblanks >= 2] += f.span
        for at, th, wait, _cut, ids in t.samples:
            if th != thread:
                continue
            f = kind(at)
            if f is None:
                continue
            slow = f.vblanks >= 2
            inclusive, own, total = counts[slow]
            total[0] += 1
            if wait:
                waiting[slow] += 1
            names = [name(t, i) for i in ids]
            if names:
                own[names[0]] += 1
            for n in set(names):
                inclusive[n] += 1
        n_slow, n_quick = counts[True][2][0], counts[False][2][0]
        print(f"\nStack samples of {title}: {n_slow} in frames of 2+ VBlanks, {n_quick} in quicker ones", file=out)
        if n_slow == 0 or n_quick == 0:
            continue
        rate = (n_slow + n_quick) / ((spans[True] + spans[False]) / t.frequency * 1000.0)
        slow_frames = sum(1 for f in frames if f.vblanks >= 2)
        quick_frames = len(frames) - slow_frames
        print(
            f"  about {rate:.2f} samples a ms; waiting {waiting[True] / n_slow:.0%} of the slow frames' samples, "
            f"{waiting[False] / n_quick:.0%} of the quick ones'",
            file=out,
        )

        def per_frame(c: collections.Counter, n: str, slow: bool) -> float:
            return c[n] / rate / (slow_frames if slow else quick_frames)

        for which, idx in (("on the stack (inclusive)", 0), ("running itself (self)", 1)):
            slow_c, quick_c = counts[True][idx], counts[False][idx]
            rows = sorted(
                set(slow_c) | set(quick_c),
                key=lambda n: -(per_frame(slow_c, n, True) - per_frame(quick_c, n, False)),
            )
            print(f"  ms a frame {which}, slow frames against quick, by the difference:", file=out)
            for n in rows[:top]:
                print(
                    f"    {per_frame(slow_c, n, True):7.2f} {per_frame(quick_c, n, False):7.2f}  {n}",
                    file=out,
                )
            print(f"  ms a slow frame {which}, the most:", file=out)
            for n, c in slow_c.most_common(top // 2):
                print(f"    {c / rate / slow_frames:7.2f}  {n}", file=out)


def main(argv=None) -> int:
    p = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    p.add_argument("trace")
    p.add_argument("--mode", type=int, default=None, help="only frames in this frame-rate mode (2: no pacing)")
    p.add_argument("--top", type=int, default=40)
    p.add_argument("--timeline", type=int, default=90)
    a = p.parse_args(argv)
    report(read(a.trace), a.mode, a.top, a.timeline)
    return 0


if __name__ == "__main__":
    sys.exit(main())
