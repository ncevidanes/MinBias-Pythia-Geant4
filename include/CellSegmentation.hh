#ifndef PYTHIAGEANT_CELLSEGMENTATION_HH
#define PYTHIAGEANT_CELLSEGMENTATION_HH

#include "Sampling.hh"

#include <cstdint>
#include <optional>
#include <vector>

namespace pg {

using CellId = std::uint64_t;

// 5 bits de amostrador (os mais altos), 1 de lado, 10 de eta e 8 de phi. O
// campo do amostrador passou de 4 para 5 bits no PR 19.2, crescendo para
// cima: os cell_id do barril mantêm o valor.
constexpr int kPackedCellIdBits = 24;
constexpr CellId kMaxPackedCellId =
    (CellId{1} << kPackedCellIdBits) - CellId{1};

struct CellAddress {
  int sampling = -1;
  int side = 0;
  int etaIndex = -1;
  int phiIndex = -1;

  bool operator==(const CellAddress& other) const;
};

struct CellGeometry {
  CellAddress address;
  CellId cellId = 0;
  double etaMin = 0.0;
  double etaMax = 0.0;
  double phiMin = 0.0;
  double phiMax = 0.0;
  double etaCenter = 0.0;
  double phiCenter = 0.0;
};

std::optional<double> NormalizePhi(double phi);
std::optional<CellId> EncodeCellId(const CellAddress& address);
std::optional<CellAddress> DecodeCellId(CellId cellId);

class CellSegmentation {
 public:
  explicit CellSegmentation(Sampling sampling);

  const Sampling& Definition() const { return sampling_; }
  int NumberEtaBins() const { return numberEtaBins_; }
  // Com faixas de granularidade, o maior número de divisões em phi; um
  // índice de phi além da faixa da célula não é endereçável.
  int NumberPhiBins() const { return numberPhiBins_; }

  std::optional<CellGeometry> Locate(double eta, double phi) const;
  std::optional<CellGeometry> Describe(const CellAddress& address) const;

 private:
  // Faixa de |eta| com granularidade própria e o primeiro índice de eta
  // dela.
  struct Band {
    double minAbsEta = 0.0;
    double maxAbsEta = 0.0;
    double deltaEta = 0.0;
    double deltaPhi = 0.0;
    int etaBins = 0;
    int phiBins = 0;
    int firstEtaIndex = 0;
  };

  bool IsBanded() const { return !bands_.empty(); }
  const Band* BandOfIndex(int etaIndex) const;
  // Faixa em eta de uma célula da segmentação contínua (sem |eta| mínimo);
  // falso se o lado não combina com o índice.
  bool DescribeContinuousEta(const CellAddress& address, double* etaMinOut,
                             double* etaMaxOut) const;

  Sampling sampling_;
  std::vector<Band> bands_;
  int numberEtaBins_ = 0;
  int numberPhiBins_ = 0;
};

}  // namespace pg

#endif
