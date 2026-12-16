#include <TFile.h>
#include <TLeaf.h>
#include <TLeafC.h>
#include <TTree.h>

#include <cstdio>
#include <map>
#include <memory>
#include <string>
#include <utility>

// Uso:
//   root -l -b -q 'scripts/calibration_response.C("arquivo.root")'
//
// Energia visível por evento, separada por subdetector (0 = LAr, 1 = Tile),
// para a medição das constantes de calibração (lacuna 5, Ciclo 17). Escreve
// uma linha por evento de events, inclusive os sem depósito:
//
//   RESPONSE_EVENT bcid=<n> lar_mev=<x> tile_mev=<y>
//
// precedida de uma linha RESPONSE_POINT com o modo do gerador, a partícula,
// a energia cinética, η, φ e o git_commit da metadata, e seguida de
// RESPONSE_RESULT=PASS events=<n> ou RESPONSE_RESULT=FAIL. Lê só bcid,
// subdetector e edep_mev de hits.

namespace {

std::string Leaf(TTree& tree, const char* name) {
  TLeaf* leaf = tree.GetLeaf(name);
  if (leaf == nullptr) {
    return "?";
  }
  if (auto* text = dynamic_cast<TLeafC*>(leaf)) {
    return text->GetValueString();
  }
  char buffer[64];
  std::snprintf(buffer, sizeof(buffer), "%.17g", leaf->GetValue());
  return buffer;
}

}  // namespace

int calibration_response(const char* path) {
  std::unique_ptr<TFile> file(TFile::Open(path, "READ"));
  if (!file || file->IsZombie()) {
    std::printf("[FAIL] não pôde ser aberto: %s\nRESPONSE_RESULT=FAIL\n", path);
    return 1;
  }
  auto* events = file->Get<TTree>("events");
  auto* hits = file->Get<TTree>("hits");
  if (events == nullptr || hits == nullptr) {
    std::printf("[FAIL] events ou hits ausente\nRESPONSE_RESULT=FAIL\n");
    return 1;
  }

  auto* metadata = file->Get<TTree>("metadata");
  if (metadata == nullptr || metadata->GetEntries() != 1) {
    std::printf("[FAIL] metadata ausente\nRESPONSE_RESULT=FAIL\n");
    return 1;
  }
  metadata->GetEntry(0);
  std::printf("RESPONSE_POINT mode=%s pdg=%s energy_gev=%s eta=%s phi=%s "
              "commit=%s\n",
              Leaf(*metadata, "generator_mode").c_str(),
              Leaf(*metadata, "single_particle_pdg").c_str(),
              Leaf(*metadata, "single_particle_kinetic_energy_gev").c_str(),
              Leaf(*metadata, "single_particle_eta").c_str(),
              Leaf(*metadata, "single_particle_phi").c_str(),
              Leaf(*metadata, "git_commit").c_str());

  std::map<int, std::pair<double, double>> sums;
  Int_t bcid = 0;
  events->SetBranchStatus("*", false);
  events->SetBranchStatus("bcid", true);
  events->SetBranchAddress("bcid", &bcid);
  for (Long64_t entry = 0; entry < events->GetEntries(); ++entry) {
    events->GetEntry(entry);
    if (!sums.emplace(bcid, std::make_pair(0.0, 0.0)).second) {
      std::printf("[FAIL] bcid repetido em events: %d\nRESPONSE_RESULT=FAIL\n",
                  bcid);
      return 1;
    }
  }

  Int_t hitBcid = 0;
  Int_t subdetector = 0;
  Double_t edep = 0.0;
  hits->SetBranchStatus("*", false);
  for (const char* name : {"bcid", "subdetector", "edep_mev"}) {
    hits->SetBranchStatus(name, true);
  }
  hits->SetBranchAddress("bcid", &hitBcid);
  hits->SetBranchAddress("subdetector", &subdetector);
  hits->SetBranchAddress("edep_mev", &edep);
  for (Long64_t entry = 0; entry < hits->GetEntries(); ++entry) {
    hits->GetEntry(entry);
    auto found = sums.find(hitBcid);
    if (found == sums.end()) {
      std::printf("[FAIL] hit com bcid %d fora de events\nRESPONSE_RESULT=FAIL\n",
                  hitBcid);
      return 1;
    }
    if (subdetector == 0) {
      found->second.first += edep;
    } else if (subdetector == 1) {
      found->second.second += edep;
    } else {
      std::printf("[FAIL] subdetector desconhecido: %d\nRESPONSE_RESULT=FAIL\n",
                  subdetector);
      return 1;
    }
  }

  for (const auto& [event, energy] : sums) {
    std::printf("RESPONSE_EVENT bcid=%d lar_mev=%.17g tile_mev=%.17g\n", event,
                energy.first, energy.second);
  }
  std::printf("RESPONSE_RESULT=PASS events=%zu\n", sums.size());
  return 0;
}
