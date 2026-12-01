import json, subprocess, sys, hashlib
root = sys.argv[1]
exp = json.load(open(root + "/expect.json"))
paths = sorted(exp)
out = subprocess.run(["./test_meta"] + paths, capture_output=True, text=True, check=True).stdout.splitlines()
fails = 0
for line in out:
    p, title, artist, album, aa, track, disc, plen, ptype, picfile, same = line.split("\t")
    e = exp[p]
    got = dict(title=title, artist=artist, album=album, album_artist=aa, track=int(track), disc=int(disc))
    errs = [f"{k}: {got[k]!r} != {v!r}" for k, v in e.items() if k in got and got[k] != v]
    if "pic" in e:
        md = hashlib.md5(open(picfile, "rb").read()).hexdigest() if picfile != "-" else None
        if md != e["pic"]: errs.append(f"pic md5 {md} != {e['pic']}")
        if int(ptype) != e["pictype"]: errs.append(f"pictype {ptype}")
    elif picfile != "-": errs.append("imagen inesperada")
    if same != "1": errs.append("modo solo-texto difiere")
    status = "OK " if not errs else "FALLA"
    fails += bool(errs)
    print(f"{status} {p.split('/music/')[1]:45s} | {title} | {artist} | {album} | #{track} d{disc} | pic {plen}B t{ptype}", *errs, sep="\n     " if errs else "")
print("\nfallas:", fails, "de", len(out))
sys.exit(1 if fails else 0)
