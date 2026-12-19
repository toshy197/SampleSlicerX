"""Local, offline SampleSlicerX tools. No sockets, host hooks or plugin instances."""

import argparse
import json
from pathlib import Path
import shutil
import subprocess
import tempfile
from typing import Annotated, Literal

from mcp.server.fastmcp import FastMCP
from pydantic import BaseModel, ConfigDict, Field, model_validator


class Options(BaseModel):
    model_config = ConfigDict(extra="forbid", allow_inf_nan=False, strict=True)


class Slicing(Options):
    """Source settings in seconds. MIDI key 0 maps to slice 0 in an empty plugin."""

    mode: Literal["transient", "rms", "fixed", "grid", "one_shot", "manual"] = "transient"
    bpm: float = Field(default=120, ge=40, le=240, description="Grid, min-gap and sequence tempo")
    sensitivity: float = Field(default=0.5, ge=0, le=1)
    min_gap: int = Field(default=0, ge=0, le=4, description="0 off, 1/2/3/4 for 1/32, 1/16, 1/8, 1/4")
    count: int = Field(default=16, ge=1, le=288, description="Fixed mode slice count")
    division: Literal[4, 8, 16, 32] = 8
    start_seconds: float = Field(default=0, ge=0, le=120)
    end_seconds: float = Field(default=0, ge=0, le=120, description="0 means end of file")

    boundaries: list[int] | None = Field(default=None, min_length=2, max_length=289,
                                         description="Manual mode only, absolute source frames including exclusive end")

    @model_validator(mode="after")
    def validate_manual(self):
        if self.mode == "manual":
            if self.boundaries is None or self.start_seconds or self.end_seconds:
                raise ValueError("Manual mode uses boundaries in place of the time range")
        elif self.boundaries is not None:
            raise ValueError("Use manual mode for custom boundaries")
        return self


class Cell(Options):
    """One sequencer cell. Steps and slices are zero-based."""

    step: int = Field(ge=0, le=255)
    slice: int = Field(ge=0, le=287)
    length: int = Field(default=1, ge=1, le=256, description="Length in sequence steps")
    pitch: int = Field(default=0, ge=-24, le=24, description="Semitones, changes playback speed")
    gain_db: float = Field(default=0, ge=-24, le=12)
    repeats: int = Field(default=1, ge=1, le=8)
    gate: float = Field(default=1, ge=0.05, le=1)
    fade_in: float = Field(default=0, ge=0, le=1)
    fade_out: float = Field(default=0, ge=0, le=1)
    bus1: bool = False
    bus2: bool = False


class Pattern(Options):
    """A 4/4 pattern, separate from the input file's slicing grid."""

    cells: list[Cell] = Field(min_length=1, max_length=256)
    bars: int = Field(default=1, ge=1, le=8)
    division: Literal[4, 8, 16, 32] = 16
    bus1_return: float = Field(default=1, ge=0, le=1)
    bus2_return: float = Field(default=1, ge=0, le=1)
    tail_seconds: float = Field(default=0, ge=0, le=4)


def build_server(helper: Path, library: Path, output: Path) -> FastMCP:
    helper = helper.resolve(strict=True)
    library = library.resolve(strict=True)
    if not helper.is_file() or not library.is_dir():
        raise ValueError("Expected a SampleSlicerXTool executable and a sample directory")
    output.mkdir(parents=True, exist_ok=True)
    output = output.resolve(strict=True)
    server = FastMCP("SampleSlicerX Offline", log_level="WARNING")

    def call(op: str, source: str, slicing: Slicing, **options) -> dict:
        relative = Path(source)
        if relative.anchor or ".." in relative.parts or ":" in source:
            raise ValueError("Use a path relative to the sample directory")
        path = (library / relative).resolve()
        if not path.is_relative_to(library) or not path.is_file():
            raise ValueError("Audio file unavailable in the sample directory")
        if path.suffix.lower() not in {".wav", ".aif", ".aiff", ".flac", ".ogg", ".mp3"}:
            raise ValueError("Expected a supported audio file")
        request = dict(version=1, op=op, source=str(path), slicing=slicing.model_dump(), **options)
        # The caller never supplies an output path. Each worker has a private,
        # empty directory and can only produce audio.wav there.
        work = Path(tempfile.mkdtemp(prefix="ssx-", dir=output))
        keep = False
        try:
            try:
                proc = subprocess.run(
                    [str(helper)], input=json.dumps(request, allow_nan=False) + "\n",
                    cwd=work, encoding="utf-8", capture_output=True, timeout=90, check=False,
                )
            except subprocess.TimeoutExpired as exc:
                raise ValueError("Processing exceeded 90 seconds") from exc
            if proc.returncode:
                raise ValueError(proc.stderr.strip()[-400:] or "Native processing failed")
            result = json.loads(proc.stdout)
            if result.get("version") != 1:
                raise ValueError("Unexpected helper version")
            if op != "analyze":
                wav = work / "audio.wav"
                if not wav.is_file() or wav.stat().st_size < 44 + result["frames"] * 8:
                    raise ValueError("Incomplete WAV output")
                result["path"] = str(wav)
                keep = True
            return result
        finally:
            if not keep:
                shutil.rmtree(work)

    @server.tool()
    def ssx_analyze(source: str, slicing: Slicing) -> dict:
        """Analyze a library-relative file. Pass {} for defaults. Slice i spans boundaries[i] to
        boundaries[i+1] (exclusive), in source frames. Estimated BPM is advisory."""
        return call("analyze", source, slicing)

    @server.tool()
    def ssx_export_slice(source: str, slicing: Slicing, slice_index: Annotated[int, Field(ge=0, le=287)]) -> dict:
        """Extract one zero-based raw slice to a new stereo float WAV. Reuse the analyzed settings."""
        return call("export", source, slicing, slice=slice_index)

    @server.tool()
    def ssx_render_pattern(source: str, slicing: Slicing, pattern: Pattern) -> dict:
        """Render one ordered, non-overlapping 4/4 sequence to a new WAV using slicing.bpm.
        Bus 1 is the default delay and bus 2 the default reverb. Playback uses source speed."""
        return call("render", source, slicing, **pattern.model_dump())

    return server


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--helper", type=Path, required=True)
    parser.add_argument("--library", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    build_server(args.helper, args.library, args.output).run(transport="stdio")
