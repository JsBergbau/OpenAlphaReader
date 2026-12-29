#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Additional permission under GPLv3 section 7: see LICENSE-EXCEPTION.
"""Replay Rigol CSV as nominal Pico ADC samples using a simulated RC filter.
Optional: python3 + numpy + scipy. Not required to build the firmware.
Usage: bash tests/run.sh; python3 tests/replay_rigol.py path/to/Rigol.csv
"""
import argparse
import csv
import pathlib
import subprocess
import numpy as np
from scipy.signal import lfilter

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("csv")
    parser.add_argument("--tau-us", type=float, default=22.0)
    parser.add_argument("--threshold", type=int, default=-1)
    args = parser.parse_args()
    with open(args.csv, newline="") as stream:
        r = csv.reader(stream)
        next(r)
        dt = float(next(r)[3])
    x = np.loadtxt(args.csv, delimiter=",", skiprows=2, usecols=1)
    if args.tau_us > 0:
        pole = np.exp(-dt / (args.tau_us * 1e-6))
        x = lfilter([1 - pole], [1, -pole], x)
    samples_per_bit = 1 / (192000 * dt)
    n = int(len(x) / samples_per_bit) - 1
    if n < 1:
        raise ValueError("Recording too short")
    replay = pathlib.Path(__file__).parent / ".build" / "replay"
    # Add a hypothetical DC bias for the AC-coupled oscilloscope signal.
    # This is not a measurement of the actual sensor DC operating point.
    for phase in np.linspace(0, samples_per_bit - 1, 5):
        ix = (np.arange(n) * samples_per_bit + phase).astype(int)
        adc = np.clip(np.rint(x[ix] * 4095 / 3.3 + 1000), 0, 4095).astype("<u2")
        print(f"ADC phase {phase * dt * 1e6:.2f} µs, RC tau {args.tau_us} µs", flush=True)
        subprocess.run([str(replay), str(args.threshold)], input=adc.tobytes(), check=False)
if __name__ == "__main__":
    main()
