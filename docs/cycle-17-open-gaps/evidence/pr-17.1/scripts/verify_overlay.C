// Confere um overlay contra os hits originais: para cada offset da janela,
// soma de edep e soma de edep * (tempo - offset * espaçamento) por BC de
// origem, comparadas com as mesmas somas dos hits, para todo BC de origem
// que aparece com aquele offset.
#include <ROOT/RDataFrame.hxx>
#include <TFile.h>
#include <TTree.h>
#include <cmath>
#include <cstdio>
#include <map>
#include <string>
#include <vector>

void verify_overlay(const char* overlayPath, const char* hitsList) {
  std::vector<std::string> files;
  {
    FILE* f = std::fopen(hitsList, "r");
    char line[4096];
    while (std::fgets(line, sizeof line, f)) {
      std::string s(line);
      while (!s.empty() && (s.back() == '\n' || s.back() == '\r')) s.pop_back();
      if (!s.empty()) files.push_back(s);
    }
    std::fclose(f);
  }
  std::map<int, double> hitE, hitET, hitFirst;
  {
    TChain* chain = new TChain("hits");
    for (auto& p : files) chain->Add(p.c_str());
    int b; double e, tm, tf;
    chain->SetBranchStatus("*", 0);
    for (auto n : {"bcid", "edep_mev", "time_mean_ns", "time_first_ns"}) chain->SetBranchStatus(n, 1);
    chain->SetBranchAddress("bcid", &b); chain->SetBranchAddress("edep_mev", &e);
    chain->SetBranchAddress("time_mean_ns", &tm); chain->SetBranchAddress("time_first_ns", &tf);
    for (Long64_t i = 0; i < chain->GetEntries(); ++i) {
      chain->GetEntry(i);
      hitE[b] += e; hitET[b] += e * tm;
      auto it = hitFirst.find(b);
      if (it == hitFirst.end() || tf < it->second) hitFirst[b] = tf;
    }
    std::printf("VERIFY hits_rows=%lld bcs_with_hits=%zu\n", chain->GetEntries(), hitE.size());
  }
  TFile out(overlayPath, "READ");
  auto* meta = out.Get<TTree>("overlay_metadata");
  double spacing; meta->SetBranchAddress("spacing_ns", &spacing); meta->GetEntry(0);
  auto* t = out.Get<TTree>("overlay");
  int target, offset, source; double e, tm, tf;
  t->SetBranchAddress("target_bcid", &target); t->SetBranchAddress("offset", &offset);
  t->SetBranchAddress("source_bcid", &source); t->SetBranchAddress("edep_mev", &e);
  t->SetBranchAddress("time_mean_ns", &tm); t->SetBranchAddress("time_first_ns", &tf);
  std::map<std::pair<int,int>, double> oE, oET, oFirst;
  long long badOffset = 0;
  for (Long64_t i = 0; i < t->GetEntries(); ++i) {
    t->GetEntry(i);
    if (source - target != offset) ++badOffset;
    auto k = std::make_pair(offset, source);
    oE[k] += e; oET[k] += e * (tm - offset * spacing);
    double f0 = tf - offset * spacing;
    auto it = oFirst.find(k);
    if (it == oFirst.end() || f0 < it->second) oFirst[k] = f0;
  }
  double worstE = 0, worstT = 0, worstF = 0; long long pairs = 0, missing = 0;
  for (auto& [k, v] : oE) {
    ++pairs;
    if (!hitE.count(k.second)) { ++missing; continue; }
    worstE = std::max(worstE, std::fabs(v - hitE[k.second]) / hitE[k.second]);
    worstT = std::max(worstT, std::fabs(oET[k] - hitET[k.second]) / std::fabs(hitET[k.second]));
    worstF = std::max(worstF, std::fabs(oFirst[k] - hitFirst[k.second]));
  }
  bool ok = badOffset == 0 && missing == 0 && worstE < 1e-9 && worstT < 1e-9 && worstF < 1e-9;
  std::printf("VERIFY overlay_rows=%lld pairs=%lld bad_offset=%lld missing=%lld "
              "max_rel_edep=%.3g max_rel_energy_time=%.3g max_abs_first_ns=%.3g\n",
              t->GetEntries(), pairs, badOffset, missing, worstE, worstT, worstF);
  std::printf("VERIFY_RESULT=%s\n", ok ? "PASS" : "FAIL");
}
