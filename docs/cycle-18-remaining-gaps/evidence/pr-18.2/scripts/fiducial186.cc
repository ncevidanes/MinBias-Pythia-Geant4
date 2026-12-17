// Seção de choque inelástica fiducial (xi = M_X^2/s > 1e-6) a 13 TeV, PYTHIA 8.186.
// Mesmo algoritmo de fiducial.py: M_X é a maior massa invariante dos dois
// sistemas separados pelo maior gap de rapidez do estado final.
#include "Pythia8/Pythia.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <vector>
using namespace Pythia8;
static bool byY(const Particle* a, const Particle* b) { return a->y() < b->y(); }
static double mass2(const std::vector<const Particle*>& v, size_t lo, size_t hi) {
  Vec4 s; for (size_t i = lo; i < hi; ++i) s += v[i]->p();
  double m2 = s.m2Calc(); return m2 > 0 ? m2 : 0;
}
int main(int argc, char** argv) {
  const char* cmnd = argv[1]; int seed = std::atoi(argv[2]); int n = std::atoi(argv[3]);
  const double ecm = 13000.;
  Pythia p;
  if (!p.readFile(cmnd)) return 2;
  p.readString("Beams:eCM = 13000.");
  char buf[64]; std::sprintf(buf, "Random:seed = %d", seed); p.readString(buf);
  p.readString("Next:numberCount = 0");
  if (!p.init()) return 3;
  long gen = 0, acc = 0;
  for (int i = 0; i < n; ++i) {
    if (!p.next()) continue;
    ++gen;
    std::vector<const Particle*> fs;
    for (int j = 0; j < p.event.size(); ++j) if (p.event[j].isFinal()) fs.push_back(&p.event[j]);
    std::sort(fs.begin(), fs.end(), byY);
    size_t k = 0; double best = -1;
    for (size_t j = 0; j + 1 < fs.size(); ++j) { double g = fs[j+1]->y() - fs[j]->y(); if (g > best) { best = g; k = j; } }
    double m2 = std::max(mass2(fs, 0, k + 1), mass2(fs, k + 1, fs.size()));
    if (m2 / (ecm * ecm) > 1e-6) ++acc;
  }
  std::printf("FIDUCIAL cmnd=%s seed=%d generated=%ld accepted=%ld sigmaGen_mb=%.6f sigmaErr_mb=%.6f\n",
              cmnd, seed, gen, acc, p.info.sigmaGen(), p.info.sigmaErr());
  std::printf("SIGMA_PROC ND=%.4f SD_XB=%.4f SD_AX=%.4f DD=%.4f\n", p.info.sigmaGen(101), p.info.sigmaGen(103), p.info.sigmaGen(104), p.info.sigmaGen(105));
  return 0;
}
