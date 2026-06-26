#!/usr/bin/env python3
import os
BASE = "."
def w(fp, s):
    full = os.path.join(BASE, fp)
    os.makedirs(os.path.dirname(full), exist_ok=True)
    with open(full, "w", encoding="utf-8") as f:
        f.write(s)
    return len(s.split(chr(10)))
