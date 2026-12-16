#include <TFile.h>
#include <TTree.h>

#include <cmath>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <map>
#include <memory>
#include <sstream>
#include <string>

// Uso:
//   root -l -b -q 'scripts/apply_calibration.C("entrada.root", "saida.root",
//                  "tabela.csv", "sha256_da_tabela", "commit_da_ferramenta")'
//
// Aplica as constantes de calibração (lacuna 5, Ciclo 17) a um arquivo de
// produção (árvore hits) ou a uma saída de minbias overlay (árvore overlay).
// A saída é um ROOT novo com:
//
// - a mesma árvore, com todas as colunas, mais edep_calibrated_mev =
//   edep_mev vezes a constante do subdetector da linha;
// - a árvore de metadados correspondente (metadata ou overlay_metadata),
//   copiada sem mudança;
// - calibration_metadata, com as constantes usadas, a escala de cada uma, a
//   tabela, o hash dela, o arquivo de entrada e o commit da ferramenta.
//
// A tabela é um CSV com comentários "#" e o cabeçalho
// subdetector,scale,constant,stat_uncertainty; precisa ter uma linha para o
// subdetector 0 (LAr) e uma para o 1 (Tile), com constante finita e
// positiva. A entrada não muda. A última linha é CALIBRATION_RESULT=PASS ou
// CALIBRATION_RESULT=FAIL.

namespace {

struct Constant {
  std::string scale;
  double value = 0.0;
  double uncertainty = 0.0;
};

int Fail(const std::string& message) {
  std::cerr << "[FAIL] " << message << '\n';
  std::cout << "CALIBRATION_RESULT=FAIL\n";
  return 1;
}

bool ReadTable(const char* path, std::map<int, Constant>& constants,
               std::string& error) {
  std::ifstream input(path);
  if (!input) {
    error = std::string("tabela não pôde ser lida: ") + path;
    return false;
  }
  std::string line;
  bool header = false;
  int number = 0;
  while (std::getline(input, line)) {
    ++number;
    if (line.empty() || line[0] == '#') {
      continue;
    }
    if (!header) {
      if (line != "subdetector,scale,constant,stat_uncertainty") {
        error = "cabeçalho da tabela inesperado: " + line;
        return false;
      }
      header = true;
      continue;
    }
    std::istringstream fields(line);
    std::string id, scale, value, uncertainty, extra;
    if (!std::getline(fields, id, ',') || !std::getline(fields, scale, ',') ||
        !std::getline(fields, value, ',') ||
        !std::getline(fields, uncertainty, ',') ||
        std::getline(fields, extra, ',')) {
      error = "linha " + std::to_string(number) + " da tabela malformada";
      return false;
    }
    Constant constant;
    int subdetector = -1;
    try {
      std::size_t used = 0;
      subdetector = std::stoi(id, &used);
      if (used != id.size()) throw std::invalid_argument(id);
      constant.value = std::stod(value, &used);
      if (used != value.size()) throw std::invalid_argument(value);
      constant.uncertainty = std::stod(uncertainty, &used);
      if (used != uncertainty.size()) throw std::invalid_argument(uncertainty);
    } catch (const std::exception&) {
      error = "linha " + std::to_string(number) + " da tabela com número inválido";
      return false;
    }
    constant.scale = scale;
    if (subdetector != 0 && subdetector != 1) {
      error = "subdetector desconhecido na tabela: " + id;
      return false;
    }
    if (!std::isfinite(constant.value) || constant.value <= 0.0 ||
        !std::isfinite(constant.uncertainty) || constant.uncertainty < 0.0) {
      error = "constante inválida para o subdetector " + id;
      return false;
    }
    if (!constants.emplace(subdetector, constant).second) {
      error = "subdetector repetido na tabela: " + id;
      return false;
    }
  }
  if (constants.size() != 2) {
    error = "a tabela precisa ter os subdetectores 0 e 1";
    return false;
  }
  return true;
}

}  // namespace

int apply_calibration(const char* inputPath, const char* outputPath,
                      const char* tablePath, const char* tableSha256,
                      const char* toolCommit) {
  std::map<int, Constant> constants;
  std::string error;
  if (!ReadTable(tablePath, constants, error)) {
    return Fail(error);
  }

  std::unique_ptr<TFile> input(TFile::Open(inputPath, "READ"));
  if (!input || input->IsZombie()) {
    return Fail(std::string("não pôde ser aberto: ") + inputPath);
  }
  auto* hits = input->Get<TTree>("hits");
  auto* overlay = input->Get<TTree>("overlay");
  if ((hits == nullptr) == (overlay == nullptr)) {
    return Fail("a entrada precisa ter exatamente uma das árvores hits ou overlay");
  }
  TTree* source = hits != nullptr ? hits : overlay;
  const char* metadataName = hits != nullptr ? "metadata" : "overlay_metadata";
  auto* sourceMetadata = input->Get<TTree>(metadataName);
  if (sourceMetadata == nullptr) {
    return Fail(std::string("árvore ausente: ") + metadataName);
  }
  if (source->GetBranch("edep_calibrated_mev") != nullptr) {
    return Fail("a entrada já está calibrada");
  }
  if (std::ifstream(outputPath).good()) {
    return Fail(std::string("a saída já existe: ") + outputPath);
  }

  Int_t subdetector = 0;
  Double_t edep = 0.0;
  source->SetBranchAddress("subdetector", &subdetector);
  source->SetBranchAddress("edep_mev", &edep);

  const std::string temporary = std::string(outputPath) + ".partial";
  std::unique_ptr<TFile> output(TFile::Open(temporary.c_str(), "CREATE"));
  if (!output || output->IsZombie()) {
    return Fail("saída não pôde ser criada: " + temporary);
  }
  TTree* calibrated = source->CloneTree(0);
  Double_t calibratedEdep = 0.0;
  calibrated->Branch("edep_calibrated_mev", &calibratedEdep);
  double sumByDetector[2] = {0.0, 0.0};
  double sumCalibrated[2] = {0.0, 0.0};
  const Long64_t entries = source->GetEntries();
  for (Long64_t entry = 0; entry < entries; ++entry) {
    source->GetEntry(entry);
    const auto found = constants.find(subdetector);
    if (found == constants.end()) {
      output->Close();
      std::remove(temporary.c_str());
      return Fail("subdetector sem constante: " + std::to_string(subdetector));
    }
    calibratedEdep = edep * found->second.value;
    sumByDetector[subdetector] += edep;
    sumCalibrated[subdetector] += calibratedEdep;
    calibrated->Fill();
  }
  TTree* metadataCopy = sourceMetadata->CloneTree(-1, "fast");

  std::string inputValue = inputPath;
  std::string tableValue = tablePath;
  std::string hashValue = tableSha256;
  std::string commitValue = toolCommit;
  std::string treeValue = source->GetName();
  std::string larScale = constants[0].scale;
  std::string tileScale = constants[1].scale;
  Double_t larConstant = constants[0].value;
  Double_t larUncertainty = constants[0].uncertainty;
  Double_t tileConstant = constants[1].value;
  Double_t tileUncertainty = constants[1].uncertainty;
  auto* info = new TTree("calibration_metadata", "Constantes aplicadas");
  info->Branch("calibrated_tree", &treeValue);
  info->Branch("lar_scale", &larScale);
  info->Branch("lar_constant", &larConstant);
  info->Branch("lar_stat_uncertainty", &larUncertainty);
  info->Branch("tile_scale", &tileScale);
  info->Branch("tile_constant", &tileConstant);
  info->Branch("tile_stat_uncertainty", &tileUncertainty);
  info->Branch("table_file", &tableValue);
  info->Branch("table_sha256", &hashValue);
  info->Branch("input_file", &inputValue);
  info->Branch("tool_git_commit", &commitValue);
  info->Fill();

  calibrated->Write();
  metadataCopy->Write();
  info->Write();
  output->Close();
  if (std::rename(temporary.c_str(), outputPath) != 0) {
    return Fail(std::string("não foi possível renomear para ") + outputPath);
  }

  std::printf("CALIBRATION_INPUT tree=%s rows=%lld\n", treeValue.c_str(),
              entries);
  std::printf("CALIBRATION_LAR scale=%s constant=%.9g visible_mev=%.9g "
              "calibrated_mev=%.9g\n",
              larScale.c_str(), larConstant, sumByDetector[0], sumCalibrated[0]);
  std::printf("CALIBRATION_TILE scale=%s constant=%.9g visible_mev=%.9g "
              "calibrated_mev=%.9g\n",
              tileScale.c_str(), tileConstant, sumByDetector[1],
              sumCalibrated[1]);
  std::printf("CALIBRATION_RESULT=PASS\n");
  return 0;
}
