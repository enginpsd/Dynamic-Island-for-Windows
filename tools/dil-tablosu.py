# tools/ceviriler.txt -> src/words.inc
import os
os.chdir(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
rows = []
for l in open("tools/ceviriler.txt", encoding="utf-8"):
    if l.startswith("#") or "=>" not in l: continue
    k, v = l.rstrip("\n").split("=>", 1); v = v.split("|")
    if len(v) > 8: raise SystemExit("Fazla sutun: " + k)
    q = lambda s: 'L"' + s.replace('"', '\\"') + '"'
    rows.append("{ " + q(k) + ", { " + ", ".join(q(x) if x else "nullptr" for x in v) + " } }")
open("src/words.inc", "w", encoding="utf-8").write("// tools/dil-tablosu.py uretir, elle degistirme\n" + ",\n".join(rows) + "\n")
print(len(rows), "satir")
