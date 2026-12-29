#!/usr/bin/env python3
# Copyright (C) 2026 TuringMindset
# SPDX-License-Identifier: GPL-3.0-only
# See LICENSE at the project root for terms and warranty disclaimer.
"""Create a small-memory, PCM sidecar for Radio Two's tone preview.

Requires FFmpeg installed on the PC. Original media is not altered.
Use only with audio you have permission to access.
"""
import argparse
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

MAX_BYTES = 108_000_000

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path, help="WAV, FLAC or MP3 on your PC")
    parser.add_argument("--ffmpeg", default="ffmpeg", help="FFmpeg executable/path")
    parser.add_argument("--overwrite", action="store_true", help="Replace an existing preview sidecar")
    args = parser.parse_args()
    src = args.source.resolve()
    if not src.is_file() or src.suffix.lower() not in {".wav", ".flac", ".mp3"}:
        parser.error("Select an existing WAV, FLAC or MP3 file.")
    if not 0 < src.stat().st_size <= MAX_BYTES:
        parser.error("Original file must be nonempty and at most 108 MB (108,000,000 bytes).")
    exe = shutil.which(args.ffmpeg)
    if exe is None:
        parser.error("Install FFmpeg on your PC or supply --ffmpeg with its path.")
    output = Path(str(src) + ".preview.wav")
    if output.exists() and not args.overwrite:
        parser.error(f"{output.name} exists; use --overwrite to replace it.")
    fd, temp_name = tempfile.mkstemp(prefix=".radio_two_", suffix=".wav", dir=src.parent)
    os.close(fd)
    temp = Path(temp_name)
    try:
        # FFmpeg writes only a private temporary output; the input is read-only.
        # A bounded output size avoids a very long compressed file filling the disk.
        subprocess.run([exe, "-hide_banner", "-loglevel", "error", "-nostdin", "-y",
                        "-i", str(src), "-map", "0:a:0", "-vn", "-sn", "-dn",
                        "-ac", "1", "-ar", "8000", "-c:a", "pcm_u8",
                        "-fs", str(MAX_BYTES + 65536), "-f", "wav", str(temp)], check=True)
        if not 44 < temp.stat().st_size <= MAX_BYTES:
            parser.error("Decoded preview is empty or exceeds 108 MB. Select a shorter source.")
        if not args.overwrite and output.exists():
            parser.error("Preview appeared while converting; not replacing it.")
        os.replace(temp, output)
        print(f"Created {output.name} ({output.stat().st_size:,} bytes).")
        print("Copy the original and this sidecar into the same folder on the Flipper SD card.")
    except subprocess.CalledProcessError as exc:
        parser.error(f"FFmpeg could not decode the file (exit {exc.returncode}).")
    finally:
        temp.unlink(missing_ok=True)

if __name__ == "__main__":
    main()
