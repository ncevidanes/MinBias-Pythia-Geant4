#include "SteppingAction.hh"

#include "EventState.hh"

#include "G4LogicalVolume.hh"
#include "G4Step.hh"
#include "G4StepPoint.hh"
#include "G4SystemOfUnits.hh"
#include "G4Track.hh"
#include "G4VPhysicalVolume.hh"

#include <utility>

namespace pg {

SteppingAction::SteppingAction(Configuration configuration)
    : configuration_(std::move(configuration)) {}

void SteppingAction::UserSteppingAction(const G4Step* step) {
  G4Track* track = step->GetTrack();
  const G4VPhysicalVolume* volume = step->GetPreStepPoint()->GetPhysicalVolume();
  const bool volumeHasField =
      volume != nullptr &&
      volume->GetLogicalVolume()->GetFieldManager() != nullptr;
  if (!configuration_.KillsInField(volumeHasField,
                                   track->GetDefinition()->GetPDGCharge(),
                                   track->GetGlobalTime() / ns)) {
    return;
  }
  EventState& state = EventState::Instance();
  ++state.fieldTimeCutTracks;
  state.fieldTimeCutEnergyMeV += track->GetKineticEnergy() / MeV;
  track->SetTrackStatus(fStopAndKill);
}

}  // namespace pg
