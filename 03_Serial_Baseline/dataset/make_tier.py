"""Run the instructor's generator (generate_smogcast_dataset.py, kept unchanged)
for a chosen grid size. The Dataset Generation Guide (Section 8) says to change
grid size by editing ROWS and COLS; this wrapper makes exactly that edit in
memory, plus the output folder name, so the original file is never modified.

Usage:  python3 make_tier.py ROWS COLS OUTPUT_DIR
Example: python3 make_tier.py 120 120 data_S
"""
import re, sys, os

rows, cols, out = int(sys.argv[1]), int(sys.argv[2]), sys.argv[3]
here = os.path.dirname(os.path.abspath(__file__))
src = open(os.path.join(here, "generate_smogcast_dataset.py")).read()
src, n1 = re.subn(r"^ROWS = \d+", f"ROWS = {rows}", src, flags=re.M)
src, n2 = re.subn(r"^COLS = \d+", f"COLS = {cols}", src, flags=re.M)
src, n3 = re.subn(r'^OUTPUT_DIR = ".*"', f'OUTPUT_DIR = "{out}"', src, flags=re.M)
assert n1 == n2 == n3 == 1, "generator layout changed; edit ROWS/COLS by hand"
exec(compile(src, "generate_smogcast_dataset.py", "exec"), {"__name__": "__main__"})
