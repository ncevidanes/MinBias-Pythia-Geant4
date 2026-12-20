// SPDX-License-Identifier: GPL-3.0-only
//
// Varredura de material (PR 19.3): espessura em X0 e em lambda de cada
// amostrador ao longo de retas que saem da origem com eta fixo.
//
// Monta a geometria com o DetectorConstruction do simulador e anda pelas
// retas com o G4Navigator, sem física. Os passos são somados pelo prefixo
// do nome do volume físico até o primeiro "_", que é o nome do amostrador
// (PSB, EMB1, EMEC1, ...). Os volumes de vácuo ficam de fora.
//
// Uso: material_scan --config arquivo.conf --eta e1[,e2,...] --output
//      arquivo.csv [--phi phi]
// Saída: CSV, uma linha por (eta, amostrador). A saída padrão fica com as
// mensagens do Geant4. A checagem de sobreposições é desligada aqui; ela é
// feita na simulação.

#include "Configuration.hh"
#include "DetectorConstruction.hh"

#include "G4GeometryManager.hh"
#include "G4LogicalVolume.hh"
#include "G4Material.hh"
#include "G4Navigator.hh"
#include "G4SystemOfUnits.hh"
#include "G4ThreeVector.hh"
#include "G4VPhysicalVolume.hh"
#include "G4ios.hh"

#include <cmath>
#include <cstdio>
#include <exception>
#include <fstream>
#include <iostream>
#include <map>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

struct Totals {
  double lengthMm = 0.0;
  double radiationLengths = 0.0;
  double interactionLengths = 0.0;
};

std::vector<double> ParseList(const std::string& text) {
  std::vector<double> values;
  std::stringstream stream(text);
  std::string item;
  while (std::getline(stream, item, ',')) {
    values.push_back(std::stod(item));
  }
  return values;
}

std::string GroupName(const G4VPhysicalVolume* volume) {
  const std::string name = volume->GetName();
  return name.substr(0, name.find('_'));
}

std::map<std::string, Totals> Scan(G4Navigator* navigator, const double eta,
                                   const double phi) {
  const double theta = 2.0 * std::atan(std::exp(-eta));
  const G4ThreeVector direction(std::sin(theta) * std::cos(phi),
                                std::sin(theta) * std::sin(phi),
                                std::cos(theta));
  G4ThreeVector position(0.0, 0.0, 0.0);
  std::map<std::string, Totals> totals;

  navigator->ResetStackAndState();
  G4VPhysicalVolume* volume =
      navigator->LocateGlobalPointAndSetup(position, &direction, false, false);
  // Limite de segurança: nenhuma reta atravessa tantos volumes.
  for (int steps = 0; volume != nullptr && steps < 1000000; ++steps) {
    double safety = 0.0;
    const double step =
        navigator->ComputeStep(position, direction, kInfinity, safety);
    if (step == kInfinity || step < 0.0) {
      break;
    }
    const G4Material* material = volume->GetLogicalVolume()->GetMaterial();
    if (material->GetName() != "G4_Galactic") {
      Totals& entry = totals[GroupName(volume)];
      entry.lengthMm += step / mm;
      entry.radiationLengths += step / material->GetRadlen();
      entry.interactionLengths += step / material->GetNuclearInterLength();
    }
    position += step * direction;
    navigator->SetGeometricallyLimitedStep();
    volume =
        navigator->LocateGlobalPointAndSetup(position, &direction, true, false);
  }
  return totals;
}

}  // namespace

int main(int argc, char** argv) {
  try {
    std::string config;
    std::string outputPath;
    std::vector<double> etas;
    double phi = 0.3;
    for (int i = 1; i + 1 < argc; i += 2) {
      const std::string key = argv[i];
      const std::string value = argv[i + 1];
      if (key == "--config") {
        config = value;
      } else if (key == "--eta") {
        etas = ParseList(value);
      } else if (key == "--output") {
        outputPath = value;
      } else if (key == "--phi") {
        phi = std::stod(value);
      } else {
        throw std::runtime_error("opção desconhecida: " + key);
      }
    }
    if (config.empty() || etas.empty() || outputPath.empty() ||
        argc % 2 == 0) {
      std::cerr << "Uso: material_scan --config arquivo.conf --eta e1[,e2,...]"
                   " --output arquivo.csv [--phi phi]\n";
      return 2;
    }

    pg::Configuration configuration = pg::Configuration::Load(config);
    configuration.checkOverlaps = false;
    pg::DetectorConstruction detector(configuration);
    G4VPhysicalVolume* world = detector.Construct();
    G4GeometryManager::GetInstance()->CloseGeometry(true, false, world);

    G4Navigator navigator;
    navigator.SetWorldVolume(world);

    std::ofstream output(outputPath);
    if (!output) {
      throw std::runtime_error("não foi possível gravar " + outputPath);
    }
    output << "eta,phi,sampling,length_mm,x0,lambda\n";
    char line[256];
    for (const double eta : etas) {
      for (const auto& [group, entry] : Scan(&navigator, eta, phi)) {
        std::snprintf(line, sizeof(line), "%.6g,%.6g,%s,%.6f,%.6f,%.6f\n", eta,
                      phi, group.c_str(), entry.lengthMm,
                      entry.radiationLengths, entry.interactionLengths);
        output << line;
      }
    }
    G4GeometryManager::GetInstance()->OpenGeometry(world);
    return output ? 0 : 1;
  } catch (const std::exception& error) {
    std::cerr << "Erro: " << error.what() << '\n';
    return 1;
  }
}
