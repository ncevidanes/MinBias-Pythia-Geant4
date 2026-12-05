#include "StableRandom.hh"
#include <cstdio>
#include <cstdlib>
int main(int argc, char** argv) {
  const unsigned long n = std::strtoul(argv[1], nullptr, 10);
  for (unsigned long b = 0; b < n; ++b) std::printf("%d\n", pg::DrawStablePoisson(50.0, 512, b));
}
