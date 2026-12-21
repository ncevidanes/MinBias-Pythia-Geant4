#ifndef PYTHIAGEANT_ENDCAPGEOMETRY_HH
#define PYTHIAGEANT_ENDCAPGEOMETRY_HH

#include <vector>

namespace pg {

// Geometria do presampler do end-cap e do EMEC (PR 19.3) e do HEC
// (PR 19.4), sem Geant4: uma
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

// HEC (PR 19.4). Duas rodas de placas de cobre com gaps de 8,5 mm (JINST
// 3 S08003, seção 5.3.2.1, p. 126; figura 5.15, p. 127). Frente em
// z = 4262 mm (TDR, tabela 8-1, p. 280); as rodas ficam a 40,5 mm uma da
// outra (1818 - 816,5 - 961, figura 5.15).
constexpr double kHecZFrontMm = 4262.0;
constexpr double kHecROuterMm = 2030.0;
// Raio interno das nove primeiras placas da roda da frente (a placa da
// frente e as oito seguintes) e das demais.
constexpr double kHecRInnerNarrowMm = 372.0;
constexpr double kHecRInnerMm = 475.0;
constexpr int kHecNarrowPlates = 9;
constexpr double kHecWheelSpacingMm = 40.5;
constexpr double kHecGapMm = 8.5;
// Três eletrodos dividem o gap em quatro zonas de LAr de 1,8 mm (JINST,
// p. 126). O modelo põe duas zonas de cada lado de uma folha única de
// poliimida com a espessura que sobra, 8,5 - 4 x 1,8 = 1,3 mm (dedução;
// decisão do responsável, 2026-12-20).
constexpr double kHecLArHalfMm = 3.6;
constexpr double kHecElectrodeMm = kHecGapMm - 2.0 * kHecLArHalfMm;

struct HecWheelParameters {
  double zFrontMm;
  double frontPlateMm;
  double plateMm;
  int gaps;
  // Gaps da primeira seção de leitura da roda; os demais são da segunda.
  int firstSectionGaps;
  int firstSamplingId;

  double DepthMm() const {
    return frontPlateMm + gaps * (kHecGapMm + plateMm);
  }
  // Fim em z da primeira seção: a placa da frente e firstSectionGaps pares
  // de gap e placa.
  double SectionBoundaryZMm() const {
    return zFrontMm + frontPlateMm + firstSectionGaps * (kHecGapMm + plateMm);
  }
};

// Roda da frente: placa da frente de 12,5 mm e 24 placas de 25 mm; seções
// de 8 e 16 gaps (JINST, figura 5.15; TDR, seção 8.2, p. 281). Roda de
// trás: placa da frente de 25 mm e 16 placas de 50 mm; seções de 8 e 8
// gaps (dedução registrada em geometria-fontes.md).
constexpr HecWheelParameters kHecFrontWheel{kHecZFrontMm, 12.5, 25.0, 24, 8,
                                            14};
constexpr HecWheelParameters kHecRearWheel{
    kHecZFrontMm + 12.5 + 24 * (kHecGapMm + 25.0) + kHecWheelSpacingMm, 25.0,
    50.0, 16, 8, 16};

enum class EndcapWheel : int {
  Presampler = 0,
  EmecOuter = 1,
  EmecInner = 2,
  HecFront = 3,
  HecRear = 4,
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
  // Folha de poliimida no meio do gap do HEC (passiva).
  bool electrode = false;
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
// Placas de cobre, LAr e eletrodos das duas rodas do HEC. ring numera a
// parte do gap: 0 e 2 são o LAr, 1 é o eletrodo; period é o número do gap
// (1 a N) ou, nas placas, o da placa (0 é a placa da frente).
std::vector<EndcapSlab> BuildHecSlabs();

}  // namespace pg

#endif
