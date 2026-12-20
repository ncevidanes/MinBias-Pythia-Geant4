#ifndef PYTHIAGEANT_CONFIGURATION_HH
#define PYTHIAGEANT_CONFIGURATION_HH

#include <array>
#include <filesystem>
#include <iosfwd>
#include <map>
#include <string>

namespace pg {

struct Configuration {
  std::filesystem::path sourceFile;
  std::filesystem::path pythiaConfig;
  std::filesystem::path outputFile;

  // Perfil de μ por BCID (lacuna 10). Vazio: vale meanInteractions.
  std::filesystem::path muProfile;
  std::map<int, double> muProfileValues;
  std::string muProfileSha256;

  std::string generatorMode = "pythia";

  int events = 3;
  int firstBcid = 0;
  int threads = 1;
  int seedBase = 512;
  int fixedInteractions = 1;
  int printEvery = 1;
  int singleParticlePdg = 11;

  double meanInteractions = 1.0;
  double productionCutMm = 1.0;
  double beamSigmaXmm = 0.0;
  double beamSigmaYmm = 0.0;
  double beamSigmaZmm = 0.0;
  double beamSigmaTns = 0.0;
  double maxAbsEta = 1.8;
  double singleParticleKineticEnergyGeV = 10.0;
  double singleParticleEta = 0.0;
  double singleParticlePhi = 0.0;

  // Campo solenoidal e material à frente do calorímetro (lacuna 7).
  // solenoidFieldTesla = 0 e upstreamMaterial vazio desligam.
  double solenoidFieldTesla = 0.0;
  double solenoidRadiusMm = 0.0;
  double solenoidHalfLengthMm = 0.0;
  std::string upstreamMaterial;
  double upstreamInnerRadiusMm = 0.0;
  double upstreamThicknessMm = 0.0;
  double upstreamHalfLengthMm = 0.0;

  // Janela de integração (lacuna 2). Sem time_window_min_ns e
  // time_window_max_ns, desligada: nenhum passo é descartado por tempo.
  bool timeWindowEnabled = false;
  double timeWindowMinNs = 0.0;
  double timeWindowMaxNs = 0.0;

  // Região luminosa (lacuna 3). Todos em zero e plano vazio: desligada, e
  // o vértice da colisão é o de antes, sem sorteio novo.
  double beamMeanXmm = 0.0;
  double beamMeanYmm = 0.0;
  double beamMeanZmm = 0.0;
  double beamMeanTns = 0.0;
  double beamZtCorrelation = 0.0;
  double beamHalfCrossingAngleUrad = 0.0;
  std::string beamCrossingPlane;

  // Raio interno do primeiro amostrador (PSB) e meias dimensões do mundo,
  // os limites dos volumes acima. DetectorConstruction confere o raio.
  static constexpr double kCalorimeterInnerRadiusMm = 1460.0;
  // Face da frente do presampler do end-cap (TDR, CERN/LHCC 96-41, seção
  // 7.4, p. 248). Com o end-cap ligado, solenoide e cilindro de material
  // terminam antes dela em z.
  static constexpr double kEndcapFrontZMm = 3625.0;
  static constexpr double kBarrelMaxAbsEta = 1.8;
  static constexpr double kEndcapMaxAbsEta = 4.9;
  static constexpr double kWorldRadiusMm = 6000.0;
  // Corte de tempo no campo: com o solenoide ligado, uma partícula carregada
  // num volume com campo é morta quando o tempo global passa deste valor,
  // o mesmo corte que FTFP_BERT_ATL aplica aos nêutrons. Sem ele, um elétron
  // de baixa energia com pz ~ 0 gira no vácuo do solenoide sem fim.
  static constexpr double kFieldMaxTimeNs = 10000.0;
  static constexpr double kWorldHalfLengthMm = 10000.0;

  std::string interactionMode = "poisson";
  std::string physicsList = "FTFP_BERT_ATL";

  bool transportNeutrinos = false;
  bool generatorAudit = false;
  bool checkOverlaps = false;
  // Calorímetros do end-cap (lacuna 8, Ciclo 19). Desligado por padrão.
  // Ligado, cria o presampler do end-cap e o EMEC (PR 19.3) e permite
  // max_abs_eta até kEndcapMaxAbsEta.
  bool endcapCalorimeters = false;

  static Configuration Load(const std::filesystem::path& filename);
  static std::map<int, double> ParseMuProfile(
      const std::filesystem::path& filename, std::string* sha256);

  double MuForBcid(int bcid) const;
  bool HasSolenoid() const { return solenoidFieldTesla != 0.0; }
  bool HasUpstreamMaterial() const { return !upstreamMaterial.empty(); }
  bool HasTimeWindow() const { return timeWindowEnabled; }
  // Verdadeiro sem janela; com janela, se timeNs está em [min, max].
  bool InTimeWindow(double timeNs) const;
  bool HasBeamCentre() const {
    return beamMeanXmm != 0.0 || beamMeanYmm != 0.0 || beamMeanZmm != 0.0 ||
           beamMeanTns != 0.0;
  }
  bool HasZtCorrelation() const { return beamZtCorrelation != 0.0; }
  bool HasCrossingAngle() const { return !beamCrossingPlane.empty(); }
  bool HasLuminousRegionModel() const {
    return HasBeamCentre() || HasZtCorrelation() || HasCrossingAngle();
  }
  // Ponto da colisão a partir dos sorteios gaussianos centrados (mm e ns):
  // soma o centro e, com correlação rho, troca gt por
  // rho * (sigma_t / sigma_z) * gz + sqrt(1 - rho^2) * gt. Desligada,
  // devolve os sorteios sem tocar neles.
  std::array<double, 4> CollisionPoint(double gx, double gy, double gz,
                                       double gt) const;
  // Velocidade do boost do centro de massa para o laboratório, ao longo do
  // eixo do plano de cruzamento, para feixes com velocidade beamVelocity
  // (|p|/E no centro de massa): cada feixe sai inclinado do meio-ângulo.
  double CrossingBoostBeta(double beamVelocity) const;
  // Com os dois ligados, o cilindro de material inteiro dentro do volume do
  // solenoide fica nele e sente o campo; Validate recusa sobreposição parcial.
  bool UpstreamInsideSolenoid() const;
  // Verdadeiro se o passo deve matar a partícula pelo corte de tempo no campo.
  bool KillsInField(bool volumeHasField, double charge,
                    double globalTimeNs) const;

  void Validate() const;
  void Print(std::ostream& output) const;
  std::string NormalizedText() const;
  void WriteManifest() const;
};

}  // namespace pg

#endif
