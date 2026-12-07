#!/usr/bin/env python3
"""يولّد lib/cakea.og.rin بدمج cakea/src/NN_*.rin بالترتيب.
الاستخدام (من جذر المستودع):  python3 tools/gen_cakealib.py"""
import glob, os, sys
root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
parts = sorted(glob.glob(os.path.join(root, "cakea", "src", "[0-9][0-9]_*.rin")))
if not parts:
    sys.exit("no parts found")
out = ["// ===== lib/cakea.og.rin — مولَّد تلقائياً من cakea/src/*.rin بواسطة tools/gen_cakealib.py — لا تعدّله يدوياً =====\n"]
for p in parts:
    out.append(open(p, encoding="utf-8").read().rstrip("\n") + "\n\n")
dst = os.path.join(root, "lib", "cakea.og.rin")
open(dst, "w", encoding="utf-8", newline="\n").write("".join(out))
print("wrote", dst, "from", len(parts), "parts")
