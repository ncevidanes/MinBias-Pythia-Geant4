#include "DetectorConstruction.hh"

#include "CalorimeterSD.hh"
#include "EndcapGeometry.hh"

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

#include <cstdio>
#include <map>
#include <stdexcept>
#include <string>
#include <utility>

namespace pg {
namespace {

// Absorvedor do EMEC como uma mistura só, por massa, de chumbo, aço inox e
// prepreg nas espessuras da roda. O prepreg (fibra de vidro com epóxi) é
// aproximado por G4_GLASS_PLATE; ele pesa cerca de 0,5% do X0 do período.
G4Material* EmecAbsorberMaterial(const std::string& name,
                                 const EmecWheelParameters& wheel) {
  if (auto* existing = G4Material::GetMaterial(name, false)) {
    return existing;
  }
  auto* nist = G4NistManager::Instance();
  auto* lead = nist->FindOrBuildMaterial("G4_Pb", true);
  auto* steel = nist->FindOrBuildMaterial("G4_STAINLESS-STEEL", true);
  auto* prepreg = nist->FindOrBuildMaterial("G4_GLASS_PLATE", true);
  const double leadMass = lead->GetDensity() * wheel.leadMm;
  const double steelMass = steel->GetDensity() * wheel.steelMm;
  const double prepregMass = prepreg->GetDensity() * wheel.prepregMm;
  const double totalMass = leadMass + steelMass + prepregMass;
  auto* material = new G4Material(
      name, totalMass / wheel.AbsorberThicknessMm(), 3);
  material->AddMaterial(lead, leadMass / totalMass);
  material->AddMaterial(steel, steelMass / totalMass);
  material->AddMaterial(prepreg, prepregMass / totalMass);
  return material;
}

}  // namespace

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
    if (sampling.shape == SamplingShape::Cylinder &&
        sampling.rMinMm < Configuration::kCalorimeterInnerRadiusMm) {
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

  if (configuration_.endcapCalorimeters) {
    ConstructEndcap(worldLogical);
  }

  return worldPhysical;
}

void DetectorConstruction::ConstructEndcap(G4LogicalVolume* worldLogical) {
  auto* nist = G4NistManager::Instance();
  auto* lar = nist->FindOrBuildMaterial("G4_lAr", true);
  auto* outerAbsorber =
      EmecAbsorberMaterial("PG_EMEC_OuterAbsorber", EmecOuterWheel());
  auto* innerAbsorber =
      EmecAbsorberMaterial("PG_EMEC_InnerAbsorber", EmecInnerWheel());

  const EmecRadiationLengths x0{outerAbsorber->GetRadlen() / mm,
                                innerAbsorber->GetRadlen() / mm,
                                lar->GetRadlen() / mm};
  G4cout << "EMEC: X0 do absorvedor = " << x0.outerAbsorberMm
         << " mm (roda externa), " << x0.innerAbsorberMm
         << " mm (interna); X0 do LAr = " << x0.larMm << " mm" << G4endl;

  auto* copper = nist->FindOrBuildMaterial("G4_Cu", true);
  auto* polyimide = nist->FindOrBuildMaterial("G4_KAPTON", true);

  std::vector<EndcapSlab> slabs = BuildPresamplerSlabs();
  const std::vector<EndcapSlab> emec = BuildEmecSlabs(x0);
  slabs.insert(slabs.end(), emec.begin(), emec.end());
  const std::vector<EndcapSlab> hec = BuildHecSlabs();
  slabs.insert(slabs.end(), hec.begin(), hec.end());

  std::map<int, SensitiveGroup> groups;
  for (const Sampling& sampling : MakeEndcapSamplings()) {
    groups.emplace(sampling.id, SensitiveGroup{sampling, {}});
  }

  for (const EndcapSlab& slab : slabs) {
    char tag[64];
    std::snprintf(tag, sizeof(tag), "_W%d_R%02d_P%03d_%s",
                  static_cast<int>(slab.wheel), slab.ring, slab.period,
                  slab.active      ? "Active"
                  : slab.electrode ? "Electrode"
                                   : "Absorber");
    const std::string name = SamplingName(slab.samplingId) + tag;
    G4Material* material = lar;
    if (slab.electrode) {
      material = polyimide;
    } else if (!slab.active) {
      const bool hecSlab = slab.wheel == EndcapWheel::HecFront ||
                           slab.wheel == EndcapWheel::HecRear;
      if (hecSlab) {
        material = copper;
      } else {
        material = slab.wheel == EndcapWheel::EmecInner ? innerAbsorber
                                                        : outerAbsorber;
      }
    }
    const double halfZ = 0.5 * (slab.zBackMm - slab.zFrontMm);
    const double centerZ = 0.5 * (slab.zBackMm + slab.zFrontMm);
    auto* solid = new G4Tubs(name + "_Solid", slab.rMinMm * mm,
                             slab.rMaxMm * mm, halfZ * mm, 0.0, 360.0 * deg);
    auto* logical = new G4LogicalVolume(solid, material, name + "_Logical");
    for (const double sign : {-1.0, 1.0}) {
      new G4PVPlacement(nullptr, G4ThreeVector(0.0, 0.0, sign * centerZ * mm),
                        logical,
                        name + (sign < 0.0 ? "_C_Physical" : "_A_Physical"),
                        worldLogical, false, sign < 0.0 ? 0 : 1,
                        configuration_.checkOverlaps);
    }
    if (slab.active) {
      groups.at(slab.samplingId).logicalVolumes.push_back(logical);
    }
  }

  for (auto& [id, group] : groups) {
    G4cout << "End-cap: " << group.sampling.name << " com "
           << group.logicalVolumes.size() << " volumes ativos por lado"
           << G4endl;
    sensitiveGroups_.push_back(std::move(group));
  }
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
