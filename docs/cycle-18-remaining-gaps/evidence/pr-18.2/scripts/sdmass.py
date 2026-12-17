import sys, pythia8
p = pythia8.Pythia("", False)
p.readFile(sys.argv[1])
for s in ("Beams:eCM = 13000.", "SoftQCD:inelastic = off", "SoftQCD:singleDiffractive = on", "Random:seed = 7", "Next:numberCount = 0"):
    p.readString(s)
p.init()
n = low = 0; ms = []
for _ in range(3000):
    if not p.next(): continue
    m = max(p.process[3].m(), p.process[4].m()); ms.append(m); n += 1
    low += m < 13.0
ms.sort()
print(sys.argv[1].rsplit('/',1)[-1], "SD n=%d frac(M_X<13 GeV)=%.4f median_M=%.2f GeV" % (n, low/n, ms[n//2]))
