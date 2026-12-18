#include "DetectorConstruction.hh"

#include "CalorimeterSD.hh"

#include "G4AutoDelete.hh"
#include "G4Material.hh"
#include "G4ios.hh"
#include "G4FieldManager.hh"
#include "G4LogicalVolume.hh"
#include "G4NistManager.hh"
#include "G4PVPlacement.hh"
#include "G4SDManager.hh"
#include "G4SystemOfUnits.hh"
#include "G4ThreeVector.hh"
#include "G4Tubs.hh"
#include "G4UniformMagField.hh"
#include "G4VisAttributes.hh"

#include <stdexcept>
#include <string>
#include <utility>

namespace pg {

DetectorConstruction::DetectorConstruction(Configuration configuration)
    : configuration_(std::move(configuration)) {}

G4VPhysicalVolume* DetectorConstruction::Construct() {
  sensitiveGroups_.clear();

  auto* nist = G4NistManager::Instance();
  auto* vacuum = nist->FindOrBuildMaterial("G4_Galactic");

  auto* worldSolid = new G4Tubs(
      "WorldSolid", 0.0, Configuration::kWorldRadiusMm * mm,
      Configuration::kWorldHalfLengthMm * mm, 0.0, 360.0 * deg);
  auto* worldLogical =
      new G4LogicalVolume(worldSolid, vacuum, "WorldLogical");
  worldLogical->SetVisAttributes(G4VisAttributes::GetInvisible());

  auto* worldPhysical =
      new G4PVPlacement(nullptr, {}, worldLogical, "WorldPhysical", nullptr,
                        false, 0, configuration_.checkOverlaps);

  const std::vector<Sampling> samplings = MakeBarrelSamplings();
  for (const Sampling& sampling : samplings) {
    if (sampling.rMinMm < Configuration::kCalorimeterInnerRadiusMm) {
      throw std::runtime_error(
          "Amostrador " + sampling.name +
          " começa antes do raio usado na validação de campo e material");
    }
  }

  solenoidLogical_ = nullptr;
  if (configuration_.HasSolenoid()) {
    auto* solenoidSolid = new G4Tubs(
        "SolenoidSolid", 0.0, configuration_.solenoidRadiusMm * mm,
        configuration_.solenoidHalfLengthMm * mm, 0.0, 360.0 * deg);
    solenoidLogical_ =
        new G4LogicalVolume(solenoidSolid, vacuum, "SolenoidLogical");
    solenoidLogical_->SetVisAttributes(G4VisAttributes::GetInvisible());
    new G4PVPlacement(nullptr, {}, solenoidLogical_, "SolenoidPhysical",
                      worldLogical, false, 0, configuration_.checkOverlaps);
    G4cout << "Corte de tempo no campo: partículas carregadas em volume com "
              "campo são mortas com tempo global > "
           << Configuration::kFieldMaxTimeNs << " ns" << G4endl;
  }

  if (configuration_.HasUpstreamMaterial()) {
    auto* material =
        nist->FindOrBuildMaterial(configuration_.upstreamMaterial, true);
    if (material == nullptr) {
      throw std::runtime_error("upstream_material desconhecido no NIST: " +
                               configuration_.upstreamMaterial);
    }
    const double inner = configuration_.upstreamInnerRadiusMm;
    G4cout << "Material à frente: " << configuration_.upstreamMaterial
           << ", X0 = " << material->GetRadlen() / mm
           << " mm, espessura = " << configuration_.upstreamThicknessMm
           << " mm = "
           << configuration_.upstreamThicknessMm * mm / material->GetRadlen()
           << " X0" << G4endl;
    auto* upstreamSolid =
        new G4Tubs("UpstreamSolid", inner * mm,
                   (inner + configuration_.upstreamThicknessMm) * mm,
                   configuration_.upstreamHalfLengthMm * mm, 0.0, 360.0 * deg);
    auto* upstreamLogical =
        new G4LogicalVolume(upstreamSolid, material, "UpstreamLogical");
    auto* mother = configuration_.UpstreamInsideSolenoid() ? solenoidLogical_
                                                           : worldLogical;
    new G4PVPlacement(nullptr, {}, upstreamLogical, "UpstreamPhysical",
                      mother, false, 0, configuration_.checkOverlaps);
  }

  for (const Sampling& sampling : samplings) {
    SensitiveGroup group{sampling, {}};
    auto* absorber =
        nist->FindOrBuildMaterial(sampling.absorberMaterial, true);
    auto* active = nist->FindOrBuildMaterial(sampling.activeMaterial, true);

    for (int layer = 0; layer < sampling.layers; ++layer) {
      const double layerInner =
          sampling.rMinMm + layer * sampling.LayerThicknessMm();
      const double absorberOuter =
          layerInner + sampling.absorberThicknessMm;
      const double activeOuter = absorberOuter + sampling.activeThicknessMm;
      const std::string suffix =
          sampling.name + "_L" + std::to_string(layer);

      if (sampling.absorberThicknessMm > 0.0) {
        auto* absorberSolid =
            new G4Tubs(suffix + "_AbsorberSolid", layerInner * mm,
                       absorberOuter * mm, sampling.zHalfLengthMm * mm, 0.0,
                       360.0 * deg);
        auto* absorberLogical = new G4LogicalVolume(
            absorberSolid, absorber, suffix + "_AbsorberLogical");
        new G4PVPlacement(
            nullptr, G4ThreeVector(0.0, 0.0, sampling.zCenterMm * mm),
            absorberLogical, suffix + "_AbsorberPhysical", worldLogical,
            false, layer, configuration_.checkOverlaps);
      }

      auto* activeSolid =
          new G4Tubs(suffix + "_ActiveSolid", absorberOuter * mm,
                     activeOuter * mm, sampling.zHalfLengthMm * mm, 0.0,
                     360.0 * deg);
      auto* activeLogical =
          new G4LogicalVolume(activeSolid, active, suffix + "_ActiveLogical");
      new G4PVPlacement(
          nullptr, G4ThreeVector(0.0, 0.0, sampling.zCenterMm * mm),
          activeLogical, suffix + "_ActivePhysical", worldLogical, false,
          layer, configuration_.checkOverlaps);

      group.logicalVolumes.push_back(activeLogical);
    }

    sensitiveGroups_.push_back(std::move(group));
  }

  return worldPhysical;
}

void DetectorConstruction::ConstructSDandField() {
  auto* manager = G4SDManager::GetSDMpointer();

  for (const SensitiveGroup& group : sensitiveGroups_) {
    const std::string detectorName = "SD_" + group.sampling.name;
    auto* sensitiveDetector =
        new CalorimeterSD(detectorName, group.sampling, configuration_);
    manager->AddNewDetector(sensitiveDetector);
    for (auto* logicalVolume : group.logicalVolumes) {
      SetSensitiveDetector(logicalVolume, sensitiveDetector);
    }
  }

  // Campo axial uniforme só dentro do volume do solenoide e dos seus
  // filhos. ConstructSDandField roda em cada thread; o campo e o
  // gerenciador são da thread. O gerenciador se registra no
  // G4FieldManagerStore, que o apaga no fim; registrá-lo também no
  // G4AutoDelete apagaria duas vezes.
  if (solenoidLogical_ != nullptr) {
    auto* field = new G4UniformMagField(
        G4ThreeVector(0.0, 0.0, configuration_.solenoidFieldTesla * tesla));
    auto* fieldManager = new G4FieldManager();
    fieldManager->SetDetectorField(field);
    fieldManager->CreateChordFinder(field);
    solenoidLogical_->SetFieldManager(fieldManager, true);
    G4AutoDelete::Register(field);
  }
}

}  // namespace pg
