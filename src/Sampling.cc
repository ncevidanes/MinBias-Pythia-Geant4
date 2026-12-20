/*
 * MinBias-Pythia-Geant4: minimum-bias simulation from PYTHIA 8 to Geant4.
 * Copyright (C) 2026 Nelson Cevidanes Nascimento de Assis
 * SPDX-License-Identifier: GPL-3.0-only
 *
 * The detector sampling parameters in this file were derived from the
 * Lorenzetti ATLAS geometry example, specifically
 * geometry/ATLAS/python/ECAL.py and TILE.py at commit
 * 5929bb15ff193bc63305f8201be7b2eb207d1557. The parameters were converted
 * to millimetres, simplified for direct Geant4 construction, and modified
 * where documented. No Lorenzetti source file is included verbatim.
 */

#include "Sampling.hh"

#include "EndcapGeometry.hh"

#include <cmath>
#include <utility>

namespace pg {

std::vector<Sampling> MakeBarrelSamplings() {
  constexpr double pi = 3.14159265358979323846;

  std::vector<Sampling> samplings;

  const Sampling psb{
      static_cast<int>(SamplingId::PSB),
      "PSB",
      Subdetector::LAr,
      "G4_Galactic",
      "G4_lAr",
      1,
      0.01,
      11.0,
      1460.0,
      3400.0,
      0.0,
      0.025,
      pi / 32.0,
      1.6,
  };
  samplings.push_back(psb);

  const Sampling emb1{
      static_cast<int>(SamplingId::EMB1),
      "EMB1",
      Subdetector::LAr,
      "G4_Pb",
      "G4_lAr",
      16,
      1.51,
      4.49,
      1500.0,
      3400.0,
      0.0,
      0.003125,
      pi / 32.0,
      1.6,
  };
  samplings.push_back(emb1);

  const Sampling emb2{
      static_cast<int>(SamplingId::EMB2),
      "EMB2",
      Subdetector::LAr,
      "G4_Pb",
      "G4_lAr",
      55,
      1.7,
      4.3,
      emb1.RMaxMm(),
      3400.0,
      0.0,
      0.025,
      pi / 128.0,
      1.6,
  };
  samplings.push_back(emb2);

  const Sampling emb3{
      static_cast<int>(SamplingId::EMB3),
      "EMB3",
      Subdetector::LAr,
      "G4_Pb",
      "G4_lAr",
      9,
      1.7,
      4.3,
      emb2.RMaxMm(),
      3400.0,
      0.0,
      0.05,
      pi / 128.0,
      1.6,
  };
  samplings.push_back(emb3);

  const double tileRMin = 2283.0;
  const double tileHalfZ = 3024.0;
  const Sampling tile1{
      static_cast<int>(SamplingId::TileCal1),
      "TileCal1",
      Subdetector::Tile,
      "G4_Fe",
      "G4_PLASTIC_SC_VINYLTOLUENE",
      4,
      60.0,
      40.0,
      tileRMin,
      tileHalfZ,
      0.0,
      0.1,
      pi / 32.0,
      1.7,
  };
  samplings.push_back(tile1);

  const Sampling tile2{
      static_cast<int>(SamplingId::TileCal2),
      "TileCal2",
      Subdetector::Tile,
      "G4_Fe",
      "G4_PLASTIC_SC_VINYLTOLUENE",
      11,
      62.0,
      38.0,
      tile1.RMaxMm(),
      tileHalfZ,
      0.0,
      0.1,
      pi / 32.0,
      1.7,
  };
  samplings.push_back(tile2);

  const Sampling tile3{
      static_cast<int>(SamplingId::TileCal3),
      "TileCal3",
      Subdetector::Tile,
      "G4_Fe",
      "G4_PLASTIC_SC_VINYLTOLUENE",
      5,
      62.0,
      38.0,
      tile2.RMaxMm(),
      tileHalfZ,
      0.0,
      0.2,
      pi / 32.0,
      1.7,
  };
  samplings.push_back(tile3);

  const double extendedHalfZ = 1415.0;
  const double extendedCenter = 3704.0 + extendedHalfZ;
  for (const double sign : {-1.0, 1.0}) {
    const std::string side = sign < 0.0 ? "B" : "A";
    const Sampling ext1{
        static_cast<int>(SamplingId::TileExt1),
        "TileExt1_" + side,
        Subdetector::Tile,
        "G4_Fe",
        "G4_PLASTIC_SC_VINYLTOLUENE",
        4,
        60.0,
        40.0,
        tileRMin,
        extendedHalfZ,
        sign * extendedCenter,
        0.1,
        pi / 32.0,
        1.8,
    };
    samplings.push_back(ext1);

    const Sampling ext2{
        static_cast<int>(SamplingId::TileExt2),
        "TileExt2_" + side,
        Subdetector::Tile,
        "G4_Fe",
        "G4_PLASTIC_SC_VINYLTOLUENE",
        11,
        62.0,
        38.0,
        ext1.RMaxMm(),
        extendedHalfZ,
        sign * extendedCenter,
        0.1,
        pi / 32.0,
        1.8,
    };
    samplings.push_back(ext2);

    const Sampling ext3{
        static_cast<int>(SamplingId::TileExt3),
        "TileExt3_" + side,
        Subdetector::Tile,
        "G4_Fe",
        "G4_PLASTIC_SC_VINYLTOLUENE",
        5,
        62.0,
        38.0,
        ext2.RMaxMm(),
        extendedHalfZ,
        sign * extendedCenter,
        0.2,
        pi / 32.0,
        1.8,
    };
    samplings.push_back(ext3);
  }

  return samplings;
}

namespace {

// Disco do end-cap com a segmentação das faixas dadas. O envelope do EMEC
// é o volume ativo do TDR (CERN/LHCC 96-41, seção 7.1, p. 224): face da
// frente em z = 3704 mm, 510 mm de profundidade, raio externo de 2034 mm e
// borda interna na linha de eta = 3,2 (302 mm na face da frente).
Sampling MakeEndcapDisk(const SamplingId id, const Subdetector subdetector,
                        std::vector<EtaBand> bands) {
  Sampling sampling{};
  sampling.id = static_cast<int>(id);
  sampling.name = SamplingName(sampling.id);
  sampling.subdetector = subdetector;
  sampling.absorberMaterial = "G4_Galactic";
  sampling.activeMaterial = "G4_lAr";
  sampling.layers = 0;
  sampling.absorberThicknessMm = 0.0;
  sampling.activeThicknessMm = 0.0;
  sampling.rMinMm = 302.0;
  sampling.zHalfLengthMm = 0.0;
  sampling.zCenterMm = 0.0;
  sampling.deltaEta = bands.front().deltaEta;
  sampling.deltaPhi = bands.front().deltaPhi;
  sampling.maxAbsEta = bands.back().maxAbsEta;
  sampling.minAbsEta = bands.front().minAbsEta;
  sampling.shape = SamplingShape::Disk;
  sampling.rOuterMm = 2034.0;
  sampling.zFrontMm = 3704.0;
  sampling.depthMm = 510.0;
  sampling.etaBands = std::move(bands);
  return sampling;
}

}  // namespace

// Granularidade: JINST 3 S08003, tabela 1.3, p. 9. Delta phi = 0,1 vira
// pi/32 e 0,025 vira pi/128, como no barril (64 e 256 divisões).
std::vector<Sampling> MakeEndcapSamplings() {
  constexpr double pi = 3.14159265358979323846;
  constexpr double coarsePhi = pi / 32.0;
  constexpr double finePhi = pi / 128.0;

  std::vector<Sampling> samplings;

  // Presampler: z = 3625 mm e raios de 1232 a 1700 mm (TDR, seção 7.4,
  // p. 248); duas camadas de 2 mm de LAr (JINST, seção 5.2.3, p. 117),
  // aqui uma camada de 4 mm, sem absorvedor.
  Sampling pse = MakeEndcapDisk(SamplingId::PSE, Subdetector::EMEC,
                                {{1.5, 1.8, 0.025, coarsePhi}});
  pse.layers = 1;
  pse.activeThicknessMm = 4.0;
  pse.rMinMm = 1232.0;
  pse.rOuterMm = 1700.0;
  pse.zFrontMm = 3625.0;
  pse.depthMm = 0.0;
  samplings.push_back(pse);

  samplings.push_back(MakeEndcapDisk(SamplingId::EMEC1, Subdetector::EMEC,
                                     {{1.375, 1.425, 0.050, coarsePhi},
                                      {1.425, 1.5, 0.025, coarsePhi},
                                      {1.5, 1.8, 0.025 / 8.0, coarsePhi},
                                      {1.8, 2.0, 0.025 / 6.0, coarsePhi},
                                      {2.0, 2.4, 0.025 / 4.0, coarsePhi},
                                      {2.4, 2.5, 0.025, coarsePhi},
                                      {2.5, 3.2, 0.1, coarsePhi}}));
  samplings.push_back(MakeEndcapDisk(SamplingId::EMEC2, Subdetector::EMEC,
                                     {{1.375, 1.425, 0.050, finePhi},
                                      {1.425, 2.5, 0.025, finePhi},
                                      {2.5, 3.2, 0.1, coarsePhi}}));
  samplings.push_back(MakeEndcapDisk(SamplingId::EMEC3, Subdetector::EMEC,
                                     {{1.5, 2.5, 0.050, finePhi}}));

  // HEC: 0,1 x 0,1 até |eta| = 2,5 e 0,2 x 0,2 acima (JINST, tabela 1.3,
  // p. 9). A faixa de cada seção sai dos raios modelados, alinhada à grade
  // de 0,1 e 0,2 (decisão do responsável, 2026-12-20): o raio externo de
  // 2030 mm na frente e atrás da seção dá o |eta| mínimo, e o raio interno
  // dá o máximo. A tabela dá 1,5 a 3,2 para as quatro.
  constexpr double hecCoarsePhi = pi / 16.0;
  const struct {
    const HecWheelParameters* wheel;
    double minAbsEta;
    double maxAbsEta;
    SamplingId id;
    bool firstSection;
  } hecSections[] = {
      {&kHecFrontWheel, 1.5, 3.3, SamplingId::HEC1, true},
      {&kHecFrontWheel, 1.5, 3.1, SamplingId::HEC2, false},
      {&kHecRearWheel, 1.6, 3.3, SamplingId::HEC3, true},
      {&kHecRearWheel, 1.7, 3.3, SamplingId::HEC4, false},
  };
  for (const auto& section : hecSections) {
    Sampling hec = MakeEndcapDisk(
        section.id, Subdetector::HEC,
        {{section.minAbsEta, 2.5, 0.1, coarsePhi},
         {2.5, section.maxAbsEta, 0.2, hecCoarsePhi}});
    hec.absorberMaterial = "G4_Cu";
    const HecWheelParameters& wheel = *section.wheel;
    hec.zFrontMm =
        section.firstSection ? wheel.zFrontMm : wheel.SectionBoundaryZMm();
    hec.depthMm = section.firstSection
                      ? wheel.SectionBoundaryZMm() - wheel.zFrontMm
                      : wheel.zFrontMm + wheel.DepthMm() -
                            wheel.SectionBoundaryZMm();
    hec.rMinMm = section.id == SamplingId::HEC1 ? kHecRInnerNarrowMm
                                                : kHecRInnerMm;
    hec.rOuterMm = kHecROuterMm;
    samplings.push_back(hec);
  }
  return samplings;
}

std::string SamplingName(const int id) {
  switch (static_cast<SamplingId>(id)) {
    case SamplingId::PSB:
      return "PSB";
    case SamplingId::EMB1:
      return "EMB1";
    case SamplingId::EMB2:
      return "EMB2";
    case SamplingId::EMB3:
      return "EMB3";
    case SamplingId::TileCal1:
      return "TileCal1";
    case SamplingId::TileCal2:
      return "TileCal2";
    case SamplingId::TileCal3:
      return "TileCal3";
    case SamplingId::TileExt1:
      return "TileExt1";
    case SamplingId::TileExt2:
      return "TileExt2";
    case SamplingId::TileExt3:
      return "TileExt3";
    case SamplingId::PSE:
      return "PSE";
    case SamplingId::EMEC1:
      return "EMEC1";
    case SamplingId::EMEC2:
      return "EMEC2";
    case SamplingId::EMEC3:
      return "EMEC3";
    case SamplingId::HEC1:
      return "HEC1";
    case SamplingId::HEC2:
      return "HEC2";
    case SamplingId::HEC3:
      return "HEC3";
    case SamplingId::HEC4:
      return "HEC4";
  }
  return "Unknown";
}

}  // namespace pg
