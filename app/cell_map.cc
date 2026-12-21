// SPDX-License-Identifier: GPL-3.0-only
//
// Mapa de células do calorímetro (lacuna 4, Ciclo 18).
//
// Escreve, em CSV na saída padrão, uma linha por célula endereçável pela
// segmentação do simulador, com o mesmo cell_id que o simulador grava em
// hits. Usa src/Sampling.cc e src/CellSegmentation.cc, o mesmo código do
// simulador, sem Geant4 nem ROOT.
//
// A coluna instrumented diz se a faixa de η da célula cruza a faixa de η
// coberta pelo volume ativo do amostrador (cilindro de rMin a RMax e de
// zCenter - zHalfLength a zCenter + zHalfLength). Os dois lados do Tile
// estendido têm o mesmo id de amostrador; a célula é instrumentada se
// cruzar qualquer um deles. Num disco do end-cap, a faixa é a de |eta| entre
// (zFront, rOuter) e (zBack, rMin), dos dois lados.
//
// Com --endcap, o mapa inclui o presampler do end-cap e o EMEC (PR 19.3) e
// o HEC (PR 19.4).
// Sem ele, a saída é a do barril, igual à de antes do Ciclo 19.

#include "CellSegmentation.hh"
#include "Sampling.hh"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <exception>
#include <iostream>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace {

struct EtaRange {
  double low = 0.0;
  double high = 0.0;
};

// Faixa de η dos pontos do cilindro. η = asinh(z / r) cresce com z e, para
// z fixo, se afasta de zero quando r diminui.
EtaRange VolumeEtaRange(const pg::Sampling& sampling) {
  if (sampling.shape == pg::SamplingShape::Disk) {
    return {std::asinh(sampling.zFrontMm / sampling.RMaxMm()),
            std::asinh(sampling.ZBackMm() / sampling.rMinMm)};
  }
  const double zLow = sampling.zCenterMm - sampling.zHalfLengthMm;
  const double zHigh = sampling.zCenterMm + sampling.zHalfLengthMm;
  const double rMin = sampling.rMinMm;
  const double rMax = sampling.RMaxMm();
  const double low = std::asinh(zLow / (zLow < 0.0 ? rMin : rMax));
  const double high = std::asinh(zHigh / (zHigh > 0.0 ? rMin : rMax));
  return {low, high};
}

struct Row {
  pg::CellGeometry cell;
  int subdetector = 0;
  bool instrumented = false;
};

}  // namespace

int main(int argc, char** argv) {
  try {
    bool endcap = false;
    for (int i = 1; i < argc; ++i) {
      if (std::string(argv[i]) == "--endcap") {
        endcap = true;
      } else {
        std::cerr << "Uso: cell_map [--endcap]\n";
        return 2;
      }
    }
    std::vector<pg::Sampling> samplings = pg::MakeBarrelSamplings();
    if (endcap) {
      for (pg::Sampling& sampling : pg::MakeEndcapSamplings()) {
        samplings.push_back(std::move(sampling));
      }
    }
    std::map<pg::CellId, Row> rows;
    for (const pg::Sampling& sampling : samplings) {
      const pg::CellSegmentation segmentation(sampling);
      const EtaRange volume = VolumeEtaRange(sampling);
      for (int eta = 0; eta < segmentation.NumberEtaBins(); ++eta) {
        for (const int side : {-1, 1}) {
          for (int phi = 0; phi < segmentation.NumberPhiBins(); ++phi) {
            const auto cell =
                segmentation.Describe({sampling.id, side, eta, phi});
            if (!cell.has_value()) {
              continue;
            }
            double low = cell->etaMin;
            double high = cell->etaMax;
            if (sampling.shape == pg::SamplingShape::Disk && side < 0) {
              low = -cell->etaMax;
              high = -cell->etaMin;
            }
            const bool crosses = std::min(high, volume.high) >
                                 std::max(low, volume.low);
            auto [it, inserted] = rows.try_emplace(cell->cellId);
            if (inserted) {
              it->second.cell = *cell;
              it->second.subdetector = static_cast<int>(sampling.subdetector);
            }
            it->second.instrumented = it->second.instrumented || crosses;
          }
        }
      }
    }

    std::cout << "cell_id,subdetector,sampling,side,eta_index,phi_index,"
                 "eta_min,eta_max,phi_min,phi_max,eta_center,phi_center,"
                 "instrumented\n";
    char line[512];
    for (const auto& [id, row] : rows) {
      const pg::CellGeometry& cell = row.cell;
      std::snprintf(line, sizeof(line),
                    "%llu,%d,%d,%d,%d,%d,%.17g,%.17g,%.17g,%.17g,%.17g,%.17g,"
                    "%d\n",
                    static_cast<unsigned long long>(id), row.subdetector,
                    cell.address.sampling, cell.address.side,
                    cell.address.etaIndex, cell.address.phiIndex, cell.etaMin,
                    cell.etaMax, cell.phiMin, cell.phiMax, cell.etaCenter,
                    cell.phiCenter, row.instrumented ? 1 : 0);
      std::cout << line;
    }
    return std::cout ? 0 : 1;
  } catch (const std::exception& error) {
    std::cerr << "Erro: " << error.what() << '\n';
    return 1;
  }
}
