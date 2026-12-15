"""ينسخ ملفات md إلى <out>/docs ويكتب docs.json (المسار، العنوان)."""
import json, pathlib, re, shutil, sys
root = pathlib.Path(__file__).resolve().parent.parent
out = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else "dist")
items = []
for f in [root / "README_AR.md", root / "README.md", *sorted((root / "docs").rglob("*.md"))]:
    rel = f.relative_to(root)
    m = re.search(r"^#\s+(.+)$", f.read_text(encoding="utf-8", errors="replace"), re.M)
    (out / "md" / rel).parent.mkdir(parents=True, exist_ok=True)
    shutil.copy(f, out / "md" / rel)
    items.append({"p": rel.as_posix(), "t": re.sub(r"[`*\[\]{}<>]", "", m.group(1) if m else f.stem).strip()})
(out / "docs.json").write_text(json.dumps(items, ensure_ascii=False), encoding="utf-8")
print(len(items), "docs")
