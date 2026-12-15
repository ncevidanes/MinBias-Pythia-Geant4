#include <TFile.h>
#include <TLeaf.h>
#include <TLeafC.h>
#include <TTree.h>

#include <cmath>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <map>
#include <memory>
#include <set>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

// Uso:
//   root -l -b -q 'scripts/overlay_bcs.C("lista.txt", "saida.root",
//                                        "antes", "depois", "espacamento_ns",
//                                        "commit_da_ferramenta")'
//
// Overlay offline de pile-up fora do tempo (lacuna 1, Ciclo 17). lista.txt
// traz os arquivos de uma produção, um por linha, que já passaram em
// check_blocks.C. Para cada BC alvo n com n - antes e n + depois dentro da
// produção, escreve na árvore overlay os depósitos dos BCs m = n + offset,
// offset de -antes a +depois:
//
// - os subeventos de m são somados por célula;
// - edep_mev é a soma; time_mean_ns é a média ponderada pela energia de
//   time_mean_ns dos hits, e time_first_ns o mínimo de time_first_ns, ambos
//   somados a offset * espacamento_ns, ou seja, medidos no relógio do BC
//   alvo;
// - as linhas saem ordenadas por target_bcid, offset e cell_id.
//
// BCs alvo cuja janela sai da produção não são escritos. A árvore
// overlay_metadata guarda os parâmetros, as entradas e as contagens. Lê os
// hits BC a BC e mantém na memória só os BCs da janela corrente. A última
// linha é OVERLAY_RESULT=PASS ou OVERLAY_RESULT=FAIL.

namespace {

struct Cell {
  int subdetector = 0;
  int sampling = 0;
  int side = 0;
  int etaIndex = 0;
  int phiIndex = 0;
  double etaCenter = 0.0;
  double phiCenter = 0.0;
  double edep = 0.0;
  double energyTime = 0.0;
  double timeFirst = 0.0;
};

using CellMap = std::map<double, Cell>;

struct Range {
  std::size_t file;
  Long64_t first;
  Long64_t last;  // inclusivo
};

struct Input {
  std::string path;
  std::unique_ptr<TFile> file;
  TTree* hits = nullptr;
  Int_t bcid = 0;
  Double_t cellId = 0.0;
  Int_t subdetector = 0;
  Int_t sampling = 0;
  Int_t side = 0;
  Int_t etaIndex = 0;
  Int_t phiIndex = 0;
  Double_t etaCenter = 0.0;
  Double_t phiCenter = 0.0;
  Double_t edep = 0.0;
  Double_t timeMean = 0.0;
  Double_t timeFirst = 0.0;
};

bool ParseInt(const char* text, int minimum, int& value) {
  std::istringstream input(text);
  input >> value;
  return input && input.eof() && value >= minimum;
}

std::string MetadataText(TFile& file, const char* name) {
  auto* tree = file.Get<TTree>("metadata");
  if (tree == nullptr || tree->GetEntries() != 1) {
    return "";
  }
  tree->GetEntry(0);
  TLeaf* leaf = tree->GetLeaf(name);
  if (auto* text = dynamic_cast<TLeafC*>(leaf)) {
    return text->GetValueString();
  }
  return "";
}

int Fail(const std::string& message) {
  std::cerr << "[FAIL] " << message << '\n';
  std::cout << "OVERLAY_RESULT=FAIL\n";
  return 1;
}

}  // namespace

int overlay_bcs(const char* listFile, const char* outputFile,
                const char* beforeText, const char* afterText,
                const char* spacingText, const char* toolCommit) {
  int before = 0;
  int after = 0;
  if (!ParseInt(beforeText, 0, before) || !ParseInt(afterText, 0, after)) {
    return Fail("antes e depois precisam ser inteiros não negativos");
  }
  double spacing = 0.0;
  {
    std::istringstream input(spacingText);
    input >> spacing;
    if (!input || !input.eof() || !std::isfinite(spacing) || spacing <= 0.0) {
      return Fail("o espaçamento precisa ser um número positivo");
    }
  }

  std::vector<Input> inputs;
  {
    std::ifstream list(listFile);
    if (!list) {
      return Fail(std::string("lista não pôde ser lida: ") + listFile);
    }
    std::string line;
    while (std::getline(list, line)) {
      if (line.empty()) {
        continue;
      }
      Input input;
      input.path = line;
      inputs.push_back(std::move(input));
    }
  }
  if (inputs.empty()) {
    return Fail("lista vazia");
  }

  // Índice: para cada BCID, os trechos contíguos de entradas de hits. Com
  // threads = 1 cada BC é um trecho só; com mais threads podem ser vários.
  std::map<int, std::vector<Range>> index;
  std::set<int> bcids;
  std::string inputCommit;
  for (std::size_t f = 0; f < inputs.size(); ++f) {
    Input& input = inputs[f];
    input.file.reset(TFile::Open(input.path.c_str(), "READ"));
    if (!input.file || input.file->IsZombie()) {
      return Fail("não pôde ser aberto: " + input.path);
    }
    const std::string commit = MetadataText(*input.file, "git_commit");
    if (f == 0) {
      inputCommit = commit;
    } else if (commit != inputCommit) {
      return Fail("git_commit difere entre as entradas: " + input.path);
    }
    auto* events = input.file->Get<TTree>("events");
    input.hits = input.file->Get<TTree>("hits");
    if (events == nullptr || input.hits == nullptr) {
      return Fail("events ou hits ausente em " + input.path);
    }
    Int_t eventBcid = 0;
    events->SetBranchStatus("*", false);
    events->SetBranchStatus("bcid", true);
    events->SetBranchAddress("bcid", &eventBcid);
    for (Long64_t entry = 0; entry < events->GetEntries(); ++entry) {
      events->GetEntry(entry);
      if (!bcids.insert(eventBcid).second) {
        return Fail("BCID repetido nas entradas: " +
                    std::to_string(eventBcid));
      }
    }

    TTree& hits = *input.hits;
    hits.SetBranchStatus("*", false);
    hits.SetBranchStatus("bcid", true);
    hits.SetBranchAddress("bcid", &input.bcid);
    const Long64_t entries = hits.GetEntries();
    for (Long64_t entry = 0; entry < entries; ++entry) {
      hits.GetEntry(entry);
      auto& ranges = index[input.bcid];
      if (!ranges.empty() && ranges.back().file == f &&
          ranges.back().last == entry - 1) {
        ranges.back().last = entry;
      } else {
        ranges.push_back({f, entry, entry});
      }
    }

    for (const char* name :
         {"bcid", "cell_id", "subdetector", "sampling", "side", "eta_index",
          "phi_index", "eta_center", "phi_center", "edep_mev",
          "time_mean_ns", "time_first_ns"}) {
      hits.SetBranchStatus(name, true);
    }
    hits.SetBranchAddress("cell_id", &input.cellId);
    hits.SetBranchAddress("subdetector", &input.subdetector);
    hits.SetBranchAddress("sampling", &input.sampling);
    hits.SetBranchAddress("side", &input.side);
    hits.SetBranchAddress("eta_index", &input.etaIndex);
    hits.SetBranchAddress("phi_index", &input.phiIndex);
    hits.SetBranchAddress("eta_center", &input.etaCenter);
    hits.SetBranchAddress("phi_center", &input.phiCenter);
    hits.SetBranchAddress("edep_mev", &input.edep);
    hits.SetBranchAddress("time_mean_ns", &input.timeMean);
    hits.SetBranchAddress("time_first_ns", &input.timeFirst);
  }

  const int firstBcid = *bcids.begin();
  const int lastBcid = *bcids.rbegin();
  if (static_cast<long long>(lastBcid) - firstBcid + 1 !=
      static_cast<long long>(bcids.size())) {
    return Fail("os BCIDs das entradas não são contíguos; rode "
                "minbias inspect --blocks");
  }
  for (const auto& [bcid, ranges] : index) {
    if (bcids.count(bcid) == 0) {
      return Fail("hits com BCID " + std::to_string(bcid) +
                  " fora dos events");
    }
  }

  auto load = [&](int bcid) {
    CellMap cells;
    const auto found = index.find(bcid);
    if (found == index.end()) {
      return cells;  // BC sem depósito
    }
    for (const Range& range : found->second) {
      Input& input = inputs[range.file];
      for (Long64_t entry = range.first; entry <= range.last; ++entry) {
        input.hits->GetEntry(entry);
        auto [it, inserted] = cells.try_emplace(input.cellId);
        Cell& cell = it->second;
        if (inserted) {
          cell.subdetector = input.subdetector;
          cell.sampling = input.sampling;
          cell.side = input.side;
          cell.etaIndex = input.etaIndex;
          cell.phiIndex = input.phiIndex;
          cell.etaCenter = input.etaCenter;
          cell.phiCenter = input.phiCenter;
          cell.timeFirst = input.timeFirst;
        } else if (input.timeFirst < cell.timeFirst) {
          cell.timeFirst = input.timeFirst;
        }
        cell.edep += input.edep;
        cell.energyTime += input.edep * input.timeMean;
      }
    }
    return cells;
  };

  const int firstTarget = firstBcid + before;
  const int lastTarget = lastBcid - after;
  if (firstTarget > lastTarget) {
    return Fail("a janela é maior que a produção; nenhum BC alvo possível");
  }

  if (std::ifstream(outputFile).good()) {
    return Fail(std::string("saída não pôde ser criada: ") + outputFile +
                " já existe");
  }
  const std::string temporary = std::string(outputFile) + ".partial";
  auto output = std::unique_ptr<TFile>(
      TFile::Open(temporary.c_str(), "CREATE"));
  if (!output || output->IsZombie()) {
    return Fail("saída não pôde ser criada: " + temporary);
  }

  Int_t targetBcid = 0;
  Int_t offset = 0;
  Int_t sourceBcid = 0;
  Double_t cellId = 0.0;
  Int_t subdetector = 0;
  Int_t sampling = 0;
  Int_t side = 0;
  Int_t etaIndex = 0;
  Int_t phiIndex = 0;
  Double_t etaCenter = 0.0;
  Double_t phiCenter = 0.0;
  Double_t edep = 0.0;
  Double_t timeMean = 0.0;
  Double_t timeFirst = 0.0;
  auto* overlay = new TTree("overlay", "Depósitos por célula, BC alvo e BC de origem");
  overlay->Branch("target_bcid", &targetBcid);
  overlay->Branch("offset", &offset);
  overlay->Branch("source_bcid", &sourceBcid);
  overlay->Branch("cell_id", &cellId);
  overlay->Branch("subdetector", &subdetector);
  overlay->Branch("sampling", &sampling);
  overlay->Branch("side", &side);
  overlay->Branch("eta_index", &etaIndex);
  overlay->Branch("phi_index", &phiIndex);
  overlay->Branch("eta_center", &etaCenter);
  overlay->Branch("phi_center", &phiCenter);
  overlay->Branch("edep_mev", &edep);
  overlay->Branch("time_mean_ns", &timeMean);
  overlay->Branch("time_first_ns", &timeFirst);

  std::map<int, CellMap> window;
  long long targets = 0;
  for (int target = firstTarget; target <= lastTarget; ++target) {
    while (!window.empty() && window.begin()->first < target - before) {
      window.erase(window.begin());
    }
    for (int source = target - before; source <= target + after; ++source) {
      if (window.count(source) == 0) {
        window.emplace(source, load(source));
      }
    }
    targetBcid = target;
    for (int source = target - before; source <= target + after; ++source) {
      sourceBcid = source;
      offset = source - target;
      const double shift = offset * spacing;
      for (const auto& [id, cell] : window.at(source)) {
        cellId = id;
        subdetector = cell.subdetector;
        sampling = cell.sampling;
        side = cell.side;
        etaIndex = cell.etaIndex;
        phiIndex = cell.phiIndex;
        etaCenter = cell.etaCenter;
        phiCenter = cell.phiCenter;
        edep = cell.edep;
        timeMean = cell.energyTime / cell.edep + shift;
        timeFirst = cell.timeFirst + shift;
        overlay->Fill();
      }
    }
    ++targets;
  }
  const long long omitted = static_cast<long long>(bcids.size()) - targets;

  std::string inputFiles;
  for (const Input& input : inputs) {
    inputFiles += (inputFiles.empty() ? "" : "\n") + input.path;
  }
  std::string inputCommitValue = inputCommit;
  std::string toolCommitValue = toolCommit;
  Int_t schemaVersion = 1;
  Int_t beforeValue = before;
  Int_t afterValue = after;
  Double_t spacingValue = spacing;
  Int_t firstInput = firstBcid;
  Int_t lastInput = lastBcid;
  Long64_t targetsValue = targets;
  Long64_t omittedValue = omitted;
  auto* metadata = new TTree("overlay_metadata", "Parâmetros do overlay");
  metadata->Branch("overlay_schema_version", &schemaVersion);
  metadata->Branch("bcs_before", &beforeValue);
  metadata->Branch("bcs_after", &afterValue);
  metadata->Branch("spacing_ns", &spacingValue);
  metadata->Branch("input_first_bcid", &firstInput);
  metadata->Branch("input_last_bcid", &lastInput);
  metadata->Branch("targets", &targetsValue);
  metadata->Branch("omitted_targets", &omittedValue);
  metadata->Branch("input_git_commit", &inputCommitValue);
  metadata->Branch("tool_git_commit", &toolCommitValue);
  metadata->Branch("input_files", &inputFiles);
  metadata->Fill();

  const Long64_t rows = overlay->GetEntries();
  output->Write();
  output->Close();
  if (std::rename(temporary.c_str(), outputFile) != 0) {
    return Fail(std::string("não foi possível renomear para ") + outputFile);
  }

  std::cout << "OVERLAY_INPUT bcid=" << firstBcid << ".." << lastBcid
            << " files=" << inputs.size() << '\n'
            << "OVERLAY_WINDOW before=" << before << " after=" << after
            << " spacing_ns=" << spacing << '\n'
            << "OVERLAY_TARGETS written=" << targets
            << " omitted=" << omitted << " rows=" << rows << '\n';
  std::cout << "OVERLAY_RESULT=PASS\n";
  return 0;
}
