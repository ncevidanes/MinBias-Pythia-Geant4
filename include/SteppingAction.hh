#ifndef PYTHIAGEANT_STEPPINGACTION_HH
#define PYTHIAGEANT_STEPPINGACTION_HH

#include "Configuration.hh"

#include "G4UserSteppingAction.hh"

namespace pg {

// Corte de tempo no campo (Configuration::KillsInField). Registrada só com o
// solenoide ligado; conta as partículas mortas e a energia cinética delas no
// EventState, para o log do BC.
class SteppingAction final : public G4UserSteppingAction {
 public:
  explicit SteppingAction(Configuration configuration);

  void UserSteppingAction(const G4Step* step) override;

 private:
  Configuration configuration_;
};

}  // namespace pg

#endif
