#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: MIT
#
# Compares a folder with the one on the badge by size. Changes nothing.
#   badgelink/tools/.venv/bin/python tools/compare_tree.py <folder> </sd/folder>
import os
import sys

tools = os.path.join(os.path.dirname(os.path.abspath(__file__)), "../badgelink/tools")
sys.path.insert(0, tools)
from badgelink import Badgelink, BadgelinkConnection, BadgeUSB  # noqa: E402

src, dst = sys.argv[1], sys.argv[2]
link = Badgelink(BadgelinkConnection(BadgeUSB()))
have = {e.name.upper() for e in link.fs_list(dst)}
names = sorted(n for n in os.listdir(src) if os.path.isfile(os.path.join(src, n)))
bad = 0
for name in names:
    if name.upper() not in have:
        what = "missing"
    elif link.fs_stat(f"{dst}/{name}").size != os.path.getsize(os.path.join(src, name)):
        what = "wrong size"
    else:
        continue
    bad += 1
    print(f"{name}: {what}", flush=True)
print(f"{len(names)} files, {bad} differ")
sys.exit(bad != 0)
