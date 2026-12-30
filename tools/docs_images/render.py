#!/usr/bin/env python3
"""Draws the animated pictures of the documentation from the code of the firmware: render.py <out dir>"""
import subprocess
import sys
import tempfile
from itertools import groupby, pairwise
from pathlib import Path

HERE = Path(__file__).parent
COMPONENT = HERE.parents[1] / "components" / "nixie_tubes"
# in the order of SwitchAnimation, without NONE
NAMES = ["roll", "one-by-one", "center", "count", "slide", "flip-in-sequence", "one-by-one-flipping", "center-flipping", "flicker",
         "slot-machine", "decode", "cathode-order", "glints", "flip-staggered"]
# what the whole clock shows, and the time in ms that a viewer without animations shows
SCENES = {
    "state-boot": 850, "state-connecting": 700, "state-pending": 750,
    "digit-effect-flip-all": 2750, "digit-effect-flip-in-sequence": 2750, "digit-effect-flip-staggered": 2700, "digit-effect-fade": 2700, "digit-effect-crossfade": 2800,
    "digit-effect-glow": 3000, "digit-effect-cathode-order": 2870, "digit-effect-odometer": 2700,
    "nixie-effect-shift-left": 1250, "nixie-effect-shift-right": 1250, "nixie-effect-flip-all": 1250, "nixie-effect-flip-in-sequence": 1250, "nixie-effect-flip-staggered": 1250,
    "nixie-effect-fade": 1100, "nixie-effect-crossfade": 1200, "nixie-effect-decode": 1600, "nixie-effect-rubber-band": 1220,
    "ambient-wave": 1000, "ambient-wave-from-center": 1000, "ambient-glints": 820, "ambient-glitch": 540, "ambient-candle": 1000, "ambient-geiger": 1000,
    "clock-face-noise": 500, "dots-pendulum": 1100,
}
DARK = 15
DOT = '<use href="#dot"/>'
# the digits as thin wires, 30 x 56
DIGITS = [
    "M15 2C5 2 3 14 3 28S5 54 15 54 27 42 27 28 25 2 15 2Z",
    "M8 11L17 2V54",
    "M4 15C4 6 9 2 15 2S26 7 26 15C26 27 5 40 4 54H27",
    "M4 2H26L13 22C22 22 27 28 27 37S22 54 14 54 4 50 3 43",
    "M21 54V2L3 38H28",
    "M25 2H7L5 25C8 21 11 20 15 20 23 20 27 27 27 37S22 54 14 54 5 50 3 44",
    "M22 2C10 12 3 24 3 38 3 48 8 54 15 54S27 48 27 38 22 23 15 23 4 29 3 38",
    "M3 2H27C18 18 12 34 11 54",
    "M15 26C8 26 5 20 5 14S9 2 15 2 25 8 25 14 22 26 15 26 3 32 3 40 8 54 15 54 27 48 27 40 22 26 15 26Z",
    "M8 54C20 44 27 32 27 18 27 8 22 2 15 2S3 8 3 18 8 33 15 33 26 27 27 18",
]
DEFS = f"""<defs>
<linearGradient id="glass" x1="0" x2="1"><stop offset="0" stop-color="#fff" stop-opacity=".2"/><stop offset=".22" stop-color="#fff" stop-opacity=".03"/><stop offset=".8" stop-color="#fff" stop-opacity=".02"/><stop offset="1" stop-color="#fff" stop-opacity=".12"/></linearGradient>
<linearGradient id="panel" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#1b1e23"/><stop offset="1" stop-color="#0e1013"/></linearGradient>
<radialGradient id="halo"><stop offset="0" stop-color="#ff6a1a" stop-opacity=".5"/><stop offset="1" stop-color="#ff6a1a" stop-opacity="0"/></radialGradient>
{"".join(f'<g id="d{i}"><ellipse cx="15" cy="28" rx="30" ry="44" fill="url(#halo)"/><path d="{path}" stroke="#ff5a14" stroke-width="5" opacity=".55"/><path d="{path}" stroke="#ffc078" stroke-width="2.2"/></g>' for i, path in enumerate(DIGITS))}
<g id="tube"><path d="M0 24C0 8 9 0 23 0S46 8 46 24V96H0Z" fill="#0a0b0d"/><g transform="translate(8 28)" stroke="#8a5a3c" stroke-width=".7" opacity=".45"><path d="{DIGITS[8]}"/><path d="{DIGITS[3]}"/><path d="{DIGITS[4]}"/></g></g>
<g id="front"><path d="M0 24C0 8 9 0 23 0S46 8 46 24V96H0Z" fill="url(#glass)" stroke="#59616e" stroke-width="1.2"/><path d="M-2 95H48V104H-2Z" fill="#2b2f37" stroke="#3b414d"/></g>
<g id="dot"><circle r="8" fill="url(#halo)"/><circle r="2.6" fill="#ffb060"/></g>
</defs>"""


def number(value: float) -> str:
    return f"{value:.5f}".rstrip("0").rstrip(".") or "0"


def shown(timeline: list[tuple[int, bool]], total: int, element: str) -> str:
    """An element that is visible at the times of the timeline: (from which ms, visible)"""
    changes = [next(group) for _, group in groupby(timeline, key=lambda entry: entry[1])]
    if len(changes) == 1:
        return element.format("") if changes[0][1] else ""
    times = ";".join(number(at / total) for at, _ in changes)
    values = ";".join("1" if visible else "0" for _, visible in changes)
    animate = f'<animate attributeName="opacity" calcMode="discrete" dur="{total}ms" repeatCount="indefinite" keyTimes="{times}" values="{values}"/>'
    return element.format(animate)


def faded(frames: list[tuple[int, float]], total: int, dark: int, element: str) -> str:
    """An element with a brightness from 0 to 1 that wakes up, falls asleep backwards and stays dark at the end"""
    asleep = total - dark
    return leveled(frames + [(asleep - at, level) for at, level in reversed(frames)] + [(asleep, 0), (total, 0)], total, element)


def leveled(points: list[tuple[int, float]], total: int, element: str, still: str = "") -> str:
    """An element with the brightness of the points: (at which ms, level). `still` are the attributes without animations."""
    # only the corners. Two points at the same time are a jump.
    corners = [points[0]]
    for point, following in pairwise(points[1:]):
        (t0, v0), (t1, v1), (t2, v2) = corners[-1], point, following
        if abs((v1 - v0) * (t2 - t0) - (v2 - v0) * (t1 - t0)) > 0.002 * (t2 - t0) or (t1 == t2 and v1 != v2):
            corners.append(point)
    corners.append(points[-1])
    times = ";".join(number(at / total) for at, _ in corners)
    values = ";".join(number(level) for _, level in corners)
    return f'<g{still}>{element}<animate attributeName="opacity" dur="{total}ms" repeatCount="indefinite" keyTimes="{times}" values="{values}"/></g>'


def clock(title: str, frames: list[tuple[int, list[int], list[float]]]) -> str:
    """Wakes up, shows the time, and falls asleep backwards. Without animations in the viewer it shows the time."""
    awake, dark = 2200, 700
    duration = frames[-1][0]
    total = duration + awake + duration + dark
    timeline = [(at, digits) for at, digits, _ in frames]
    timeline += [(duration + awake + duration - at, digits) for at, digits in reversed(timeline[:-1])]
    timeline.append((total - dark, [DARK] * 6))

    def fade(position: int, element: str) -> str:
        return faded([(at, levels[position]) for at, _, levels in frames], total, dark, element)

    tubes = ["".join(shown([(at, d[tube] == digit) for at, d in timeline], total,
                           f'<g opacity="{int(digit == tube + 1)}"><use href="#d{digit}"/>{{}}</g>') for digit in range(10)) for tube in range(6)]
    return front(title, [fade(tube, digits) for tube, digits in enumerate(tubes)], [fade(6 + dot, DOT) for dot in range(2)])


def scene(title: str, rows: list[list[int]], still: int) -> str:
    """Repeats what the whole clock shows. The rows are from frames.cpp: ms, 4 numbers per tube, 2 dots."""
    total = rows[-1][0]

    def lamp(levels: list[int], element: str) -> str:
        if not any(levels):
            return ""
        points = [(row[0], level / 1000) for row, level in zip(rows, levels, strict=True)]
        return leveled(points, total, element, f' opacity="{number(dict(points)[still])}"')

    def digit_levels(tube: int, digit: int) -> list[int]:
        # the digit itself, and the one that it blends with
        return [sum(row[i + 1] for i in (1 + 4 * tube, 3 + 4 * tube) if row[i] == digit) for row in rows]

    tubes = ["".join(lamp(digit_levels(tube, digit), f'<use href="#d{digit}"/>') for digit in range(10)) for tube in range(6)]
    return front(title, tubes, [lamp([row[25 + dot] for row in rows], DOT) for dot in range(2)])


def front(title: str, tubes: list[str], dots: list[str]) -> str:
    """The clock with what is lit in each tube, and the dots"""
    out = [f'<g transform="translate({x} 18)"><use href="#tube"/><g transform="translate(8 28)">{tube}</g><use href="#front"/></g>'
           for x, tube in zip((22, 76, 152, 206, 282, 336), tubes, strict=True)]
    out += [f'<g transform="translate({x} 98)">{dot}</g>' for x, dot in zip((137, 267), dots, strict=True)]
    return svg(404, 142, title, f'<rect width="404" height="142" rx="16" fill="url(#panel)"/>{"".join(out)}')


def icon(animated: bool) -> str:
    """One tube with a digit, or one that counts"""
    if animated:
        # in the order of a second hand, 1 s each
        digits = "".join(shown([(i * 1000, i == digit) for i in range(10)], 10000, f'<g opacity="{int(digit == 5)}"><use href="#d{digit}"/>{{}}</g>')
                         for digit in range(10))
    else:
        digits = '<use href="#d5"/>'
    return svg(256, 256, "esphome-pulsar-nixie",
               '<rect x="8" y="8" width="240" height="240" rx="44" fill="url(#panel)" stroke="#30343c" stroke-width="4"/>'
               f'<g transform="translate(82 28) scale(1.95)"><use href="#tube"/><g transform="translate(8 28)">{digits}</g><use href="#front"/></g>'
               '<g transform="translate(46 184) scale(1.95)"><use href="#dot"/></g><g transform="translate(210 184) scale(1.95)"><use href="#dot"/></g>')


def svg(width: int, height: int, title: str, body: str) -> str:
    return (f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {width} {height}" width="{width}" height="{height}" fill="none" '
            f'stroke-linecap="round" stroke-linejoin="round"><title>{title}</title>{DEFS}{body}</svg>\n')


def main() -> None:
    out = Path(sys.argv[1])
    with tempfile.TemporaryDirectory() as directory:
        program = Path(directory) / "frames"
        subprocess.run(["c++", "-std=c++20", f"-I{COMPONENT}", HERE / "frames.cpp", "-o", program], check=True)
        lines = subprocess.run([program], check=True, capture_output=True, text=True).stdout.splitlines()
    for name, still in SCENES.items():
        scene_rows = [list(map(int, line.split()[1:])) for line in lines if line.split()[0] == name]
        title = name.replace("-effect-", " effect-").replace("-", ": ", 1).capitalize()
        (out / f"{name}.svg").write_text(scene(title, scene_rows, still))
    rows = [list(map(int, line.split())) for line in lines if line[0].isdigit()]
    for animation, group in groupby(rows, key=lambda row: row[0]):
        name = NAMES[animation - 1]
        (out / f"animation-{name}.svg").write_text(clock(f"Animation: {name}", [(row[1], row[2:8], [level / 1000 for level in row[8:]]) for row in group]))
    (out / "icon.svg").write_text(icon(animated=False))
    (out / "icon-animated.svg").write_text(icon(animated=True))


if __name__ == "__main__":
    main()
