import os, random, subprocess, glob, sys
random.seed(1234)
src = [p for p in glob.glob("/tmp/ctrflow_test/music/**/*", recursive=True) if os.path.isfile(p) and not p.endswith(".jpg")]
os.makedirs("/tmp/ctrflow_fuzz", exist_ok=True)
paths = []
for i in range(600):
    data = bytearray(open(random.choice(src), "rb").read())
    # solo la parte de etiquetas importa: concentramos mutaciones al inicio
    head = min(len(data), random.choice([64, 512, 4096, 70000, len(data)]))
    for _ in range(random.randint(1, 40)):
        j = random.randrange(head)
        data[j] = random.randrange(256)
    if random.random() < 0.5:
        data = data[:random.randrange(1, len(data))]
    p = f"/tmp/ctrflow_fuzz/f{i}"
    open(p, "wb").write(data)
    paths.append(p)
r = subprocess.run(["./test_meta"] + paths, capture_output=True, text=True, errors="replace")
print("exit", r.returncode, "lines", len(r.stdout.splitlines()))
print(r.stderr[-2000:])
