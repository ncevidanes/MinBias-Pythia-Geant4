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
//   root -l -b -q 'scripts/cells_bcs.C("lista.txt", "mapa.csv",
//                                      "saida.root", "commit_da_ferramenta")'
//
// Soma por bunch crossing e mapa de células (lacuna 4, Ciclo 18). lista.txt
// traz os arquivos de uma produção, um por linha, que já passaram em
// check_blocks.C; mapa.csv é a saída de build/cell_map. Escreve:
//
// - a árvore cells, uma linha por (bcid, célula) com depósito: os subeventos
//   do BC são somados; edep_mev é a soma, time_mean_ns a média de
//   time_mean_ns ponderada pela energia, time_first_ns o mínimo e n_hits o
//   número de hits somados. cell_id é inteiro. As linhas saem ordenadas por
//   bcid e cell_id;
// - a árvore cell_map, uma linha por célula endereçável pela segmentação,
//   com a coluna instrumented;
// - a árvore cells_metadata, com as entradas e as contagens.
//
// Cada hit precisa ter cell_id inteiro, presente no mapa, e os mesmos
// subdetector, sampling, side, eta_index e phi_index do mapa; senão a
// ferramenta falha sem saída. Hits em células não instrumentadas são
// contados. A última linha é CELLS_RESULT=PASS ou CELLS_RESULT=FAIL.

namespace {

struct MapCell {
  int subdetector = 0;
  int sampling = 0;
  int side = 0;
  int etaIndex = 0;
  int phiIndex = 0;
  double etaMin = 0.0;
  double etaMax = 0.0;
  double phiMin = 0.0;
  double phiMax = 0.0;
  double etaCenter = 0.0;
  double phiCenter = 0.0;
  bool instrumented = false;
};

struct Sum {
  double edep = 0.0;
  double energyTime = 0.0;
  double timeFirst = 0.0;
  int hits = 0;
};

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
  Double_t edep = 0.0;
  Double_t timeMean = 0.0;
  Double_t timeFirst = 0.0;
};

constexpr double kMaxCellId = 16777215.0;  // 2^24 - 1, kMaxPackedCellId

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
  std::cout << "CELLS_RESULT=FAIL\n";
  return 1;
}

bool ReadMap(const char* path, std::map<ULong64_t, MapCell>& cells,
             std::string& error) {
  std::ifstream input(path);
  if (!input) {
    error = std::string("mapa não pôde ser lido: ") + path;
    return false;
  }
  const std::string header =
      "cell_id,subdetector,sampling,side,eta_index,phi_index,eta_min,"
      "eta_max,phi_min,phi_max,eta_center,phi_center,instrumented";
  std::string line;
  if (!std::getline(input, line) || line != header) {
    error = "cabeçalho do mapa inesperado";
    return false;
  }
  long long number = 1;
  while (std::getline(input, line)) {
    ++number;
    std::istringstream fields(line);
    std::string field;
    std::vector<std::string> values;
    while (std::getline(fields, field, ',')) {
      values.push_back(field);
    }
    if (values.size() != 13) {
      error = "linha " + std::to_string(number) + " do mapa malformada";
      return false;
    }
    try {
      std::size_t used = 0;
      const ULong64_t id = std::stoull(values[0], &used);
      if (used != values[0].size()) {
        throw std::invalid_argument("cell_id");
      }
      MapCell cell;
      cell.subdetector = std::stoi(values[1]);
      cell.sampling = std::stoi(values[2]);
      cell.side = std::stoi(values[3]);
      cell.etaIndex = std::stoi(values[4]);
      cell.phiIndex = std::stoi(values[5]);
      cell.etaMin = std::stod(values[6]);
      cell.etaMax = std::stod(values[7]);
      cell.phiMin = std::stod(values[8]);
      cell.phiMax = std::stod(values[9]);
      cell.etaCenter = std::stod(values[10]);
      cell.phiCenter = std::stod(values[11]);
      if (values[12] != "0" && values[12] != "1") {
        throw std::invalid_argument("instrumented");
      }
      cell.instrumented = values[12] == "1";
      if (!cells.emplace(id, cell).second) {
        error = "cell_id repetido no mapa: " + values[0];
        return false;
      }
    } catch (const std::exception&) {
      error = "linha " + std::to_string(number) + " do mapa inválida";
      return false;
    }
  }
  if (cells.empty()) {
    error = "mapa vazio";
    return false;
  }
  return true;
}

}  // namespace

int cells_bcs(const char* listFile, const char* mapFile,
              const char* outputFile, const char* toolCommit) {
  std::map<ULong64_t, MapCell> cellMap;
  {
    std::string error;
    if (!ReadMap(mapFile, cellMap, error)) {
      return Fail(error);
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
          "phi_index", "edep_mev", "time_mean_ns", "time_first_ns"}) {
      hits.SetBranchStatus(name, true);
    }
    hits.SetBranchAddress("cell_id", &input.cellId);
    hits.SetBranchAddress("subdetector", &input.subdetector);
    hits.SetBranchAddress("sampling", &input.sampling);
    hits.SetBranchAddress("side", &input.side);
    hits.SetBranchAddress("eta_index", &input.etaIndex);
    hits.SetBranchAddress("phi_index", &input.phiIndex);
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
  auto discard = [&](const std::string& message) {
    output->Close();
    std::remove(temporary.c_str());
    return Fail(message);
  };

  Int_t bcid = 0;
  ULong64_t cellId = 0;
  Int_t subdetector = 0;
  Int_t sampling = 0;
  Int_t side = 0;
  Int_t etaIndex = 0;
  Int_t phiIndex = 0;
  Double_t edep = 0.0;
  Double_t timeMean = 0.0;
  Double_t timeFirst = 0.0;
  Int_t hitCount = 0;
  auto* cells = new TTree("cells", "Depósitos por bunch crossing e célula");
  cells->Branch("bcid", &bcid);
  cells->Branch("cell_id", &cellId);
  cells->Branch("subdetector", &subdetector);
  cells->Branch("sampling", &sampling);
  cells->Branch("side", &side);
  cells->Branch("eta_index", &etaIndex);
  cells->Branch("phi_index", &phiIndex);
  cells->Branch("edep_mev", &edep);
  cells->Branch("time_mean_ns", &timeMean);
  cells->Branch("time_first_ns", &timeFirst);
  cells->Branch("n_hits", &hitCount);

  long long hitsRead = 0;
  long long hitsUninstrumented = 0;
  long long bcsWithDeposit = 0;
  for (const int current : bcids) {
    const auto found = index.find(current);
    if (found == index.end()) {
      continue;  // BC sem depósito
    }
    std::map<ULong64_t, Sum> sums;
    for (const Range& range : found->second) {
      Input& input = inputs[range.file];
      for (Long64_t entry = range.first; entry <= range.last; ++entry) {
        input.hits->GetEntry(entry);
        ++hitsRead;
        const double raw = input.cellId;
        if (!(raw >= 0.0 && raw <= kMaxCellId && std::floor(raw) == raw)) {
          return discard("cell_id não inteiro ou fora da faixa em " +
                         input.path + ", entrada " + std::to_string(entry));
        }
        const auto id = static_cast<ULong64_t>(raw);
        const auto mapped = cellMap.find(id);
        if (mapped == cellMap.end()) {
          return discard("cell_id ausente do mapa: " + std::to_string(id));
        }
        const MapCell& cell = mapped->second;
        if (cell.subdetector != input.subdetector ||
            cell.sampling != input.sampling || cell.side != input.side ||
            cell.etaIndex != input.etaIndex ||
            cell.phiIndex != input.phiIndex) {
          return discard("índices do hit diferem do mapa no cell_id " +
                         std::to_string(id));
        }
        if (!cell.instrumented) {
          ++hitsUninstrumented;
        }
        auto [it, inserted] = sums.try_emplace(id);
        Sum& sum = it->second;
        if (inserted || input.timeFirst < sum.timeFirst) {
          sum.timeFirst = input.timeFirst;
        }
        sum.edep += input.edep;
        sum.energyTime += input.edep * input.timeMean;
        ++sum.hits;
      }
    }
    ++bcsWithDeposit;
    bcid = current;
    for (const auto& [id, sum] : sums) {
      const MapCell& cell = cellMap.at(id);
      cellId = id;
      subdetector = cell.subdetector;
      sampling = cell.sampling;
      side = cell.side;
      etaIndex = cell.etaIndex;
      phiIndex = cell.phiIndex;
      edep = sum.edep;
      timeMean = sum.energyTime / sum.edep;
      timeFirst = sum.timeFirst;
      hitCount = sum.hits;
      cells->Fill();
    }
  }

  ULong64_t mapId = 0;
  MapCell mapCell;
  Bool_t instrumented = false;
  auto* mapTree = new TTree("cell_map", "Células endereçáveis pela segmentação");
  mapTree->Branch("cell_id", &mapId);
  mapTree->Branch("subdetector", &mapCell.subdetector);
  mapTree->Branch("sampling", &mapCell.sampling);
  mapTree->Branch("side", &mapCell.side);
  mapTree->Branch("eta_index", &mapCell.etaIndex);
  mapTree->Branch("phi_index", &mapCell.phiIndex);
  mapTree->Branch("eta_min", &mapCell.etaMin);
  mapTree->Branch("eta_max", &mapCell.etaMax);
  mapTree->Branch("phi_min", &mapCell.phiMin);
  mapTree->Branch("phi_max", &mapCell.phiMax);
  mapTree->Branch("eta_center", &mapCell.etaCenter);
  mapTree->Branch("phi_center", &mapCell.phiCenter);
  mapTree->Branch("instrumented", &instrumented);
  long long instrumentedCount = 0;
  for (const auto& [id, cell] : cellMap) {
    mapId = id;
    mapCell = cell;
    instrumented = cell.instrumented;
    instrumentedCount += cell.instrumented ? 1 : 0;
    mapTree->Fill();
  }

  std::string inputFiles;
  for (const Input& input : inputs) {
    inputFiles += (inputFiles.empty() ? "" : "\n") + input.path;
  }
  std::string inputCommitValue = inputCommit;
  std::string toolCommitValue = toolCommit;
  Int_t schemaVersion = 1;
  Int_t firstInput = firstBcid;
  Int_t lastInput = lastBcid;
  Long64_t bcsValue = static_cast<Long64_t>(bcids.size());
  Long64_t bcsWithDepositValue = bcsWithDeposit;
  Long64_t hitsValue = hitsRead;
  Long64_t uninstrumentedValue = hitsUninstrumented;
  Long64_t mapCellsValue = static_cast<Long64_t>(cellMap.size());
  Long64_t instrumentedValue = instrumentedCount;
  auto* metadata = new TTree("cells_metadata", "Parâmetros da soma por BC");
  metadata->Branch("cells_schema_version", &schemaVersion);
  metadata->Branch("input_first_bcid", &firstInput);
  metadata->Branch("input_last_bcid", &lastInput);
  metadata->Branch("bcs", &bcsValue);
  metadata->Branch("bcs_with_deposit", &bcsWithDepositValue);
  metadata->Branch("hits_read", &hitsValue);
  metadata->Branch("hits_in_uninstrumented_cells", &uninstrumentedValue);
  metadata->Branch("map_cells", &mapCellsValue);
  metadata->Branch("map_instrumented_cells", &instrumentedValue);
  metadata->Branch("input_git_commit", &inputCommitValue);
  metadata->Branch("tool_git_commit", &toolCommitValue);
  metadata->Branch("input_files", &inputFiles);
  metadata->Fill();

  const Long64_t rows = cells->GetEntries();
  output->Write();
  output->Close();
  if (std::rename(temporary.c_str(), outputFile) != 0) {
    return Fail(std::string("não foi possível renomear para ") + outputFile);
  }

  std::cout << "CELLS_INPUT bcid=" << firstBcid << ".." << lastBcid
            << " files=" << inputs.size() << " hits=" << hitsRead << '\n'
            << "CELLS_OUTPUT rows=" << rows
            << " bcs_with_deposit=" << bcsWithDeposit << '\n'
            << "CELLS_MAP cells=" << cellMap.size()
            << " instrumented=" << instrumentedCount
            << " hits_in_uninstrumented=" << hitsUninstrumented << '\n';
  std::cout << "CELLS_RESULT=PASS\n";
  return 0;
}
