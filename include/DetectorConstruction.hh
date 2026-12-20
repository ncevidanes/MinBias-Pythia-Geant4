#ifndef PYTHIAGEANT_DETECTORCONSTRUCTION_HH
#define PYTHIAGEANT_DETECTORCONSTRUCTION_HH

#include "Configuration.hh"
#include "Sampling.hh"

#include "G4VUserDetectorConstruction.hh"

#include <vector>

class G4LogicalVolume;
class G4Material;
class G4VPhysicalVolume;

namespace pg {

class DetectorConstruction final : public G4VUserDetectorConstruction {
 public:
  explicit DetectorConstruction(Configuration configuration);

  G4VPhysicalVolume* Construct() override;
  void ConstructSDandField() override;

 private:
  struct SensitiveGroup {
    Sampling sampling;
    std::vector<G4LogicalVolume*> logicalVolumes;
  };

  // Presampler do end-cap e EMEC, dos dois lados (PR 19.3).
  void ConstructEndcap(G4LogicalVolume* worldLogical);

  Configuration configuration_;
  std::vector<SensitiveGroup> sensitiveGroups_;
  // Volume de vácuo com o campo do solenoide; nulo sem solenoide.
  G4LogicalVolume* solenoidLogical_ = nullptr;
};

}  // namespace pg

#endif
