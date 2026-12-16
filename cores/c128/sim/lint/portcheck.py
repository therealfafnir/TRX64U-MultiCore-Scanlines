import re, sys
# portcheck.py <module file> <module> <instantiating file>: every named pin of each instance is a port, every port is connected
def strip(t): return re.sub(r"//.*", "", re.sub(r"/\*.*?\*/", "", t, flags=re.S))
mf, mod, tf = sys.argv[1:4]
m = strip(open(mf).read())
hdr = re.search(r"module\s+%s\s*\((.*?)\);" % mod, m, re.S).group(1)
hdr = re.sub(r"`\w+[^\n]*", "", re.sub(r"\[[^\]]*\]", "", hdr))
names = {re.findall(r"[A-Za-z_]\w*", p)[-1] for p in hdr.split(",") if re.findall(r"[A-Za-z_]\w*", p)}
t = strip(open(tf).read())
for inst in re.finditer(r"\b%s\s+(\w+)\s*\(" % mod, t):
    i, depth = inst.end(), 1
    while depth:
        depth += {"(": 1, ")": -1}.get(t[i], 0); i += 1
    pins = re.findall(r"\.(\w+)\s*\(", t[inst.end():i])
    dup = sorted({p for p in pins if pins.count(p) > 1})
    print("%s %s: %d ports, %d pins; unknown pins %s; unconnected ports %s; duplicates %s" % (tf.split("/")[-1], inst.group(1), len(names), len(pins),
          sorted(set(pins) - names) or "none", sorted(names - set(pins)) or "none", dup or "none"))
