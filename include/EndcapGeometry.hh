#ifndef PYTHIAGEANT_ENDCAPGEOMETRY_HH
#define PYTHIAGEANT_ENDCAPGEOMETRY_HH

#include <vector>

namespace pg {

// Geometria do presampler do end-cap e do EMEC (PR 19.3), sem Geant4: uma
// lista de fatias planas em z, do lado positivo. DetectorConstruction põe
// cada fatia como um G4Tubs e reflete em z para o lado negativo. Valores e
// fontes em docs/cycle-19-end-cap/geometria-fontes.md.
//
// O EMEC é um disco de camadas planas (absorvedor e LAr) dividido em anéis
// em raio. O gap de LAr de cada anel segue a reta de gap contra raio da
// roda, e as fronteiras entre EMEC1, EMEC2 e EMEC3 ficam, em cada anel, na
// profundidade que acumula a espessura em X0 da fonte.

// Envelope do volume ativo do EMEC (TDR, CERN/LHCC 96-41, seção 7.1,
// p. 224).
constexpr double kEmecZFrontMm = 3704.0;
constexpr double kEmecDepthMm = 510.0;
constexpr double kEmecROuterMm = 2034.0;
constexpr double kEmecWheelBoundaryEta = 2.5;
constexpr double kEmecInnerEdgeEta = 3.2;
// Largura dos anéis (escolha do PR 19.3, não da fonte).
constexpr double kEmecOuterRingWidthMm = 100.0;
constexpr double kEmecInnerRingWidthMm = 40.0;

enum class EndcapWheel : int {
  Presampler = 0,
  EmecOuter = 1,
  EmecInner = 2,
};

// Composição de um período do EMEC: absorvedor (chumbo entre folhas de aço
// e de prepreg, como uma mistura só) e dois gaps de LAr, um de cada lado do
// eletrodo, que não é modelado.
struct EmecWheelParameters {
  double leadMm;
  double steelMm;
  double prepregMm;
  // Gap de LAr de um lado do eletrodo, nas bordas da roda na face da
  // frente.
  double gapAtInnerEdgeMm;
  double gapAtOuterEdgeMm;
  double innerEdgeEta;
  double outerEdgeRadiusMm;
  double ringWidthMm;

  double AbsorberThicknessMm() const {
    return leadMm + steelMm + prepregMm;
  }
};

EmecWheelParameters EmecOuterWheel();
EmecWheelParameters EmecInnerWheel();

// Comprimentos de radiação dos materiais do EMEC, em mm, tirados do
// Geant4 por DetectorConstruction (ou nominais, nos testes).
struct EmecRadiationLengths {
  double outerAbsorberMm;
  double innerAbsorberMm;
  double larMm;
};

struct EndcapSlab {
  int samplingId = -1;
  EndcapWheel wheel = EndcapWheel::Presampler;
  int ring = 0;
  int period = 0;
  bool active = false;
  double zFrontMm = 0.0;
  double zBackMm = 0.0;
  double rMinMm = 0.0;
  double rMaxMm = 0.0;
};

// Raio da linha de pseudorrapidez eta na posição z.
double EtaLineRadiusMm(double eta, double zMm);

// Gap de LAr (um lado) da roda no raio r: reta entre as duas bordas da roda
// na face da frente, limitada aos dois valores da fonte.
double EmecGapMm(const EmecWheelParameters& wheel, double rMm);

std::vector<EndcapSlab> BuildPresamplerSlabs();
std::vector<EndcapSlab> BuildEmecSlabs(const EmecRadiationLengths& x0);

}  // namespace pg

#endif
