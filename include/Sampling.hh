#ifndef PYTHIAGEANT_SAMPLING_HH
#define PYTHIAGEANT_SAMPLING_HH

#include <string>
#include <vector>

namespace pg {

// LAr e Tile são o barril. EMEC (com o presampler do end-cap), HEC e FCal
// são os calorímetros do end-cap (lacuna 8, Ciclo 19); cada um tem
// constante de calibração própria.
enum class Subdetector : int {
  LAr = 0,
  Tile = 1,
  EMEC = 2,
  HEC = 3,
  FCal = 4,
};

// Cylinder: camadas empilhadas em raio a partir de rMinMm, com meia altura
// zHalfLengthMm centrada em zCenterMm (o barril). Disk: camadas empilhadas
// em z a partir de zFrontMm, entre rMinMm e rOuterMm, repetidas no lado
// negativo por reflexão (o end-cap).
enum class SamplingShape : int {
  Cylinder = 0,
  Disk = 1,
};

enum class SamplingId : int {
  PSB = 0,
  EMB1 = 1,
  EMB2 = 2,
  EMB3 = 3,
  TileCal1 = 4,
  TileCal2 = 5,
  TileCal3 = 6,
  TileExt1 = 7,
  TileExt2 = 8,
  TileExt3 = 9,
};

struct Sampling {
  int id;
  std::string name;
  Subdetector subdetector;
  std::string absorberMaterial;
  std::string activeMaterial;
  int layers;
  double absorberThicknessMm;
  double activeThicknessMm;
  double rMinMm;
  double zHalfLengthMm;
  double zCenterMm;
  double deltaEta;
  double deltaPhi;
  double maxAbsEta;
  // Segmentação em |eta| de minAbsEta a maxAbsEta em cada lado. Zero, o
  // barril, mantém a segmentação contínua de -maxAbsEta a maxAbsEta.
  double minAbsEta = 0.0;
  SamplingShape shape = SamplingShape::Cylinder;
  double rOuterMm = 0.0;
  double zFrontMm = 0.0;

  double LayerThicknessMm() const {
    return absorberThicknessMm + activeThicknessMm;
  }

  double RMaxMm() const {
    if (shape == SamplingShape::Disk) {
      return rOuterMm;
    }
    return rMinMm + layers * LayerThicknessMm();
  }

  // Face de trás de um disco, em |z|.
  double ZBackMm() const { return zFrontMm + layers * LayerThicknessMm(); }
};

std::vector<Sampling> MakeBarrelSamplings();
std::string SamplingName(int id);

}  // namespace pg

#endif
