#include "ActionInitialization.hh"

#include "EventAction.hh"
#include "PrimaryGeneratorAction.hh"
#include "RunAction.hh"
#include "SteppingAction.hh"
#include "TrackingAction.hh"

#include <utility>

namespace pg {

ActionInitialization::ActionInitialization(Configuration configuration)
    : configuration_(std::move(configuration)) {}

void ActionInitialization::BuildForMaster() const {
  SetUserAction(new RunAction(configuration_));
}

void ActionInitialization::Build() const {
  SetUserAction(new RunAction(configuration_));
  SetUserAction(new PrimaryGeneratorAction(configuration_));
  SetUserAction(new EventAction(configuration_));
  SetUserAction(new TrackingAction());
  // Só com o solenoide: sem campo, nenhuma ação de passo é registrada.
  if (configuration_.HasSolenoid()) {
    SetUserAction(new SteppingAction(configuration_));
  }
}

}  // namespace pg
