#include "Configuration.hh"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <iterator>
#include <fstream>
#include <initializer_list>
#include <iomanip>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <unordered_map>
#include <unordered_set>
#include <utility>

namespace pg {
namespace {

std::string Trim(std::string value) {
  const auto first =
      std::find_if_not(value.begin(), value.end(), [](unsigned char c) {
        return std::isspace(c) != 0;
      });
  const auto last =
      std::find_if_not(value.rbegin(), value.rend(), [](unsigned char c) {
        return std::isspace(c) != 0;
      }).base();
  if (first >= last) {
    return {};
  }
  return std::string(first, last);
}

bool ParseBool(const std::string& value, const std::string& key) {
  std::string normalized = value;
  std::transform(normalized.begin(), normalized.end(), normalized.begin(),
                 [](unsigned char c) { return std::tolower(c); });
  if (normalized == "true" || normalized == "yes" || normalized == "1") {
    return true;
  }
  if (normalized == "false" || normalized == "no" || normalized == "0") {
    return false;
  }
  throw std::runtime_error("Valor booleano inválido para " + key + ": " +
                           value);
}

int ParseInt(const std::string& value, const std::string& key) {
  try {
    std::size_t parsed = 0;
    const int result = std::stoi(value, &parsed);
    if (parsed != value.size()) {
      throw std::runtime_error("caracteres adicionais");
    }
    return result;
  } catch (const std::exception&) {
    throw std::runtime_error("Valor inteiro inválido para " + key + ": " +
                             value);
  }
}

double ParseDouble(const std::string& value, const std::string& key) {
  try {
    std::size_t parsed = 0;
    const double result = std::stod(value, &parsed);
    if (parsed != value.size() || !std::isfinite(result)) {
      throw std::runtime_error("valor não finito ou caracteres adicionais");
    }
    return result;
  } catch (const std::exception&) {
    throw std::runtime_error("Valor numérico inválido para " + key + ": " +
                             value);
  }
}

std::filesystem::path Resolve(const std::filesystem::path& base,
                              const std::string& value) {
  std::filesystem::path path(value);
  if (path.is_relative()) {
    path = base / path;
  }
  return std::filesystem::weakly_canonical(path);
}

// SHA-256 (FIPS 180-4) do conteúdo do perfil de μ, para o manifesto.
std::string Sha256Hex(const std::string& data) {
  static constexpr std::array<std::uint32_t, 64> kRound{
      0x428a2f98U, 0x71374491U, 0xb5c0fbcfU, 0xe9b5dba5U, 0x3956c25bU,
      0x59f111f1U, 0x923f82a4U, 0xab1c5ed5U, 0xd807aa98U, 0x12835b01U,
      0x243185beU, 0x550c7dc3U, 0x72be5d74U, 0x80deb1feU, 0x9bdc06a7U,
      0xc19bf174U, 0xe49b69c1U, 0xefbe4786U, 0x0fc19dc6U, 0x240ca1ccU,
      0x2de92c6fU, 0x4a7484aaU, 0x5cb0a9dcU, 0x76f988daU, 0x983e5152U,
      0xa831c66dU, 0xb00327c8U, 0xbf597fc7U, 0xc6e00bf3U, 0xd5a79147U,
      0x06ca6351U, 0x14292967U, 0x27b70a85U, 0x2e1b2138U, 0x4d2c6dfcU,
      0x53380d13U, 0x650a7354U, 0x766a0abbU, 0x81c2c92eU, 0x92722c85U,
      0xa2bfe8a1U, 0xa81a664bU, 0xc24b8b70U, 0xc76c51a3U, 0xd192e819U,
      0xd6990624U, 0xf40e3585U, 0x106aa070U, 0x19a4c116U, 0x1e376c08U,
      0x2748774cU, 0x34b0bcb5U, 0x391c0cb3U, 0x4ed8aa4aU, 0x5b9cca4fU,
      0x682e6ff3U, 0x748f82eeU, 0x78a5636fU, 0x84c87814U, 0x8cc70208U,
      0x90befffaU, 0xa4506cebU, 0xbef9a3f7U, 0xc67178f2U};
  std::array<std::uint32_t, 8> hash{0x6a09e667U, 0xbb67ae85U, 0x3c6ef372U,
                                    0xa54ff53aU, 0x510e527fU, 0x9b05688cU,
                                    0x1f83d9abU, 0x5be0cd19U};
  const auto rotate = [](const std::uint32_t value, const int bits) {
    return (value >> bits) | (value << (32 - bits));
  };

  std::string message = data;
  const std::uint64_t bitLength =
      static_cast<std::uint64_t>(data.size()) * 8U;
  message.push_back(static_cast<char>(0x80));
  while (message.size() % 64 != 56) {
    message.push_back('\0');
  }
  for (int shift = 56; shift >= 0; shift -= 8) {
    message.push_back(static_cast<char>((bitLength >> shift) & 0xffU));
  }

  for (std::size_t block = 0; block < message.size(); block += 64) {
    std::array<std::uint32_t, 64> w{};
    for (std::size_t i = 0; i < 16; ++i) {
      for (std::size_t j = 0; j < 4; ++j) {
        w[i] = (w[i] << 8) |
               static_cast<std::uint8_t>(message[block + 4 * i + j]);
      }
    }
    for (std::size_t i = 16; i < 64; ++i) {
      const std::uint32_t s0 =
          rotate(w[i - 15], 7) ^ rotate(w[i - 15], 18) ^ (w[i - 15] >> 3);
      const std::uint32_t s1 =
          rotate(w[i - 2], 17) ^ rotate(w[i - 2], 19) ^ (w[i - 2] >> 10);
      w[i] = w[i - 16] + s0 + w[i - 7] + s1;
    }
    std::array<std::uint32_t, 8> v = hash;
    for (std::size_t i = 0; i < 64; ++i) {
      const std::uint32_t s1 =
          rotate(v[4], 6) ^ rotate(v[4], 11) ^ rotate(v[4], 25);
      const std::uint32_t choice = (v[4] & v[5]) ^ (~v[4] & v[6]);
      const std::uint32_t t1 = v[7] + s1 + choice + kRound[i] + w[i];
      const std::uint32_t s0 =
          rotate(v[0], 2) ^ rotate(v[0], 13) ^ rotate(v[0], 22);
      const std::uint32_t majority =
          (v[0] & v[1]) ^ (v[0] & v[2]) ^ (v[1] & v[2]);
      const std::uint32_t t2 = s0 + majority;
      v[7] = v[6];
      v[6] = v[5];
      v[5] = v[4];
      v[4] = v[3] + t1;
      v[3] = v[2];
      v[2] = v[1];
      v[1] = v[0];
      v[0] = t1 + t2;
    }
    for (std::size_t i = 0; i < 8; ++i) {
      hash[i] += v[i];
    }
  }

  std::string hex;
  char buffer[9];
  for (const std::uint32_t word : hash) {
    std::snprintf(buffer, sizeof(buffer), "%08x", word);
    hex += buffer;
  }
  return hex;
}

// Erro de uma linha do perfil de μ: "arquivo:linha: motivo valor".
[[noreturn]] void ThrowProfileError(const std::string& where,
                                    const char* reason,
                                    const std::string& value) {
  std::string message = where;
  message += reason;
  message += value;
  throw std::runtime_error(message);
}

}  // namespace

std::map<int, double> Configuration::ParseMuProfile(
    const std::filesystem::path& filename, std::string* sha256) {
  std::ifstream input(filename, std::ios::binary);
  if (!input) {
    throw std::runtime_error("Não foi possível abrir o perfil de μ: " +
                             filename.string());
  }
  const std::string content((std::istreambuf_iterator<char>(input)),
                            std::istreambuf_iterator<char>());
  if (sha256 != nullptr) {
    *sha256 = Sha256Hex(content);
  }

  std::map<int, double> profile;
  std::istringstream lines(content);
  std::string rawLine;
  int lineNumber = 0;
  while (std::getline(lines, rawLine)) {
    ++lineNumber;
    const std::string where =
        filename.string() + ":" + std::to_string(lineNumber) + ": ";
    const std::string line = Trim(rawLine.substr(0, rawLine.find('#')));
    if (line.empty()) {
      continue;
    }
    std::istringstream fields(line);
    std::string bcidText;
    std::string muText;
    std::string extra;
    if (!(fields >> bcidText >> muText) || (fields >> extra)) {
      throw std::runtime_error(where + "esperado 'bcid mu'");
    }
    int bcid = 0;
    double mu = 0.0;
    try {
      bcid = ParseInt(bcidText, "bcid");
      mu = ParseDouble(muText, "mu");
    } catch (const std::exception& error) {
      throw std::runtime_error(where + error.what());
    }
    if (bcid < 0) {
      ThrowProfileError(where, "BCID negativo no perfil de μ: ", bcidText);
    }
    if (mu < 0.0) {
      ThrowProfileError(where, "μ negativo no perfil: ", muText);
    }
    if (!profile.emplace(bcid, mu).second) {
      ThrowProfileError(where, "BCID repetido no perfil de μ: ", bcidText);
    }
  }
  if (profile.empty()) {
    throw std::runtime_error("Perfil de μ vazio: " + filename.string());
  }
  return profile;
}

double Configuration::MuForBcid(const int bcid) const {
  if (muProfile.empty()) {
    return meanInteractions;
  }
  const auto found = muProfileValues.find(bcid);
  if (found == muProfileValues.end()) {
    throw std::runtime_error("BCID ausente do perfil de μ: " +
                             std::to_string(bcid));
  }
  return found->second;
}

Configuration Configuration::Load(const std::filesystem::path& filename) {
  Configuration result;
  result.sourceFile = std::filesystem::absolute(filename);

  std::ifstream input(result.sourceFile);
  if (!input) {
    throw std::runtime_error("Não foi possível abrir a configuração: " +
                             result.sourceFile.string());
  }

  std::unordered_map<std::string, std::string> values;
  std::string rawLine;
  int lineNumber = 0;
  while (std::getline(input, rawLine)) {
    ++lineNumber;
    const auto comment = rawLine.find('#');
    const std::string line = Trim(rawLine.substr(0, comment));
    if (line.empty()) {
      continue;
    }
    const auto separator = line.find('=');
    if (separator == std::string::npos) {
      throw std::runtime_error(result.sourceFile.string() + ":" +
                               std::to_string(lineNumber) +
                               ": esperado 'chave = valor'");
    }
    const std::string key = Trim(line.substr(0, separator));
    const std::string value = Trim(line.substr(separator + 1));
    if (key.empty() || value.empty()) {
      throw std::runtime_error(result.sourceFile.string() + ":" +
                               std::to_string(lineNumber) +
                               ": chave ou valor vazio");
    }
    if (!values.emplace(key, value).second) {
      throw std::runtime_error(result.sourceFile.string() + ":" +
                               std::to_string(lineNumber) +
                               ": chave duplicada: " + key);
    }
  }

  static const std::unordered_set<std::string> allowedKeys{
      "generator_mode",
      "events",
      "first_bcid",
      "threads",
      "seed_base",
      "interaction_mode",
      "mean_interactions",
      "fixed_interactions",
      "pythia_config",
      "physics_list",
      "production_cut_mm",
      "beam_sigma_x_mm",
      "beam_sigma_y_mm",
      "beam_sigma_z_mm",
      "beam_sigma_t_ns",
      "max_abs_eta",
      "transport_neutrinos",
      "generator_audit",
      "check_overlaps",
      "print_every",
      "output",
      "single_particle_pdg",
      "single_particle_kinetic_energy_gev",
      "single_particle_eta",
      "single_particle_phi",
      "mu_profile",
      "solenoid_field_tesla",
      "solenoid_radius_mm",
      "solenoid_half_length_mm",
      "upstream_material",
      "upstream_inner_radius_mm",
      "upstream_thickness_mm",
      "upstream_half_length_mm",
      "time_window_min_ns",
      "time_window_max_ns",
      "beam_mean_x_mm",
      "beam_mean_y_mm",
      "beam_mean_z_mm",
      "beam_mean_t_ns",
      "beam_zt_correlation",
      "beam_half_crossing_angle_urad",
      "beam_crossing_plane",
      "endcap_calorimeters",
  };
  for (const auto& [key, value] : values) {
    (void)value;
    if (allowedKeys.count(key) == 0) {
      throw std::runtime_error("Chave desconhecida: " + key);
    }
  }

  const auto get = [&values](const std::string& key) -> const std::string& {
    const auto iterator = values.find(key);
    if (iterator == values.end()) {
      throw std::runtime_error("Chave obrigatória ausente: " + key);
    }
    return iterator->second;
  };
  const auto optional = [&values](const std::string& key,
                                  const std::string& fallback) {
    const auto iterator = values.find(key);
    return iterator == values.end() ? fallback : iterator->second;
  };

  result.generatorMode = optional("generator_mode", "pythia");
  result.events = ParseInt(get("events"), "events");
  result.firstBcid = ParseInt(optional("first_bcid", "0"), "first_bcid");
  result.threads = ParseInt(get("threads"), "threads");
  result.seedBase = ParseInt(get("seed_base"), "seed_base");
  if (result.generatorMode == "pythia") {
    result.interactionMode = get("interaction_mode");
    result.meanInteractions =
        ParseDouble(get("mean_interactions"), "mean_interactions");
  } else {
    result.interactionMode = optional("interaction_mode", "poisson");
    result.meanInteractions =
        ParseDouble(optional("mean_interactions", "1.0"),
                    "mean_interactions");
  }
  result.fixedInteractions =
      ParseInt(optional("fixed_interactions", "1"), "fixed_interactions");
  result.physicsList = get("physics_list");
  result.productionCutMm =
      ParseDouble(optional("production_cut_mm", "1.0"),
                  "production_cut_mm");
  result.beamSigmaXmm =
      ParseDouble(optional("beam_sigma_x_mm", "0.0"), "beam_sigma_x_mm");
  result.beamSigmaYmm =
      ParseDouble(optional("beam_sigma_y_mm", "0.0"), "beam_sigma_y_mm");
  result.beamSigmaZmm =
      ParseDouble(optional("beam_sigma_z_mm", "0.0"), "beam_sigma_z_mm");
  result.beamSigmaTns =
      ParseDouble(optional("beam_sigma_t_ns", "0.0"), "beam_sigma_t_ns");
  result.maxAbsEta =
      ParseDouble(optional("max_abs_eta", "1.8"), "max_abs_eta");
  result.transportNeutrinos =
      ParseBool(optional("transport_neutrinos", "false"),
                "transport_neutrinos");
  result.generatorAudit =
      ParseBool(optional("generator_audit", "false"), "generator_audit");
  result.endcapCalorimeters = ParseBool(
      optional("endcap_calorimeters", "false"), "endcap_calorimeters");
  result.checkOverlaps =
      ParseBool(optional("check_overlaps", "false"), "check_overlaps");
  result.printEvery =
      ParseInt(optional("print_every", "10"), "print_every");
  if (result.generatorMode == "single_particle") {
    result.singleParticlePdg =
        ParseInt(get("single_particle_pdg"), "single_particle_pdg");
    result.singleParticleKineticEnergyGeV = ParseDouble(
        get("single_particle_kinetic_energy_gev"),
        "single_particle_kinetic_energy_gev");
    result.singleParticleEta =
        ParseDouble(get("single_particle_eta"), "single_particle_eta");
    result.singleParticlePhi =
        ParseDouble(get("single_particle_phi"), "single_particle_phi");
  } else {
    result.singleParticlePdg =
        ParseInt(optional("single_particle_pdg", "11"),
                 "single_particle_pdg");
    result.singleParticleKineticEnergyGeV = ParseDouble(
        optional("single_particle_kinetic_energy_gev", "10.0"),
        "single_particle_kinetic_energy_gev");
    result.singleParticleEta =
        ParseDouble(optional("single_particle_eta", "0.0"),
                    "single_particle_eta");
    result.singleParticlePhi =
        ParseDouble(optional("single_particle_phi", "0.0"),
                    "single_particle_phi");
  }

  const auto base = result.sourceFile.parent_path();
  if (result.generatorMode == "pythia") {
    result.pythiaConfig = Resolve(base, get("pythia_config"));
  } else if (values.count("pythia_config") != 0) {
    result.pythiaConfig = Resolve(base, values.at("pythia_config"));
  }
  result.outputFile = Resolve(base, get("output"));
  if (values.count("mu_profile") != 0) {
    result.muProfile = Resolve(base, values.at("mu_profile"));
    result.muProfileValues =
        ParseMuProfile(result.muProfile, &result.muProfileSha256);
  }

  result.solenoidFieldTesla = ParseDouble(
      optional("solenoid_field_tesla", "0.0"), "solenoid_field_tesla");
  for (const char* key : {"solenoid_radius_mm", "solenoid_half_length_mm"}) {
    if (values.count(key) != 0 && !result.HasSolenoid()) {
      throw std::runtime_error(std::string(key) +
                               " exige solenoid_field_tesla diferente de 0");
    }
  }
  if (result.HasSolenoid()) {
    result.solenoidRadiusMm =
        ParseDouble(get("solenoid_radius_mm"), "solenoid_radius_mm");
    result.solenoidHalfLengthMm = ParseDouble(get("solenoid_half_length_mm"),
                                              "solenoid_half_length_mm");
  }
  result.upstreamMaterial = optional("upstream_material", "");
  for (const char* key : {"upstream_inner_radius_mm", "upstream_thickness_mm",
                          "upstream_half_length_mm"}) {
    if (values.count(key) != 0 && !result.HasUpstreamMaterial()) {
      throw std::runtime_error(std::string(key) + " exige upstream_material");
    }
  }
  if (result.HasUpstreamMaterial()) {
    result.upstreamInnerRadiusMm = ParseDouble(get("upstream_inner_radius_mm"),
                                               "upstream_inner_radius_mm");
    result.upstreamThicknessMm =
        ParseDouble(get("upstream_thickness_mm"), "upstream_thickness_mm");
    result.upstreamHalfLengthMm = ParseDouble(get("upstream_half_length_mm"),
                                              "upstream_half_length_mm");
  }

  const bool hasWindowMin = values.count("time_window_min_ns") != 0;
  const bool hasWindowMax = values.count("time_window_max_ns") != 0;
  if (hasWindowMin != hasWindowMax) {
    throw std::runtime_error(
        hasWindowMin ? "time_window_min_ns exige time_window_max_ns"
                     : "time_window_max_ns exige time_window_min_ns");
  }
  if (hasWindowMin) {
    result.timeWindowEnabled = true;
    result.timeWindowMinNs =
        ParseDouble(get("time_window_min_ns"), "time_window_min_ns");
    result.timeWindowMaxNs =
        ParseDouble(get("time_window_max_ns"), "time_window_max_ns");
  }

  for (const auto& [key, target] :
       std::initializer_list<std::pair<const char*, double*>>{
           {"beam_mean_x_mm", &result.beamMeanXmm},
           {"beam_mean_y_mm", &result.beamMeanYmm},
           {"beam_mean_z_mm", &result.beamMeanZmm},
           {"beam_mean_t_ns", &result.beamMeanTns},
           {"beam_zt_correlation", &result.beamZtCorrelation}}) {
    *target = ParseDouble(optional(key, "0.0"), key);
  }
  const bool hasCrossingAngle =
      values.count("beam_half_crossing_angle_urad") != 0;
  const bool hasCrossingPlane = values.count("beam_crossing_plane") != 0;
  if (hasCrossingAngle != hasCrossingPlane) {
    throw std::runtime_error(
        hasCrossingAngle
            ? "beam_half_crossing_angle_urad exige beam_crossing_plane"
            : "beam_crossing_plane exige beam_half_crossing_angle_urad");
  }
  if (hasCrossingAngle) {
    result.beamHalfCrossingAngleUrad =
        ParseDouble(get("beam_half_crossing_angle_urad"),
                    "beam_half_crossing_angle_urad");
    result.beamCrossingPlane = get("beam_crossing_plane");
  }

  result.Validate();
  return result;
}

bool Configuration::InTimeWindow(const double timeNs) const {
  return !timeWindowEnabled ||
         (timeNs >= timeWindowMinNs && timeNs <= timeWindowMaxNs);
}

std::array<double, 4> Configuration::CollisionPoint(const double gx,
                                                    const double gy,
                                                    const double gz,
                                                    const double gt) const {
  if (!HasBeamCentre() && !HasZtCorrelation()) {
    return {gx, gy, gz, gt};
  }
  double t = gt;
  if (HasZtCorrelation()) {
    const double rho = beamZtCorrelation;
    t = rho * (beamSigmaTns / beamSigmaZmm) * gz +
        std::sqrt(1.0 - rho * rho) * gt;
  }
  return {beamMeanXmm + gx, beamMeanYmm + gy, beamMeanZmm + gz,
          beamMeanTns + t};
}

double Configuration::CrossingBoostBeta(const double beamVelocity) const {
  // Boost ao longo do eixo do plano com gamma * beta = v * tan(alpha): o
  // feixe (0, 0, +-p*) do centro de massa sai com p_perp / p_z = tan(alpha).
  const double alpha = beamHalfCrossingAngleUrad * 1.0e-6;
  const double gammaBeta = beamVelocity * std::tan(alpha);
  return gammaBeta / std::sqrt(1.0 + gammaBeta * gammaBeta);
}

bool Configuration::UpstreamInsideSolenoid() const {
  return HasSolenoid() && HasUpstreamMaterial() &&
         upstreamInnerRadiusMm + upstreamThicknessMm <= solenoidRadiusMm &&
         upstreamHalfLengthMm <= solenoidHalfLengthMm;
}

bool Configuration::KillsInField(const bool volumeHasField, const double charge,
                                 const double globalTimeNs) const {
  return HasSolenoid() && volumeHasField && charge != 0.0 &&
         globalTimeNs > kFieldMaxTimeNs;
}

void Configuration::Validate() const {
  if (generatorMode != "pythia" && generatorMode != "single_particle") {
    throw std::runtime_error(
        "generator_mode deve ser 'pythia' ou 'single_particle'");
  }
  if (events <= 0) {
    throw std::runtime_error("events deve ser positivo");
  }
  if (threads <= 0) {
    throw std::runtime_error("threads deve ser positivo");
  }
  if (firstBcid < 0 ||
      events - 1 > std::numeric_limits<int>::max() - firstBcid) {
    throw std::runtime_error(
        "o intervalo de BCIDs deve caber em um inteiro não negativo");
  }
  if (seedBase <= 0) {
    throw std::runtime_error("seed_base deve ser positivo");
  }
  if (interactionMode != "poisson" && interactionMode != "fixed") {
    throw std::runtime_error(
        "interaction_mode deve ser 'poisson' ou 'fixed'");
  }
  if (!std::isfinite(meanInteractions) || meanInteractions < 0.0) {
    throw std::runtime_error(
        "mean_interactions deve ser finito e não negativo");
  }
  if (!muProfile.empty()) {
    if (generatorMode != "pythia") {
      throw std::runtime_error(
          "mu_profile exige generator_mode = pythia");
    }
    if (interactionMode != "poisson") {
      throw std::runtime_error(
          "mu_profile exige interaction_mode = poisson");
    }
    for (const auto& [bcid, mu] : muProfileValues) {
      if (!std::isfinite(mu) || mu < 0.0) {
        throw std::runtime_error("μ inválido no perfil para o BCID " +
                                 std::to_string(bcid));
      }
    }
    if (firstBcid >= 0 && events > 0) {
      for (int offset = 0; offset < events; ++offset) {
        const long long bcid = static_cast<long long>(firstBcid) + offset;
        if (bcid > std::numeric_limits<int>::max() ||
            muProfileValues.count(static_cast<int>(bcid)) == 0) {
          throw std::runtime_error("BCID ausente do perfil de μ: " +
                                   std::to_string(bcid));
        }
      }
    }
  }
  if (!std::isfinite(solenoidFieldTesla)) {
    throw std::runtime_error("solenoid_field_tesla deve ser finito");
  }
  if (HasSolenoid()) {
    if (!std::isfinite(solenoidRadiusMm) || solenoidRadiusMm <= 0.0 ||
        solenoidRadiusMm > kCalorimeterInnerRadiusMm) {
      throw std::runtime_error(
          "solenoid_radius_mm deve estar em (0, 1460], antes do PSB");
    }
    if (!std::isfinite(solenoidHalfLengthMm) || solenoidHalfLengthMm <= 0.0 ||
        solenoidHalfLengthMm > kWorldHalfLengthMm) {
      throw std::runtime_error(
          "solenoid_half_length_mm deve estar em (0, 10000]");
    }
  }
  if (HasUpstreamMaterial()) {
    if (!std::isfinite(upstreamInnerRadiusMm) || upstreamInnerRadiusMm <= 0.0) {
      throw std::runtime_error(
          "upstream_inner_radius_mm deve ser finito e positivo");
    }
    if (!std::isfinite(upstreamThicknessMm) || upstreamThicknessMm <= 0.0) {
      throw std::runtime_error(
          "upstream_thickness_mm deve ser finita e positiva");
    }
    const double outer = upstreamInnerRadiusMm + upstreamThicknessMm;
    if (outer > kCalorimeterInnerRadiusMm) {
      throw std::runtime_error(
          "o cilindro de material deve terminar antes do PSB (r <= 1460 mm)");
    }
    if (!std::isfinite(upstreamHalfLengthMm) || upstreamHalfLengthMm <= 0.0 ||
        upstreamHalfLengthMm > kWorldHalfLengthMm) {
      throw std::runtime_error(
          "upstream_half_length_mm deve estar em (0, 10000]");
    }
    if (HasSolenoid() && !UpstreamInsideSolenoid() &&
        upstreamInnerRadiusMm < solenoidRadiusMm) {
      throw std::runtime_error(
          "o cilindro de material sobrepõe parcialmente o volume do "
          "solenoide");
    }
  }
  if (timeWindowEnabled) {
    if (!std::isfinite(timeWindowMinNs) || !std::isfinite(timeWindowMaxNs)) {
      throw std::runtime_error(
          "time_window_min_ns e time_window_max_ns devem ser finitos");
    }
    if (timeWindowMinNs > timeWindowMaxNs) {
      throw std::runtime_error(
          "time_window_min_ns não pode ser maior que time_window_max_ns");
    }
  }
  for (const double mean :
       {beamMeanXmm, beamMeanYmm, beamMeanZmm, beamMeanTns}) {
    if (!std::isfinite(mean)) {
      throw std::runtime_error("o centro do feixe deve ser finito");
    }
  }
  if (!std::isfinite(beamZtCorrelation) || beamZtCorrelation < -1.0 ||
      beamZtCorrelation > 1.0) {
    throw std::runtime_error("beam_zt_correlation deve estar em [-1, 1]");
  }
  if (HasZtCorrelation() && (beamSigmaZmm <= 0.0 || beamSigmaTns <= 0.0)) {
    throw std::runtime_error(
        "beam_zt_correlation exige beam_sigma_z_mm e beam_sigma_t_ns "
        "positivos");
  }
  if (HasCrossingAngle()) {
    if (beamCrossingPlane != "x" && beamCrossingPlane != "y") {
      throw std::runtime_error("beam_crossing_plane deve ser x ou y");
    }
    constexpr double kHalfPiUrad = 1.57079632679489661923e6;
    if (!std::isfinite(beamHalfCrossingAngleUrad) ||
        std::abs(beamHalfCrossingAngleUrad) >= kHalfPiUrad) {
      throw std::runtime_error(
          "beam_half_crossing_angle_urad deve ser finito e menor que pi/2 "
          "em módulo");
    }
    if (generatorMode != "pythia") {
      throw std::runtime_error(
          "o ângulo de cruzamento só vale com generator_mode = pythia");
    }
  }
  if (fixedInteractions < 0) {
    throw std::runtime_error("fixed_interactions não pode ser negativo");
  }
  if (!std::isfinite(productionCutMm) || productionCutMm <= 0.0) {
    throw std::runtime_error(
        "production_cut_mm deve ser finito e positivo");
  }
  if (!std::isfinite(beamSigmaXmm) || beamSigmaXmm < 0.0 ||
      !std::isfinite(beamSigmaYmm) || beamSigmaYmm < 0.0 ||
      !std::isfinite(beamSigmaZmm) || beamSigmaZmm < 0.0 ||
      !std::isfinite(beamSigmaTns) || beamSigmaTns < 0.0) {
    throw std::runtime_error(
        "os sigmas do feixe devem ser finitos e não negativos");
  }
  if (endcapCalorimeters) {
    if (HasSolenoid() && solenoidHalfLengthMm > kEndcapFrontZMm) {
      throw std::runtime_error(
          "com endcap_calorimeters, solenoid_half_length_mm deve ser no "
          "máximo 3625, antes do presampler do end-cap");
    }
    if (HasUpstreamMaterial() && upstreamHalfLengthMm > kEndcapFrontZMm) {
      throw std::runtime_error(
          "com endcap_calorimeters, upstream_half_length_mm deve ser no "
          "máximo 3625, antes do presampler do end-cap");
    }
    if (!std::isfinite(maxAbsEta) || maxAbsEta <= 0.0 ||
        maxAbsEta > kEndcapMaxAbsEta) {
      throw std::runtime_error(
          "max_abs_eta deve estar em (0, 4.9] com endcap_calorimeters");
    }
  } else if (!std::isfinite(maxAbsEta) || maxAbsEta <= 0.0 ||
             maxAbsEta > kBarrelMaxAbsEta) {
    throw std::runtime_error(
        "max_abs_eta deve estar em (0, 1.8] para esta geometria");
  }
  if (printEvery <= 0) {
    throw std::runtime_error("print_every deve ser positivo");
  }
  if (generatorMode == "pythia" &&
      !std::filesystem::is_regular_file(pythiaConfig)) {
    throw std::runtime_error("Arquivo PYTHIA inexistente: " +
                             pythiaConfig.string());
  }
  if (singleParticlePdg == 0) {
    throw std::runtime_error("single_particle_pdg não pode ser zero");
  }
  if (!std::isfinite(singleParticleKineticEnergyGeV) ||
      singleParticleKineticEnergyGeV <= 0.0) {
    throw std::runtime_error(
        "single_particle_kinetic_energy_gev deve ser finita e positiva");
  }
  if (!std::isfinite(singleParticleEta) ||
      std::abs(singleParticleEta) > maxAbsEta) {
    throw std::runtime_error(
        "single_particle_eta deve ser finita e respeitar max_abs_eta");
  }
  constexpr double kPi = 3.14159265358979323846;
  if (!std::isfinite(singleParticlePhi) || singleParticlePhi < -kPi ||
      singleParticlePhi > kPi) {
    throw std::runtime_error(
        "single_particle_phi deve estar no intervalo [-pi, pi]");
  }
}

void Configuration::Print(std::ostream& output) const {
  output << std::boolalpha << std::setprecision(12)
         << "config = " << sourceFile << '\n'
         << "generator_mode = " << generatorMode << '\n'
         << "events = " << events << '\n'
         << "first_bcid = " << firstBcid << '\n'
         << "threads = " << threads << '\n'
         << "seed_base = " << seedBase << '\n'
         << "interaction_mode = " << interactionMode << '\n'
         << "mean_interactions = " << meanInteractions << '\n';
  if (!muProfile.empty()) {
    output << "mu_profile = " << muProfile << '\n'
           << "mu_profile_sha256 = " << muProfileSha256 << '\n'
           << "mean_interactions_ignored = true\n";
  }
  output << "fixed_interactions = " << fixedInteractions << '\n'
         << "pythia_config = " << pythiaConfig << '\n'
         << "physics_list = " << physicsList << '\n'
         << "production_cut_mm = " << productionCutMm << '\n';
  if (HasSolenoid()) {
    output << "solenoid_field_tesla = " << solenoidFieldTesla << '\n'
           << "solenoid_radius_mm = " << solenoidRadiusMm << '\n'
           << "solenoid_half_length_mm = " << solenoidHalfLengthMm << '\n';
  }
  if (HasUpstreamMaterial()) {
    output << "upstream_material = " << upstreamMaterial << '\n'
           << "upstream_inner_radius_mm = " << upstreamInnerRadiusMm << '\n'
           << "upstream_thickness_mm = " << upstreamThicknessMm << '\n'
           << "upstream_half_length_mm = " << upstreamHalfLengthMm << '\n'
           << "upstream_in_field = " << UpstreamInsideSolenoid() << '\n';
  }
  if (HasTimeWindow()) {
    output << "time_window_min_ns = " << timeWindowMinNs << '\n'
           << "time_window_max_ns = " << timeWindowMaxNs << '\n';
  }
  output << "beam_sigma_x_mm = " << beamSigmaXmm << '\n'
         << "beam_sigma_y_mm = " << beamSigmaYmm << '\n'
         << "beam_sigma_z_mm = " << beamSigmaZmm << '\n'
         << "beam_sigma_t_ns = " << beamSigmaTns << '\n';
  if (HasBeamCentre()) {
    output << "beam_mean_x_mm = " << beamMeanXmm << '\n'
           << "beam_mean_y_mm = " << beamMeanYmm << '\n'
           << "beam_mean_z_mm = " << beamMeanZmm << '\n'
           << "beam_mean_t_ns = " << beamMeanTns << '\n';
  }
  if (HasZtCorrelation()) {
    output << "beam_zt_correlation = " << beamZtCorrelation << '\n';
  }
  if (HasCrossingAngle()) {
    output << "beam_half_crossing_angle_urad = " << beamHalfCrossingAngleUrad
           << '\n'
           << "beam_crossing_plane = " << beamCrossingPlane << '\n';
  }
  if (endcapCalorimeters) {
    output << "endcap_calorimeters = " << endcapCalorimeters << '\n';
  }
  output << "max_abs_eta = " << maxAbsEta << '\n'
         << "transport_neutrinos = " << transportNeutrinos << '\n'
         << "generator_audit = " << generatorAudit << '\n'
         << "check_overlaps = " << checkOverlaps << '\n'
         << "print_every = " << printEvery << '\n'
         << "single_particle_pdg = " << singleParticlePdg << '\n'
         << "single_particle_kinetic_energy_gev = "
         << singleParticleKineticEnergyGeV << '\n'
         << "single_particle_eta = " << singleParticleEta << '\n'
         << "single_particle_phi = " << singleParticlePhi << '\n'
         << "output = " << outputFile << '\n';
}

std::string Configuration::NormalizedText() const {
  std::ostringstream output;
  Print(output);
  return output.str();
}

void Configuration::WriteManifest() const {
  const auto parent = outputFile.parent_path();
  if (!parent.empty()) {
    std::filesystem::create_directories(parent);
  }
  const std::filesystem::path manifest =
      outputFile.string() + ".manifest.txt";
  std::ofstream output(manifest);
  if (!output) {
    throw std::runtime_error("Não foi possível gravar o manifesto: " +
                             manifest.string());
  }
  output << NormalizedText();
}

}  // namespace pg
