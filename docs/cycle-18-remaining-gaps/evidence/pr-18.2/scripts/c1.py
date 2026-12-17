"""C1 do PR 18.2: lê config/pythia_minbias_a3.cmnd no PYTHIA 8.312 e confere os parâmetros do A3."""
import sys, pythia8
A3 = {"MultipartonInteractions:bProfile": ("mode", 2), "MultipartonInteractions:pT0Ref": ("parm", 2.45),
      "MultipartonInteractions:ecmPow": ("parm", 0.21), "MultipartonInteractions:coreRadius": ("parm", 0.55),
      "MultipartonInteractions:coreFraction": ("parm", 0.90), "ColourReconnection:range": ("parm", 1.8),
      "SigmaDiffractive:PomFlux": ("mode", 4), "SigmaDiffractive:PomFluxEpsilon": ("parm", 0.07),
      "SigmaDiffractive:PomFluxAlphaPrime": ("parm", 0.25)}
p = pythia8.Pythia("", False)
ok = True
for line in open(sys.argv[1]):
    s = line.strip()
    if s and not s.startswith("!"):
        r = p.readString(s); print(f"readString {s!r} -> {r}"); ok &= r
for k, (kind, v) in A3.items():
    got = p.settings.mode(k) if kind == "mode" else p.settings.parm(k)
    good = abs(got - v) < 1e-12; ok &= good
    print(f"{k} = {got} (A3 tabela 5: {v}) {'OK' if good else 'DIFERE'}")
print("PDF:pSet =", p.settings.word("PDF:pSet"), "; Tune:pp =", p.settings.mode("Tune:pp"))
print("C1_RESULT=" + ("PASS" if ok else "FAIL"))
