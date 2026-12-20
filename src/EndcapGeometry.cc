#include "EndcapGeometry.hh"

#include "Sampling.hh"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>
#include <vector>

namespace pg {
namespace {

// Fatia mais fina que isto, depois do corte pelas linhas de eta, não é
// criada.
constexpr double kMinimumSlabWidthMm = 0.1;

// Fronteiras em profundidade, em X0 da pilha modelada, sem o criostato à
// frente (TDR, seção 7.1, p. 226): na roda externa, EMEC1 até 6 X0 e EMEC2
// até 24 X0; na interna, a primeira camada até 24 X0. A terceira camada só
// existe de |eta| = 1,5 a 2,5 (JINST 3 S08003, tabela 1.3, p. 9).
constexpr double kOuterFirstBoundaryX0 = 6.0;
constexpr double kOuterSecondBoundaryX0 = 24.0;
constexpr double kInnerBoundaryX0 = 24.0;
constexpr double kThirdLayerMinAbsEta = 1.5;

int OuterWheelSampling(const double depthX0, const bool hasThirdLayer) {
  if (depthX0 < kOuterFirstBoundaryX0) {
    return static_cast<int>(SamplingId::EMEC1);
  }
  if (depthX0 < kOuterSecondBoundaryX0 || !hasThirdLayer) {
    return static_cast<int>(SamplingId::EMEC2);
  }
  return static_cast<int>(SamplingId::EMEC3);
}

int InnerWheelSampling(const double depthX0) {
  return depthX0 < kInnerBoundaryX0 ? static_cast<int>(SamplingId::EMEC1)
                                    : static_cast<int>(SamplingId::EMEC2);
}

// Anéis da roda entre rLow e rHigh, com a largura da roda; o último é mais
// estreito se a faixa não for múltipla da largura.
std::vector<std::pair<double, double>> Rings(const double rLow,
                                             const double rHigh,
                                             const double width) {
  std::vector<std::pair<double, double>> rings;
  const int count =
      static_cast<int>(std::ceil((rHigh - rLow - kMinimumSlabWidthMm) / width));
  for (int i = 0; i < count; ++i) {
    const double inner = rLow + i * width;
    rings.emplace_back(inner, std::min(inner + width, rHigh));
  }
  return rings;
}

void AppendWheel(const EndcapWheel wheel, const EmecWheelParameters& params,
                 const double absorberX0Mm, const double larX0Mm,
                 std::vector<EndcapSlab>* slabs) {
  const double zFront = kEmecZFrontMm;
  const double zBack = kEmecZFrontMm + kEmecDepthMm;
  const bool outer = wheel == EndcapWheel::EmecOuter;

  // Faixa de raios dos anéis: a roda externa vai da linha de eta = 2,5 na
  // face da frente ao raio externo; a interna, da linha de eta = 3,2 na
  // frente à linha de eta = 2,5 atrás.
  const double ringLow =
      outer ? EtaLineRadiusMm(kEmecWheelBoundaryEta, zFront)
            : EtaLineRadiusMm(kEmecInnerEdgeEta, zFront);
  const double ringHigh =
      outer ? kEmecROuterMm : EtaLineRadiusMm(kEmecWheelBoundaryEta, zBack);

  const double absorber = params.AbsorberThicknessMm();
  int ringIndex = 0;
  for (const auto& [ringInner, ringOuter] :
       Rings(ringLow, ringHigh, params.ringWidthMm)) {
    const double rMid = 0.5 * (ringInner + ringOuter);
    const double gap = EmecGapMm(params, rMid);
    const double lar = 2.0 * gap;
    const double period = absorber + lar;
    const int periods = static_cast<int>(std::floor(kEmecDepthMm / period));

    // X0 de um período ao longo da linha projetiva pelo meio do anel, no
    // meio da profundidade.
    const double zMid = zFront + 0.5 * kEmecDepthMm;
    const double cosTheta = zMid / std::hypot(zMid, rMid);
    const double periodX0 =
        (absorber / absorberX0Mm + lar / larX0Mm) / cosTheta;
    const bool hasThirdLayer =
        std::asinh(zMid / rMid) >= kThirdLayerMinAbsEta;

    for (int p = 0; p < periods; ++p) {
      const double depthX0 = (p + 0.5) * periodX0;
      const int samplingId = outer ? OuterWheelSampling(depthX0, hasThirdLayer)
                                   : InnerWheelSampling(depthX0);
      const double periodFront = zFront + p * period;
      const double boundaries[3] = {periodFront, periodFront + absorber,
                                    periodFront + period};
      for (int part = 0; part < 2; ++part) {
        const double sliceFront = boundaries[part];
        const double sliceBack = boundaries[part + 1];
        // Corte pelas linhas de eta, do lado de dentro de cada uma: o raio
        // mínimo é o da linha na face de trás da fatia, e o máximo da roda
        // interna é o da linha de eta = 2,5 na face da frente. As duas rodas
        // não se sobrepõem.
        const double rMin = std::max(
            ringInner,
            outer ? EtaLineRadiusMm(kEmecWheelBoundaryEta, sliceBack)
                  : EtaLineRadiusMm(kEmecInnerEdgeEta, sliceBack));
        const double rMax = std::min(
            ringOuter,
            outer ? kEmecROuterMm
                  : EtaLineRadiusMm(kEmecWheelBoundaryEta, sliceFront));
        if (rMax - rMin < kMinimumSlabWidthMm) {
          continue;
        }
        EndcapSlab slab;
        slab.samplingId = samplingId;
        slab.wheel = wheel;
        slab.ring = ringIndex;
        slab.period = p;
        slab.active = part == 1;
        slab.zFrontMm = sliceFront;
        slab.zBackMm = sliceBack;
        slab.rMinMm = rMin;
        slab.rMaxMm = rMax;
        slabs->push_back(slab);
      }
    }
    ++ringIndex;
  }
}

}  // namespace

// Roda externa: chumbo de 1,7 mm (JINST 3 S08003, seção 5.2.1, p. 113),
// duas folhas de aço de 0,2 mm (idem) e duas de prepreg de 0,15 mm (TDR,
// seção 7.1, p. 225); gap de 0,9 mm na borda de eta = 2,5 a 2,7 mm na borda
// externa (TDR, seção 7.1, p. 226).
EmecWheelParameters EmecOuterWheel() {
  return {1.7,
          0.4,
          0.3,
          0.9,
          2.7,
          kEmecWheelBoundaryEta,
          kEmecROuterMm,
          kEmecOuterRingWidthMm};
}

// Roda interna: chumbo de 2,2 mm (mesmas fontes), gap de 1,5 mm na borda de
// eta = 3,2 a 2,7 mm na borda de eta = 2,5 (TDR, seção 7.1, p. 226).
EmecWheelParameters EmecInnerWheel() {
  return {2.2,
          0.4,
          0.3,
          1.5,
          2.7,
          kEmecInnerEdgeEta,
          EtaLineRadiusMm(kEmecWheelBoundaryEta, kEmecZFrontMm),
          kEmecInnerRingWidthMm};
}

double EtaLineRadiusMm(const double eta, const double zMm) {
  return zMm / std::sinh(eta);
}

double EmecGapMm(const EmecWheelParameters& wheel, const double rMm) {
  const double rInner = EtaLineRadiusMm(wheel.innerEdgeEta, kEmecZFrontMm);
  const double rOuter = wheel.outerEdgeRadiusMm;
  const double fraction = (rMm - rInner) / (rOuter - rInner);
  const double gap = wheel.gapAtInnerEdgeMm +
                     fraction * (wheel.gapAtOuterEdgeMm - wheel.gapAtInnerEdgeMm);
  return std::clamp(gap, wheel.gapAtInnerEdgeMm, wheel.gapAtOuterEdgeMm);
}

std::vector<EndcapSlab> BuildPresamplerSlabs() {
  std::vector<EndcapSlab> slabs;
  for (const Sampling& sampling : MakeEndcapSamplings()) {
    if (sampling.id != static_cast<int>(SamplingId::PSE)) {
      continue;
    }
    EndcapSlab slab;
    slab.samplingId = sampling.id;
    slab.wheel = EndcapWheel::Presampler;
    slab.active = true;
    slab.zFrontMm = sampling.zFrontMm;
    slab.zBackMm = sampling.ZBackMm();
    slab.rMinMm = sampling.rMinMm;
    slab.rMaxMm = sampling.rOuterMm;
    slabs.push_back(slab);
  }
  return slabs;
}

std::vector<EndcapSlab> BuildEmecSlabs(const EmecRadiationLengths& x0) {
  if (!(x0.outerAbsorberMm > 0.0) || !(x0.innerAbsorberMm > 0.0) ||
      !(x0.larMm > 0.0)) {
    throw std::invalid_argument("EMEC radiation lengths must be positive");
  }
  std::vector<EndcapSlab> slabs;
  AppendWheel(EndcapWheel::EmecOuter, EmecOuterWheel(), x0.outerAbsorberMm,
              x0.larMm, &slabs);
  AppendWheel(EndcapWheel::EmecInner, EmecInnerWheel(), x0.innerAbsorberMm,
              x0.larMm, &slabs);
  return slabs;
}

namespace {

void AppendHecWheel(const EndcapWheel wheel, const HecWheelParameters& params,
                    std::vector<EndcapSlab>* slabs) {
  const int secondSamplingId = params.firstSamplingId + 1;
  double z = params.zFrontMm;
  for (int plate = 0; plate <= params.gaps; ++plate) {
    // Placa: a da frente (0) antes do gap 1; a placa k vem depois do gap k
    // e leva o amostrador dele; a da frente leva o do gap 1.
    const int ownGap = std::max(plate, 1);
    const int samplingId = ownGap <= params.firstSectionGaps
                               ? params.firstSamplingId
                               : secondSamplingId;
    const bool narrow =
        wheel == EndcapWheel::HecFront && plate < kHecNarrowPlates;
    const double plateThickness =
        plate == 0 ? params.frontPlateMm : params.plateMm;

    if (plate > 0) {
      // Gap "plate" antes da placa de mesmo número. O raio interno é o da
      // placa de trás: os gaps 1 a 8 da roda da frente ficam entre placas
      // de 372 mm (dedução).
      const int gap = plate;
      const double gapRMin = narrow ? kHecRInnerNarrowMm : kHecRInnerMm;
      const double parts[3] = {kHecLArHalfMm, kHecElectrodeMm, kHecLArHalfMm};
      for (int part = 0; part < 3; ++part) {
        EndcapSlab slab;
        slab.samplingId = samplingId;
        slab.wheel = wheel;
        slab.ring = part;
        slab.period = gap;
        slab.active = part != 1;
        slab.electrode = part == 1;
        slab.zFrontMm = z;
        slab.zBackMm = z + parts[part];
        slab.rMinMm = gapRMin;
        slab.rMaxMm = kHecROuterMm;
        slabs->push_back(slab);
        z = slab.zBackMm;
      }
    }

    EndcapSlab slab;
    slab.samplingId = samplingId;
    slab.wheel = wheel;
    slab.ring = 0;
    slab.period = plate;
    slab.active = false;
    slab.zFrontMm = z;
    slab.zBackMm = z + plateThickness;
    slab.rMinMm = narrow ? kHecRInnerNarrowMm : kHecRInnerMm;
    slab.rMaxMm = kHecROuterMm;
    slabs->push_back(slab);
    z = slab.zBackMm;
  }
}

}  // namespace

std::vector<EndcapSlab> BuildHecSlabs() {
  std::vector<EndcapSlab> slabs;
  AppendHecWheel(EndcapWheel::HecFront, kHecFrontWheel, &slabs);
  AppendHecWheel(EndcapWheel::HecRear, kHecRearWheel, &slabs);
  return slabs;
}

}  // namespace pg
