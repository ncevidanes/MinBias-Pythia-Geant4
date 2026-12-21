#include "CellSegmentation.hh"
#include "EndcapGeometry.hh"
#include "Sampling.hh"

#include <cmath>
#include <iostream>
#include <limits>
#include <map>
#include <set>
#include <stdexcept>
#include <vector>
#include <string>
#include <utility>

namespace {

constexpr double kPi = 3.14159265358979323846;

void Require(const bool condition, const std::string& message) {
  if (!condition) {
    throw std::runtime_error(message);
  }
}

void RequireNear(const double actual, const double expected,
                 const double tolerance, const std::string& message) {
  Require(std::abs(actual - expected) <= tolerance, message);
}

std::map<int, pg::Sampling> CanonicalSamplings() {
  std::map<int, pg::Sampling> result;
  for (const auto& sampling : pg::MakeBarrelSamplings()) {
    const auto [iterator, inserted] = result.emplace(sampling.id, sampling);
    if (!inserted) {
      const pg::Sampling& first = iterator->second;
      Require(first.subdetector == sampling.subdetector,
              "Repeated sampling ID changed subdetector");
      RequireNear(first.deltaEta, sampling.deltaEta, 1.0e-15,
                  "Repeated sampling ID changed deltaEta");
      RequireNear(first.deltaPhi, sampling.deltaPhi, 1.0e-15,
                  "Repeated sampling ID changed deltaPhi");
      RequireNear(first.maxAbsEta, sampling.maxAbsEta, 1.0e-15,
                  "Repeated sampling ID changed maxAbsEta");
    }
  }
  return result;
}

void CheckBinTable(const std::map<int, pg::Sampling>& samplings) {
  const std::map<int, std::pair<int, int>> expected{
      {static_cast<int>(pg::SamplingId::PSB), {128, 64}},
      {static_cast<int>(pg::SamplingId::EMB1), {1024, 64}},
      {static_cast<int>(pg::SamplingId::EMB2), {128, 256}},
      {static_cast<int>(pg::SamplingId::EMB3), {64, 256}},
      {static_cast<int>(pg::SamplingId::TileCal1), {34, 64}},
      {static_cast<int>(pg::SamplingId::TileCal2), {34, 64}},
      {static_cast<int>(pg::SamplingId::TileCal3), {17, 64}},
      {static_cast<int>(pg::SamplingId::TileExt1), {36, 64}},
      {static_cast<int>(pg::SamplingId::TileExt2), {36, 64}},
      {static_cast<int>(pg::SamplingId::TileExt3), {18, 64}},
  };

  Require(samplings.size() == expected.size(),
          "Unexpected number of logical samplings");
  for (const auto& [id, binCounts] : expected) {
    const pg::CellSegmentation segmentation(samplings.at(id));
    Require(segmentation.NumberEtaBins() == binCounts.first,
            "Unexpected eta bin count for sampling " + std::to_string(id));
    Require(segmentation.NumberPhiBins() == binCounts.second,
            "Unexpected phi bin count for sampling " + std::to_string(id));
  }
}

void CheckEveryCellIsUnique(
    const std::map<int, pg::Sampling>& samplings) {
  std::set<pg::CellId> ids;

  for (const auto& [id, sampling] : samplings) {
    const pg::CellSegmentation segmentation(sampling);
    for (int etaIndex = 0;
         etaIndex < segmentation.NumberEtaBins(); ++etaIndex) {
      for (const int side : {-1, 1}) {
        for (int phiIndex = 0;
             phiIndex < segmentation.NumberPhiBins(); ++phiIndex) {
          const pg::CellAddress address{id, side, etaIndex, phiIndex};
          const auto cell = segmentation.Describe(address);
          if (!cell.has_value()) {
            continue;
          }

          Require(cell->etaMin < cell->etaCenter &&
                      cell->etaCenter < cell->etaMax,
                  "Eta center lies outside cell bounds");
          Require(cell->phiMin < cell->phiCenter &&
                      cell->phiCenter < cell->phiMax,
                  "Phi center lies outside cell bounds");
          Require(cell->phiCenter >= -kPi && cell->phiCenter < kPi,
                  "Phi center is outside the canonical interval");

          const auto decoded = pg::DecodeCellId(cell->cellId);
          Require(decoded.has_value() && *decoded == address,
                  "Cell ID encode/decode round trip failed");
          Require(static_cast<pg::CellId>(
                      static_cast<double>(cell->cellId)) == cell->cellId,
                  "Cell ID is not exactly representable in the ROOT column");
          const auto located = segmentation.Locate(
              cell->etaCenter, cell->phiCenter);
          Require(located.has_value() && located->address == address,
                  "Cell center did not map back to its address");
          Require(ids.insert(cell->cellId).second,
                  "Duplicate packed cell ID");
        }
      }
    }
  }

  Require(ids.size() == 134144,
          "Unexpected number of unique logical cells: " +
              std::to_string(ids.size()));
}

// The optional engagement is asserted with Require(has_value()) before access.
// clang-tidy does not model the custom fatal assertion helper as an engagement proof.
// NOLINTBEGIN(bugprone-unchecked-optional-access)
void CheckBoundaries(const std::map<int, pg::Sampling>& samplings) {
  const pg::CellSegmentation segmentation(
      samplings.at(static_cast<int>(pg::SamplingId::EMB2)));
  const double maxEta = segmentation.Definition().maxAbsEta;

  const auto negativeEta = segmentation.Locate(-maxEta, 0.0);
  const auto positiveEta = segmentation.Locate(maxEta, 0.0);
  Require(negativeEta.has_value() && positiveEta.has_value(),
          "Inclusive eta boundaries were rejected");
  Require(negativeEta->address.etaIndex == 0 &&
              negativeEta->address.side == -1,
          "Negative eta boundary was assigned incorrectly");
  Require(positiveEta->address.etaIndex ==
                  segmentation.NumberEtaBins() - 1 &&
              positiveEta->address.side == 1,
          "Positive eta boundary was assigned incorrectly");

  const double outside =
      std::nextafter(maxEta, std::numeric_limits<double>::infinity());
  Require(!segmentation.Locate(outside, 0.0).has_value(),
          "Eta outside the declared acceptance was accepted");

  const auto minusPi = segmentation.Locate(0.2, -kPi);
  const auto plusPi = segmentation.Locate(0.2, kPi);
  const auto threePi = segmentation.Locate(0.2, 3.0 * kPi);
  Require(minusPi.has_value() && plusPi.has_value() &&
              threePi.has_value(),
          "A finite phi boundary was rejected");
  Require(minusPi->cellId == plusPi->cellId &&
              minusPi->cellId == threePi->cellId,
          "Equivalent phi boundaries map to different cells");
  Require(minusPi->address.phiIndex == 0,
          "Canonical -pi boundary is not in the first phi bin");
}
// NOLINTEND(bugprone-unchecked-optional-access)

// The optional engagement is asserted with Require(has_value()) before access.
// clang-tidy does not model the custom fatal assertion helper as an engagement proof.
// NOLINTBEGIN(bugprone-unchecked-optional-access)
void CheckCentralSplit(const std::map<int, pg::Sampling>& samplings) {
  const pg::CellSegmentation segmentation(
      samplings.at(static_cast<int>(pg::SamplingId::TileCal3)));
  const auto negative = segmentation.Locate(-0.05, 0.0);
  const auto positive = segmentation.Locate(0.05, 0.0);

  Require(negative.has_value() && positive.has_value(),
          "Central TileCal3 cells were not found");
  Require(negative->address.etaIndex == positive->address.etaIndex,
          "Central split changed the nominal eta index");
  Require(negative->address.side == -1 && positive->address.side == 1,
          "Central split did not preserve detector side");
  Require(negative->cellId != positive->cellId,
          "Central cells on opposite sides share an ID");
  RequireNear(negative->etaCenter, -0.05, 1.0e-12,
              "Negative central cell has the wrong center");
  RequireNear(positive->etaCenter, 0.05, 1.0e-12,
              "Positive central cell has the wrong center");
}
// NOLINTEND(bugprone-unchecked-optional-access)

void CheckInvalidInputs(const std::map<int, pg::Sampling>& samplings) {
  Require(!pg::EncodeCellId({0, 0, 0, 0}).has_value(),
          "side=0 was accepted");
  Require(!pg::EncodeCellId({18, 1, 0, 0}).has_value(),
          "Unknown sampling was accepted");
  Require(!pg::EncodeCellId({0, 1, 1024, 0}).has_value(),
          "Oversized eta index was accepted");
  Require(!pg::EncodeCellId({0, 1, 0, 256}).has_value(),
          "Oversized phi index was accepted");
  Require(!pg::DecodeCellId(pg::kMaxPackedCellId + 1).has_value(),
          "Cell ID with reserved high bits was accepted");

  pg::Sampling invalid =
      samplings.at(static_cast<int>(pg::SamplingId::EMB1));
  invalid.deltaEta = 0.00325;
  bool threw = false;
  try {
    const pg::CellSegmentation segmentation(invalid);
    (void)segmentation;
  } catch (const std::invalid_argument&) {
    threw = true;
  }
  Require(threw, "Non-divisible EMB1 granularity was accepted");
}

// cell_id de 24 bits (PR 19.2): o campo do amostrador cresce para cima e o
// valor de uma célula do barril é o mesmo da fórmula de 23 bits.
void CheckPackedLayout() {
  Require(pg::kPackedCellIdBits == 24, "cell_id must use 24 bits");
  Require(pg::kMaxPackedCellId == (pg::CellId{1} << 24) - 1,
          "kMaxPackedCellId must be 2^24 - 1");
  const auto id = pg::EncodeCellId({9, 1, 35, 63});
  Require(id.has_value() &&
              *id == ((pg::CellId{9} << 19) | (pg::CellId{1} << 18) |
                      (pg::CellId{35} << 8) | pg::CellId{63}),
          "barrel cell_id changed value");
  Require(id.has_value() && *id < (pg::CellId{1} << 23),
          "barrel cell_id left 23 bits");
  Require(static_cast<int>(pg::Subdetector::LAr) == 0 &&
              static_cast<int>(pg::Subdetector::Tile) == 1 &&
              static_cast<int>(pg::Subdetector::EMEC) == 2 &&
              static_cast<int>(pg::Subdetector::HEC) == 3 &&
              static_cast<int>(pg::Subdetector::FCal) == 4,
          "Subdetector values changed");
}

// Segmentação com |eta| mínimo: índices a partir de minAbsEta em cada lado.
// NOLINTBEGIN(bugprone-unchecked-optional-access)
void CheckBandedSegmentation(const std::map<int, pg::Sampling>& samplings) {
  pg::Sampling band = samplings.at(static_cast<int>(pg::SamplingId::EMB2));
  band.minAbsEta = 1.5;
  band.maxAbsEta = 2.5;
  band.deltaEta = 0.1;
  const pg::CellSegmentation segmentation(band);
  Require(segmentation.NumberEtaBins() == 10, "banded eta bin count");

  const auto first = segmentation.Locate(1.5, 0.1);
  Require(first.has_value() && first->address.etaIndex == 0 &&
              first->address.side == 1,
          "eta = minAbsEta not in the first bin");
  RequireNear(first->etaMin, 1.5, 1.0e-12, "first banded cell etaMin");
  RequireNear(first->etaMax, 1.6, 1.0e-12, "first banded cell etaMax");

  const auto last = segmentation.Locate(-2.5, 0.1);
  Require(last.has_value() && last->address.etaIndex == 9 &&
              last->address.side == -1,
          "eta = -maxAbsEta not in the last bin of side -1");
  RequireNear(last->etaMin, -2.5, 1.0e-12, "last banded cell etaMin");
  RequireNear(last->etaMax, -2.4, 1.0e-12, "last banded cell etaMax");

  const auto middle = segmentation.Locate(2.05, 0.1);
  Require(middle.has_value() && middle->address.etaIndex == 5,
          "eta = 2.05 not in bin 5");
  Require(!segmentation.Locate(1.49, 0.1).has_value() &&
              !segmentation.Locate(-1.49, 0.1).has_value() &&
              !segmentation.Locate(0.0, 0.1).has_value() &&
              !segmentation.Locate(2.51, 0.1).has_value(),
          "banded segmentation accepted eta outside the band");

  std::set<pg::CellId> ids;
  for (const int side : {-1, 1}) {
    for (int eta = 0; eta < segmentation.NumberEtaBins(); ++eta) {
      for (int phi = 0; phi < segmentation.NumberPhiBins(); ++phi) {
        const auto cell = segmentation.Describe({band.id, side, eta, phi});
        Require(cell.has_value(), "banded cell not described");
        Require(cell->etaMin < cell->etaMax, "banded cell with empty eta");
        Require((side > 0) == (cell->etaMin > 0.0),
                "banded cell on the wrong side");
        const auto back = segmentation.Locate(cell->etaCenter,
                                              cell->phiCenter);
        Require(back.has_value() && back->cellId == cell->cellId,
                "banded cell centre not located in the same cell");
        Require(ids.insert(cell->cellId).second, "banded cell_id repeated");
      }
    }
  }

  for (const double minAbsEta : {-0.1, 2.5, 3.0,
                                 std::numeric_limits<double>::quiet_NaN()}) {
    pg::Sampling invalid = band;
    invalid.minAbsEta = minAbsEta;
    bool threw = false;
    try {
      const pg::CellSegmentation rejected(invalid);
      (void)rejected;
    } catch (const std::invalid_argument&) {
      threw = true;
    }
    Require(threw, "invalid minAbsEta accepted");
  }
  pg::Sampling nonDivisible = band;
  nonDivisible.minAbsEta = 1.55;
  bool threw = false;
  try {
    const pg::CellSegmentation rejected(nonDivisible);
    (void)rejected;
  } catch (const std::invalid_argument&) {
    threw = true;
  }
  Require(threw, "non-divisible eta band accepted");
}
// NOLINTEND(bugprone-unchecked-optional-access)

void CheckDiskShape(const std::map<int, pg::Sampling>& samplings) {
  pg::Sampling disk = samplings.at(static_cast<int>(pg::SamplingId::EMB2));
  Require(disk.shape == pg::SamplingShape::Cylinder,
          "barrel sampling is not a cylinder");
  const double cylinderRMax = disk.RMaxMm();
  RequireNear(cylinderRMax,
              disk.rMinMm + disk.layers * disk.LayerThicknessMm(), 1.0e-9,
              "cylinder RMaxMm changed");
  disk.shape = pg::SamplingShape::Disk;
  disk.rOuterMm = 2034.0;
  disk.zFrontMm = 3704.0;
  RequireNear(disk.RMaxMm(), 2034.0, 0.0, "disk RMaxMm is not rOuterMm");
  RequireNear(disk.ZBackMm(),
              3704.0 + disk.layers * disk.LayerThicknessMm(), 1.0e-9,
              "disk ZBackMm");
}

}  // namespace

// Segmentação do end-cap (PR 19.3): faixas da tabela 1.3 do JINST 3 S08003.
// O número de células por lado bate com os canais de leitura da tabela
// (1536 do presampler e 62208 do EMEC, nos dois lados). O HEC (PR 19.4) tem
// faixas por seção tiradas da geometria: 5696 células nos dois lados, contra
// 5632 canais da tabela.
void CheckEndcapSegmentation() {
  const auto endcap = pg::MakeEndcapSamplings();
  Require(endcap.size() == 8, "Expected PSE, EMEC1 to EMEC3 and HEC1 to HEC4");
  const std::map<int, int> expectedPerSide{
      {static_cast<int>(pg::SamplingId::PSE), 768},
      {static_cast<int>(pg::SamplingId::EMEC1), 14272},
      {static_cast<int>(pg::SamplingId::EMEC2), 11712},
      {static_cast<int>(pg::SamplingId::EMEC3), 5120},
      {static_cast<int>(pg::SamplingId::HEC1), 768},
      {static_cast<int>(pg::SamplingId::HEC2), 736},
      {static_cast<int>(pg::SamplingId::HEC3), 704},
      {static_cast<int>(pg::SamplingId::HEC4), 640},
  };
  std::set<pg::CellId> ids;
  int emecCells = 0;
  int hecCells = 0;
  for (const pg::Sampling& sampling : endcap) {
    Require(sampling.shape == pg::SamplingShape::Disk, "end-cap must be disk");
    const bool hec = sampling.id >= static_cast<int>(pg::SamplingId::HEC1);
    Require(sampling.subdetector ==
                (hec ? pg::Subdetector::HEC : pg::Subdetector::EMEC),
            sampling.name + " subdetector");
    const pg::CellSegmentation segmentation(sampling);
    int perSide = 0;
    for (const int side : {-1, 1}) {
      int count = 0;
      for (int eta = 0; eta < segmentation.NumberEtaBins(); ++eta) {
        for (int phi = 0; phi < segmentation.NumberPhiBins(); ++phi) {
          const auto cell = segmentation.Describe({sampling.id, side, eta, phi});
          if (!cell.has_value()) {
            continue;
          }
          ++count;
          Require(ids.insert(cell->cellId).second, "repeated end-cap cell_id");
          const auto located =
              segmentation.Locate(cell->etaCenter, cell->phiCenter);
          Require(located.has_value() && located->cellId == cell->cellId,
                  "end-cap cell centre does not locate its own cell");
        }
      }
      perSide = count;
    }
    Require(perSide == expectedPerSide.at(sampling.id),
            sampling.name + " cell count per side");
    if (hec) {
      hecCells += 2 * perSide;
    } else if (sampling.id != static_cast<int>(pg::SamplingId::PSE)) {
      emecCells += 2 * perSide;
    }
  }
  Require(emecCells == 62208, "EMEC must have 62208 cells on both sides");
  Require(hecCells == 5696, "HEC must have 5696 cells on both sides");

  // HEC: 0,1 x pi/32 até 2,5 e 0,2 x pi/16 acima. O optional é conferido
  // por Require(has_value()) antes do acesso.
  // NOLINTBEGIN(bugprone-unchecked-optional-access)
  const pg::CellSegmentation hec4(endcap[7]);
  const auto hecFine = hec4.Locate(1.75, 0.0);
  const auto hecCoarse = hec4.Locate(-3.25, 3.0);
  Require(hecFine.has_value() && hecFine->address.etaIndex == 0 &&
              hecCoarse.has_value() && hecCoarse->address.side == -1 &&
              hecCoarse->address.etaIndex == hec4.NumberEtaBins() - 1,
          "HEC4 first and last cells");
  RequireNear(hecFine->phiMax - hecFine->phiMin, kPi / 32.0, 1.0e-12,
              "HEC delta phi below 2.5");
  RequireNear(hecCoarse->etaMax - hecCoarse->etaMin, 0.2, 1.0e-12,
              "HEC delta eta above 2.5");
  RequireNear(hecCoarse->phiMax - hecCoarse->phiMin, kPi / 16.0, 1.0e-12,
              "HEC delta phi above 2.5");
  Require(!hec4.Locate(1.65, 0.0).has_value() &&
              !hec4.Locate(3.35, 0.0).has_value(),
          "HEC4 located outside 1.7 < |eta| < 3.3");
  // NOLINTEND(bugprone-unchecked-optional-access)

  // Fronteiras das faixas do EMEC1: |eta| = 1,5 abre a faixa de 0,025/8 e
  // 2,5 abre a roda interna, com delta phi de pi/32. O optional é conferido
  // por Require(has_value()) antes do acesso.
  // NOLINTBEGIN(bugprone-unchecked-optional-access)
  const pg::CellSegmentation emec1(endcap[1]);
  const auto atBoundary = emec1.Locate(1.5, 0.0);
  const auto belowBoundary = emec1.Locate(1.4999, 0.0);
  Require(atBoundary.has_value() && belowBoundary.has_value() &&
              atBoundary->address.etaIndex == 4 &&
              belowBoundary->address.etaIndex == 3,
          "EMEC1 band boundary at 1.5");
  RequireNear(atBoundary->etaMax - atBoundary->etaMin, 0.025 / 8.0, 1.0e-12,
              "EMEC1 width at 1.5");
  const auto inner = emec1.Locate(-3.15, 3.0);
  Require(inner.has_value() && inner->address.side == -1 &&
              inner->address.etaIndex == emec1.NumberEtaBins() - 1,
          "EMEC1 last cell at eta = -3.15");
  RequireNear(inner->phiMax - inner->phiMin, kPi / 32.0, 1.0e-12,
              "EMEC1 inner wheel delta phi");
  Require(!emec1.Locate(1.3, 0.0).has_value() &&
              !emec1.Locate(3.25, 0.0).has_value(),
          "EMEC1 located outside 1.375 < |eta| < 3.2");
  // NOLINTEND(bugprone-unchecked-optional-access)
  const pg::CellSegmentation emec2(endcap[2]);
  Require(!emec2.Describe({emec2.Definition().id, 1,
                           emec2.NumberEtaBins() - 1, 100})
               .has_value(),
          "EMEC2 inner wheel accepted phi index beyond its 64 bins");

  // Faixas que não cobrem [minAbsEta, maxAbsEta] ou não são contíguas.
  pg::Sampling broken = endcap[2];
  broken.etaBands[1].minAbsEta = 1.45;
  bool threw = false;
  try {
    const pg::CellSegmentation invalid(broken);
  } catch (const std::invalid_argument&) {
    threw = true;
  }
  Require(threw, "non-contiguous eta bands accepted");
}

// Geometria do EMEC (PR 19.3) com comprimentos de radiação nominais: as
// fatias ficam no envelope, não se sobrepõem e seguem as fronteiras em X0.
void CheckEmecGeometry() {
  const pg::EmecWheelParameters outer = pg::EmecOuterWheel();
  const pg::EmecWheelParameters inner = pg::EmecInnerWheel();
  const double r25 = pg::EtaLineRadiusMm(2.5, pg::kEmecZFrontMm);
  const double r32 = pg::EtaLineRadiusMm(3.2, pg::kEmecZFrontMm);
  RequireNear(pg::EmecGapMm(outer, r25), 0.9, 1.0e-12, "outer gap at 2.5");
  RequireNear(pg::EmecGapMm(outer, pg::kEmecROuterMm), 2.7, 1.0e-12,
              "outer gap at the outer radius");
  RequireNear(pg::EmecGapMm(inner, r32), 1.5, 1.0e-12, "inner gap at 3.2");
  RequireNear(pg::EmecGapMm(inner, r25), 2.7, 1.0e-12, "inner gap at 2.5");
  RequireNear(pg::EmecGapMm(inner, r25 + 50.0), 2.7, 1.0e-12,
              "inner gap clamped beyond the wheel edge");
  RequireNear(r32, 302.0, 1.0, "eta = 3.2 line at the EMEC front");

  const auto presampler = pg::BuildPresamplerSlabs();
  Require(presampler.size() == 1 && presampler[0].active &&
              presampler[0].zFrontMm == 3625.0 &&
              presampler[0].zBackMm == 3629.0 &&
              presampler[0].rMinMm == 1232.0 &&
              presampler[0].rMaxMm == 1700.0,
          "presampler slab");

  bool threw = false;
  try {
    (void)pg::BuildEmecSlabs({0.0, 7.0, 140.0});
  } catch (const std::invalid_argument&) {
    threw = true;
  }
  Require(threw, "non-positive radiation length accepted");

  const pg::EmecRadiationLengths x0{7.3, 6.94, 140.0};
  const std::vector<pg::EndcapSlab> slabs = pg::BuildEmecSlabs(x0);
  Require(slabs.size() > 1000, "too few EMEC slabs");
  const double zBack = pg::kEmecZFrontMm + pg::kEmecDepthMm;
  std::set<int> outerIds;
  std::set<int> innerIds;
  for (const pg::EndcapSlab& slab : slabs) {
    Require(slab.zFrontMm >= pg::kEmecZFrontMm - 1.0e-9 &&
                slab.zBackMm <= zBack + 1.0e-9 &&
                slab.zFrontMm < slab.zBackMm,
            "EMEC slab outside the envelope in z");
    Require(slab.rMaxMm <= pg::kEmecROuterMm + 1.0e-9 &&
                slab.rMinMm >= pg::EtaLineRadiusMm(3.2, slab.zBackMm) - 1.0e-9 &&
                slab.rMinMm < slab.rMaxMm,
            "EMEC slab outside the envelope in r");
    if (slab.wheel == pg::EndcapWheel::EmecOuter) {
      Require(slab.rMinMm >= pg::EtaLineRadiusMm(2.5, slab.zBackMm) - 1.0e-9,
              "outer wheel slab inside eta = 2.5");
      outerIds.insert(slab.samplingId);
    } else {
      Require(slab.rMaxMm <= pg::EtaLineRadiusMm(2.5, slab.zFrontMm) + 1.0e-9,
              "inner wheel slab beyond eta = 2.5");
      innerIds.insert(slab.samplingId);
    }
  }
  Require(outerIds == std::set<int>{11, 12, 13} &&
              innerIds == std::set<int>{11, 12},
          "EMEC samplings per wheel");

  // Sem sobreposição: duas fatias que se cruzam em z não se cruzam em r.
  for (std::size_t i = 0; i < slabs.size(); ++i) {
    for (std::size_t j = i + 1; j < slabs.size(); ++j) {
      const pg::EndcapSlab& a = slabs[i];
      const pg::EndcapSlab& b = slabs[j];
      const bool zOverlap = std::min(a.zBackMm, b.zBackMm) -
                                std::max(a.zFrontMm, b.zFrontMm) >
                            1.0e-9;
      const bool rOverlap = std::min(a.rMaxMm, b.rMaxMm) -
                                std::max(a.rMinMm, b.rMinMm) >
                            1.0e-9;
      Require(!(zOverlap && rOverlap), "EMEC slabs overlap");
    }
  }
}

// Geometria do HEC (PR 19.4): espessuras das rodas, raios internos,
// seções de leitura e ausência de sobreposição, com o EMEC inclusive.
void CheckHecGeometry() {
  RequireNear(pg::kHecFrontWheel.DepthMm(), 816.5, 1.0e-9, "front wheel depth");
  RequireNear(pg::kHecRearWheel.DepthMm(), 961.0, 1.0e-9, "rear wheel depth");
  RequireNear(pg::kHecRearWheel.zFrontMm, 5119.0, 1.0e-9, "rear wheel front");
  RequireNear(pg::kHecFrontWheel.SectionBoundaryZMm(), 4542.5, 1.0e-9,
              "front wheel section boundary");
  RequireNear(pg::kHecRearWheel.SectionBoundaryZMm(), 5612.0, 1.0e-9,
              "rear wheel section boundary");
  RequireNear(pg::kHecElectrodeMm, 1.3, 1.0e-12, "HEC electrode");

  const std::vector<pg::EndcapSlab> slabs = pg::BuildHecSlabs();
  // Roda da frente: 25 placas e 24 gaps de três partes; de trás: 17 e 16.
  Require(slabs.size() == 25 + 3 * 24 + 17 + 3 * 16, "HEC slab count");
  std::map<int, double> larPerSampling;
  std::map<int, int> gapsPerSampling;
  int plates = 0;
  int narrowPlates = 0;
  for (const pg::EndcapSlab& slab : slabs) {
    Require(slab.rMaxMm == pg::kHecROuterMm && slab.zFrontMm < slab.zBackMm,
            "HEC slab envelope");
    const bool front = slab.wheel == pg::EndcapWheel::HecFront;
    const pg::HecWheelParameters& wheel =
        front ? pg::kHecFrontWheel : pg::kHecRearWheel;
    Require(slab.zFrontMm >= wheel.zFrontMm - 1.0e-9 &&
                slab.zBackMm <= wheel.zFrontMm + wheel.DepthMm() + 1.0e-9,
            "HEC slab outside its wheel");
    const bool firstSection = slab.zBackMm <= wheel.SectionBoundaryZMm() + 1e-9;
    Require(slab.samplingId ==
                wheel.firstSamplingId + (firstSection ? 0 : 1),
            "HEC slab in the wrong readout section");
    if (slab.active) {
      larPerSampling[slab.samplingId] += slab.zBackMm - slab.zFrontMm;
      if (slab.ring == 0) {
        ++gapsPerSampling[slab.samplingId];
      }
    } else if (!slab.electrode) {
      ++plates;
      if (slab.rMinMm == pg::kHecRInnerNarrowMm) {
        ++narrowPlates;
      }
    }
    if (front && slab.period <= 8) {
      Require(slab.rMinMm == pg::kHecRInnerNarrowMm, "narrow HEC front");
    } else {
      Require(slab.rMinMm == pg::kHecRInnerMm, "HEC inner radius 475 mm");
    }
  }
  Require(plates == 42 && narrowPlates == 9, "HEC plates");
  Require(gapsPerSampling == std::map<int, int>{{14, 8}, {15, 16}, {16, 8}, {17, 8}},
          "HEC gaps per readout section");
  RequireNear(larPerSampling.at(14), 8 * 7.2, 1.0e-9, "HEC1 LAr");
  RequireNear(larPerSampling.at(17), 8 * 7.2, 1.0e-9, "HEC4 LAr");
  RequireNear(slabs.back().zBackMm, 6080.0, 1.0e-9, "HEC back face");

  // As seções do Sampling batem com as fatias.
  for (const pg::Sampling& sampling : pg::MakeEndcapSamplings()) {
    if (sampling.subdetector != pg::Subdetector::HEC) {
      continue;
    }
    double zMin = 1.0e9;
    double zMax = 0.0;
    for (const pg::EndcapSlab& slab : slabs) {
      if (slab.samplingId == sampling.id) {
        zMin = std::min(zMin, slab.zFrontMm);
        zMax = std::max(zMax, slab.zBackMm);
      }
    }
    RequireNear(sampling.zFrontMm, zMin, 1.0e-9, sampling.name + " front");
    RequireNear(sampling.ZBackMm(), zMax, 1.0e-9, sampling.name + " back");
  }

  // Sem sobreposição entre fatias do HEC, nem com o EMEC e o presampler.
  std::vector<pg::EndcapSlab> all = slabs;
  const auto emec = pg::BuildEmecSlabs({7.3, 6.94, 140.0});
  all.insert(all.end(), emec.begin(), emec.end());
  const auto presampler = pg::BuildPresamplerSlabs();
  all.insert(all.end(), presampler.begin(), presampler.end());
  for (std::size_t i = 0; i < slabs.size(); ++i) {
    for (std::size_t j = i + 1; j < all.size(); ++j) {
      const pg::EndcapSlab& a = all[i];
      const pg::EndcapSlab& b = all[j];
      const bool zOverlap = std::min(a.zBackMm, b.zBackMm) -
                                std::max(a.zFrontMm, b.zFrontMm) >
                            1.0e-9;
      const bool rOverlap = std::min(a.rMaxMm, b.rMaxMm) -
                                std::max(a.rMinMm, b.rMinMm) >
                            1.0e-9;
      Require(!(zOverlap && rOverlap), "HEC slabs overlap");
    }
  }
}

int main() {
  try {
    const auto all = pg::MakeBarrelSamplings();
    Require(all.size() == 13,
            "Expected seven central and six extended placements");

    const auto samplings = CanonicalSamplings();
    CheckBinTable(samplings);
    CheckEveryCellIsUnique(samplings);
    CheckBoundaries(samplings);
    CheckCentralSplit(samplings);
    CheckInvalidInputs(samplings);
    CheckPackedLayout();
    CheckBandedSegmentation(samplings);
    CheckDiskShape(samplings);
    CheckEndcapSegmentation();
    CheckEmecGeometry();
    CheckHecGeometry();

    std::cout << "Cell segmentation tests passed" << std::endl;
    return 0;
  } catch (const std::exception& error) {
    std::cerr << "Cell segmentation test failed: " << error.what()
              << std::endl;
    return 1;
  }
}
