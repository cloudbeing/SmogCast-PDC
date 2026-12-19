"""Pre-process Markdown before pandoc: (1) turn <sub>/<sup> into pandoc's ~x~ / ^x^
(spaces escaped), (2) size pipe-table columns by their longest cell so that wide
text columns get more room in the PDF.  Usage: python3 prep_md.py in.md out.md"""
import re, sys
text = open(sys.argv[1], encoding="utf-8").read()
esc = lambda s: s.replace(" ", "\\ ")
text = re.sub(r"<sup>(.*?)</sup>", lambda m: "^" + esc(m.group(1)) + "^", text)
text = re.sub(r"<sub>(.*?)</sub>", lambda m: "~" + esc(m.group(1)) + "~", text)
lines, out, i = text.split("\n"), [], 0
while i < len(lines):
    if lines[i].startswith("|") and i + 1 < len(lines) and re.match(r"^\|[\s:\-|]+\|$", lines[i + 1]):
        j = i
        while j < len(lines) and lines[j].startswith("|"): j += 1
        block = lines[i:j]
        rows = [[c.strip() for c in r.strip().strip("|").split("|")] for r in block]
        n = len(rows[0])
        widths = [max(26, max((len(r[k]) for r in rows[:1] + rows[2:] if k < len(r)), default=26)) for k in range(n)]
        widths = [min(w, 45) for w in widths]
        total = sum(widths); scale = 100 / total
        sep = "|" + "|".join("-" * max(3, int(w * scale)) for w in widths) + "|"
        # pandoc only uses relative widths if a row is longer than --columns; force it
        out.append(block[0]); out.append(sep + " " * 0); out.extend(block[2:])
        i = j
    else:
        out.append(lines[i]); i += 1
open(sys.argv[2], "w", encoding="utf-8").write("\n".join(out))
