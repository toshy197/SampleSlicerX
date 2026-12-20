"""Black-box test of the stdio protocol, file boundaries and native renderer."""

import asyncio
import json
import math
from pathlib import Path
import struct
import sys
import tempfile
import wave

from mcp import ClientSession, StdioServerParameters
from mcp.client.stdio import stdio_client

SERVER = Path(__file__).resolve().parents[1] / "Tools" / "sampleslicerx_mcp.py"
SR = 48000
STEP = SR // 4


def fixture(path):
    data = bytearray()
    for i in range(8 * STEP):
        n = i % STEP
        signal = int(25000 * math.sin(0.037 * n) * math.exp(-n / 1500)) if n < 9000 else 0
        data += struct.pack("<hh", signal, -signal)
    with wave.open(str(path), "wb") as stream:
        stream.setparams((2, 2, SR, 0, "NONE", "not compressed"))
        stream.writeframes(data)


def samples(path):
    raw = Path(path).read_bytes()
    assert raw[:4] == b"RIFF" and raw[8:12] == b"WAVE"
    pos = 12
    while pos + 8 <= len(raw):
        tag, size = struct.unpack_from("<4sI", raw, pos)
        if tag == b"data":
            return raw[pos + 8 : pos + 8 + size]
        pos += 8 + size + size % 2
    raise AssertionError("Missing WAV data chunk")


async def exercise(session, library, output, source):
    await session.initialize()
    tools = (await session.list_tools()).tools
    assert {t.name for t in tools} == {"ssx_analyze", "ssx_export_slice", "ssx_render_pattern"}
    fixed = {"mode": "fixed", "count": 8}
    args = {"source": source, "slicing": fixed}

    async def call(name, ok=True, **changes):
        response = await session.call_tool("ssx_" + name, {**args, **changes})
        assert bool(response.isError) != ok, response.content
        if ok:
            return response.structuredContent or json.loads(response.content[0].text)

    info = await call("analyze")
    assert info["boundaries"] == list(range(0, 8 * STEP + 1, STEP))
    assert info["sample_rate"] == SR and info["estimated_bpm"] == 120
    for mode in ["rms", "transient"]:
        cuts = await call("analyze", slicing={"mode": mode})
        assert cuts["slice_count"] == 8, cuts
    assert (await call("analyze", slicing={"mode": "grid", "division": 16}))["slice_count"] == 16
    one = await call("analyze", slicing={"mode": "one_shot", "start_seconds": 0.5, "end_seconds": 1})
    assert one["boundaries"] == [2 * STEP, 4 * STEP]
    manual = {"mode": "manual", "boundaries": [20, 350, 2600]}
    assert (await call("analyze", slicing=manual))["boundaries"] == manual["boundaries"]
    assert not list(output.iterdir())
    assert (await call("export_slice", slicing=manual, slice_index=1))["frames"] == 2250

    clip = await call("export_slice", slice_index=7)
    assert clip["frames"] == STEP and Path(clip["path"]).resolve().is_relative_to(output)
    data = samples(clip["path"])
    assert len(data) == STEP * 8
    left, right = struct.unpack_from("<ff", data, 43 * 8)
    assert left > 0.6 and abs(right + left) < 0.00001

    cells = [{"step": 0, "slice": 2, "bus1": True, "bus2": True},
             {"step": 8, "slice": 7, "pitch": -7, "repeats": 2, "gate": 0.7, "gain_db": -3}]
    pattern = {"cells": cells, "tail_seconds": 0.5}
    audio = await call("render_pattern", pattern=pattern)
    assert audio["frames"] == SR * 2.5 and audio["peak"] > 0.1
    repeat = await call("render_pattern", pattern=pattern)
    assert repeat["path"] != audio["path"] and samples(audio["path"]) == samples(repeat["path"])
    dry = await call("render_pattern", pattern={**pattern, "bus1_return": 0, "bus2_return": 0})
    assert samples(dry["path"]) != samples(audio["path"])
    assert samples(dry["path"])[-SR * 4:] == bytes(SR * 4)

    before = set(output.iterdir())
    await call("analyze", False, source="../outside.wav")
    await call("analyze", False, source=str(library / source))
    await call("analyze", False, slicing={"mode": "fixed", "count": 0})
    await call("analyze", False, slicing={"typo": True})
    await call("analyze", False, slicing={"start_seconds": 0.9, "end_seconds": 0.8})
    for invalid in [[0, 255], [0, 600, 550], [-1, 600], [0, 8 * STEP + 1]]:
        await call("analyze", False, slicing={"mode": "manual", "boundaries": invalid})
    await call("analyze", False, slicing={"boundaries": [0, 600]})
    await call("export_slice", False, slice_index=8)
    await call("render_pattern", False, pattern={"cells": [cells[0], cells[0]]})
    await call("render_pattern", False, pattern={"cells": [{"step": 15, "slice": 0, "length": 2}]})
    await call("render_pattern", False, pattern={"cells": [{"step": 1, "slice": 0, "pitch": 25}]})
    try:
        (library / "escape.wav").symlink_to(library.parent / "outside.wav")
    except OSError:  # Windows accounts may lack symlink permission.
        pass
    else:
        await call("analyze", False, source="escape.wav")
    assert set(output.iterdir()) == before


async def main(helper):
    with tempfile.TemporaryDirectory() as path:
        root = Path(path).resolve()
        library, output = root / "sample folder", root / "exports"
        library.mkdir()
        source = "鼓 01.wav"
        fixture(library / source)
        original = (library / source).read_bytes()
        (root / "outside.wav").write_bytes(original)
        params = StdioServerParameters(command=sys.executable,
            args=[str(SERVER), "--library", str(library), "--output", str(output), "--helper", str(helper)])
        async with stdio_client(params) as (reader, writer):
            async with ClientSession(reader, writer) as session:
                await exercise(session, library, output, source)
        assert (library / source).read_bytes() == original
    print("Passed stdio discovery, five modes, isolated exports, repeat render, returns and invalid requests")


if __name__ == "__main__":
    asyncio.run(main(Path(sys.argv[1]).resolve(strict=True)))
