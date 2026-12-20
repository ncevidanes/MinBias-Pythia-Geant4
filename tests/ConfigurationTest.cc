#include "Configuration.hh"

#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <random>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace {

class TemporaryDirectory {
 public:
  TemporaryDirectory() {
    const auto stamp = std::chrono::high_resolution_clock::now()
                           .time_since_epoch()
                           .count();
    path_ = std::filesystem::temp_directory_path() /
            ("minbias-configuration-test-" + std::to_string(stamp));
    if (!std::filesystem::create_directory(path_)) {
      throw std::runtime_error("Could not create temporary directory");
    }
  }

  ~TemporaryDirectory() { std::filesystem::remove_all(path_); }

  const std::filesystem::path& Path() const { return path_; }

 private:
  std::filesystem::path path_;
};

void Require(const bool condition, const std::string& message) {
  if (!condition) {
    throw std::runtime_error(message);
  }
}

void Write(const std::filesystem::path& path, const std::string& text) {
  std::ofstream output(path);
  if (!output) {
    throw std::runtime_error("Could not write " + path.string());
  }
  output << text;
}

std::string ValidConfiguration() {
  return R"(events = 3
first_bcid = 7
threads = 1
seed_base = 512
interaction_mode = poisson
mean_interactions = 1.5
fixed_interactions = 1
pythia_config = pythia.cmnd
physics_list = FTFP_BERT_ATL
production_cut_mm = 1.0
beam_sigma_x_mm = 0.0
beam_sigma_y_mm = 0.0
beam_sigma_z_mm = 0.0
beam_sigma_t_ns = 0.0
max_abs_eta = 1.8
transport_neutrinos = false
generator_audit = true
check_overlaps = true
print_every = 1
output = output.root
)";
}

std::string ValidSingleParticleConfiguration() {
  return R"(generator_mode = single_particle
events = 2
first_bcid = 9
threads = 1
seed_base = 900
physics_list = FTFP_BERT_ATL
production_cut_mm = 1.0
max_abs_eta = 1.8
generator_audit = true
print_every = 1
single_particle_pdg = 11
single_particle_kinetic_energy_gev = 10.0
single_particle_eta = 0.25
single_particle_phi = -1.5
output = single.root
)";
}

void ExpectAccepted(const std::filesystem::path& configPath,
                    const std::string& text) {
  Write(configPath, text);
  try {
    (void)pg::Configuration::Load(configPath);
  } catch (const std::exception& error) {
    throw std::runtime_error(
        "Valid boundary configuration was rejected: " +
        std::string(error.what()));
  }
}

void ExpectRejected(const std::filesystem::path& configPath,
                    const std::string& text,
                    const std::string& expectedMessage) {
  Write(configPath, text);
  try {
    (void)pg::Configuration::Load(configPath);
  } catch (const std::exception& error) {
    Require(std::string(error.what()).find(expectedMessage) !=
                std::string::npos,
            "Unexpected error for rejected configuration: " +
                std::string(error.what()));
    return;
  }
  throw std::runtime_error("Invalid configuration was accepted");
}

std::string Replace(std::string text, const std::string& from,
                    const std::string& to) {
  const auto position = text.find(from);
  Require(position != std::string::npos, "Test fixture token was not found");
  text.replace(position, from.size(), to);
  return text;
}

std::string WithProfile(const std::string& profile) {
  return Replace(ValidConfiguration(), "output = output.root",
                 "output = output.root\nmu_profile = " + profile);
}

// Os vetores do SHA-256 não são perfis válidos: o hash é calculado antes do
// parsing, que deve recusar o conteúdo.
std::string ProfileSha256(const std::filesystem::path& path) {
  std::string sha;
  bool rejected = false;
  try {
    (void)pg::Configuration::ParseMuProfile(path, &sha);
  } catch (const std::exception&) {
    rejected = true;
  }
  Require(rejected, "SHA-256 vector accepted as a profile: " + path.string());
  return sha;
}

}  // namespace

int main() {
  try {
    const TemporaryDirectory temporary;
    const auto configPath = temporary.Path() / "test.conf";
    Write(temporary.Path() / "pythia.cmnd", "SoftQCD:inelastic = on\n");

    Write(configPath, ValidConfiguration());
    const pg::Configuration configuration =
        pg::Configuration::Load(configPath);
    Require(configuration.events == 3, "events changed while parsing");
    Require(configuration.generatorMode == "pythia",
            "legacy configuration did not default to PYTHIA");
    Require(configuration.firstBcid == 7, "first_bcid changed while parsing");
    Require(configuration.generatorAudit,
            "generator_audit changed while parsing");
    Require(configuration.pythiaConfig ==
                std::filesystem::weakly_canonical(
                    temporary.Path() / "pythia.cmnd"),
            "relative PYTHIA path was not resolved from the config directory");

    Write(configPath, ValidSingleParticleConfiguration());
    const pg::Configuration singleParticle =
        pg::Configuration::Load(configPath);
    Require(singleParticle.generatorMode == "single_particle",
            "single-particle generator mode changed while parsing");
    Require(singleParticle.pythiaConfig.empty(),
            "single-particle mode unexpectedly requires a PYTHIA file");
    Require(singleParticle.singleParticlePdg == 11,
            "single-particle PDG changed while parsing");
    Require(singleParticle.singleParticleKineticEnergyGeV == 10.0,
            "single-particle kinetic energy changed while parsing");
    Require(singleParticle.singleParticleEta == 0.25,
            "single-particle eta changed while parsing");
    Require(singleParticle.singleParticlePhi == -1.5,
            "single-particle phi changed while parsing");

    ExpectRejected(configPath,
                   ValidConfiguration() + "generator_audi = true\n",
                   "Chave desconhecida: generator_audi");
    ExpectRejected(configPath,
                   Replace(ValidConfiguration(), "events = 3",
                           "events = 3abc"),
                   "Valor inteiro inválido para events");
    ExpectRejected(configPath,
                   Replace(ValidConfiguration(), "mean_interactions = 1.5",
                           "mean_interactions = nan"),
                   "Valor numérico inválido para mean_interactions");
    ExpectRejected(configPath,
                   Replace(ValidConfiguration(), "beam_sigma_z_mm = 0.0",
                           "beam_sigma_z_mm = -1.0"),
                   "sigmas do feixe");
    ExpectRejected(configPath,
                   Replace(ValidConfiguration(), "first_bcid = 7",
                           "first_bcid = 2147483647"),
                   "intervalo de BCIDs");
    ExpectRejected(configPath,
                   Replace(ValidSingleParticleConfiguration(),
                           "generator_mode = single_particle",
                           "generator_mode = gun"),
                   "generator_mode");
    ExpectRejected(configPath,
                   Replace(ValidSingleParticleConfiguration(),
                           "single_particle_pdg = 11",
                           "single_particle_pdg = 0"),
                   "single_particle_pdg");
    ExpectRejected(configPath,
                   Replace(ValidSingleParticleConfiguration(),
                           "single_particle_kinetic_energy_gev = 10.0",
                           "single_particle_kinetic_energy_gev = 0.0"),
                   "single_particle_kinetic_energy_gev");
    ExpectRejected(configPath,
                   Replace(ValidSingleParticleConfiguration(),
                           "single_particle_eta = 0.25",
                           "single_particle_eta = 2.0"),
                   "single_particle_eta");
    ExpectRejected(configPath,
                   Replace(ValidSingleParticleConfiguration(),
                           "single_particle_phi = -1.5",
                           "single_particle_phi = 4.0"),
                   "single_particle_phi");

    // Structural syntax failures.
    ExpectRejected(configPath,
                   ValidConfiguration() +
                       "this_line_has_no_key_value_separator\n",
                   "esperado 'chave = valor'");
    ExpectRejected(configPath, ValidConfiguration() + " = 1\n",
                   "chave ou valor vazio");
    ExpectRejected(configPath, ValidConfiguration() + "events = \n",
                   "chave ou valor vazio");
    ExpectRejected(configPath, ValidConfiguration() + "events = 4\n",
                   "chave duplicada: events");

    // Required PYTHIA configuration keys.
    ExpectRejected(configPath,
                   Replace(ValidConfiguration(), "events = 3\n", ""),
                   "Chave obrigatória ausente: events");
    ExpectRejected(configPath,
                   Replace(ValidConfiguration(), "threads = 1\n", ""),
                   "Chave obrigatória ausente: threads");
    ExpectRejected(configPath,
                   Replace(ValidConfiguration(), "seed_base = 512\n", ""),
                   "Chave obrigatória ausente: seed_base");
    ExpectRejected(
        configPath,
        Replace(ValidConfiguration(), "interaction_mode = poisson\n", ""),
        "Chave obrigatória ausente: interaction_mode");
    ExpectRejected(
        configPath,
        Replace(ValidConfiguration(), "mean_interactions = 1.5\n", ""),
        "Chave obrigatória ausente: mean_interactions");
    ExpectRejected(configPath,
                   Replace(ValidConfiguration(),
                           "pythia_config = pythia.cmnd\n", ""),
                   "Chave obrigatória ausente: pythia_config");
    ExpectRejected(configPath,
                   Replace(ValidConfiguration(),
                           "physics_list = FTFP_BERT_ATL\n", ""),
                   "Chave obrigatória ausente: physics_list");
    ExpectRejected(configPath,
                   Replace(ValidConfiguration(), "output = output.root\n", ""),
                   "Chave obrigatória ausente: output");

    // Strict boolean parsing.
    ExpectRejected(
        configPath,
        Replace(ValidConfiguration(), "transport_neutrinos = false",
                "transport_neutrinos = perhaps"),
        "Valor booleano inválido para transport_neutrinos");
    ExpectRejected(
        configPath,
        Replace(ValidConfiguration(), "generator_audit = true",
                "generator_audit = enabled"),
        "Valor booleano inválido para generator_audit");
    ExpectRejected(
        configPath,
        Replace(ValidConfiguration(), "check_overlaps = true",
                "check_overlaps = maybe"),
        "Valor booleano inválido para check_overlaps");

    // Integer-domain validation.
    ExpectRejected(configPath,
                   Replace(ValidConfiguration(), "events = 3", "events = 0"),
                   "events deve ser positivo");
    ExpectRejected(configPath,
                   Replace(ValidConfiguration(), "threads = 1",
                           "threads = 0"),
                   "threads deve ser positivo");
    ExpectRejected(configPath,
                   Replace(ValidConfiguration(), "seed_base = 512",
                           "seed_base = 0"),
                   "seed_base deve ser positivo");
    ExpectRejected(configPath,
                   Replace(ValidConfiguration(), "first_bcid = 7",
                           "first_bcid = -1"),
                   "intervalo de BCIDs");
    ExpectRejected(
        configPath,
        Replace(ValidConfiguration(), "events = 3",
                "events = 999999999999999999999999999999"),
        "Valor inteiro inválido para events");

    // Interaction-model validation.
    ExpectRejected(
        configPath,
        Replace(ValidConfiguration(), "interaction_mode = poisson",
                "interaction_mode = random"),
        "interaction_mode deve ser 'poisson' ou 'fixed'");
    ExpectRejected(
        configPath,
        Replace(ValidConfiguration(), "mean_interactions = 1.5",
                "mean_interactions = -0.1"),
        "mean_interactions deve ser finito e não negativo");
    ExpectRejected(
        configPath,
        Replace(ValidConfiguration(), "fixed_interactions = 1",
                "fixed_interactions = -1"),
        "fixed_interactions não pode ser negativo");
    ExpectRejected(
        configPath,
        Replace(ValidConfiguration(), "mean_interactions = 1.5",
                "mean_interactions = inf"),
        "Valor numérico inválido para mean_interactions");

    // Geometry and run-control limits.
    ExpectRejected(
        configPath,
        Replace(ValidConfiguration(), "production_cut_mm = 1.0",
                "production_cut_mm = 0.0"),
        "production_cut_mm deve ser finito e positivo");
    ExpectRejected(configPath,
                   Replace(ValidConfiguration(), "max_abs_eta = 1.8",
                           "max_abs_eta = 0.0"),
                   "max_abs_eta deve estar em (0, 1.8]");
    ExpectRejected(configPath,
                   Replace(ValidConfiguration(), "max_abs_eta = 1.8",
                           "max_abs_eta = 1.8001"),
                   "max_abs_eta deve estar em (0, 1.8]");
    ExpectRejected(configPath,
                   Replace(ValidConfiguration(), "print_every = 1",
                           "print_every = 0"),
                   "print_every deve ser positivo");
    ExpectRejected(
        configPath,
        Replace(ValidConfiguration(), "beam_sigma_t_ns = 0.0",
                "beam_sigma_t_ns = -0.1"),
        "sigmas do feixe");

    // File validation.
    ExpectRejected(
        configPath,
        Replace(ValidConfiguration(), "pythia_config = pythia.cmnd",
                "pythia_config = definitely-missing-pythia.cmnd"),
        "Arquivo PYTHIA inexistente");

    // Mandatory single-particle parameters.
    ExpectRejected(
        configPath,
        Replace(ValidSingleParticleConfiguration(),
                "single_particle_pdg = 11\n", ""),
        "Chave obrigatória ausente: single_particle_pdg");
    ExpectRejected(
        configPath,
        Replace(ValidSingleParticleConfiguration(),
                "single_particle_kinetic_energy_gev = 10.0\n", ""),
        "Chave obrigatória ausente: single_particle_kinetic_energy_gev");
    ExpectRejected(
        configPath,
        Replace(ValidSingleParticleConfiguration(),
                "single_particle_eta = 0.25\n", ""),
        "Chave obrigatória ausente: single_particle_eta");
    ExpectRejected(
        configPath,
        Replace(ValidSingleParticleConfiguration(),
                "single_particle_phi = -1.5\n", ""),
        "Chave obrigatória ausente: single_particle_phi");

    // Valid boundary regression matrix.
    ExpectAccepted(
        configPath,
        Replace(ValidConfiguration(), "events = 3", "events = 1"));

    ExpectAccepted(
        configPath,
        Replace(ValidConfiguration(), "first_bcid = 7",
                "first_bcid = 0"));

    ExpectAccepted(
        configPath,
        Replace(
            Replace(ValidConfiguration(), "events = 3", "events = 1"),
            "first_bcid = 7", "first_bcid = 2147483647"));

    ExpectAccepted(
        configPath,
        Replace(ValidConfiguration(), "seed_base = 512",
                "seed_base = 1"));

    ExpectAccepted(
        configPath,
        Replace(ValidConfiguration(), "mean_interactions = 1.5",
                "mean_interactions = 0.0"));

    ExpectAccepted(
        configPath,
        Replace(ValidConfiguration(), "fixed_interactions = 1",
                "fixed_interactions = 0"));

    ExpectAccepted(
        configPath,
        Replace(ValidConfiguration(), "production_cut_mm = 1.0",
                "production_cut_mm = 1e-300"));

    ExpectAccepted(
        configPath,
        Replace(ValidConfiguration(), "transport_neutrinos = false",
                "transport_neutrinos = yes"));

    ExpectAccepted(
        configPath,
        Replace(ValidConfiguration(), "generator_audit = true",
                "generator_audit = 1"));

    ExpectAccepted(
        configPath,
        Replace(ValidConfiguration(), "check_overlaps = true",
                "check_overlaps = 0"));

    ExpectAccepted(
        configPath,
        Replace(ValidSingleParticleConfiguration(),
                "single_particle_pdg = 11",
                "single_particle_pdg = -11"));

    ExpectAccepted(
        configPath,
        Replace(ValidSingleParticleConfiguration(),
                "single_particle_kinetic_energy_gev = 10.0",
                "single_particle_kinetic_energy_gev = 1e-300"));

    ExpectAccepted(
        configPath,
        Replace(ValidSingleParticleConfiguration(),
                "single_particle_eta = 0.25",
                "single_particle_eta = 1.8"));

    ExpectAccepted(
        configPath,
        Replace(ValidSingleParticleConfiguration(),
                "single_particle_eta = 0.25",
                "single_particle_eta = -1.8"));

    ExpectAccepted(
        configPath,
        Replace(ValidSingleParticleConfiguration(),
                "single_particle_phi = -1.5",
                "single_particle_phi = 3.14159265358979323846"));

    ExpectAccepted(
        configPath,
        Replace(ValidSingleParticleConfiguration(),
                "single_particle_phi = -1.5",
                "single_particle_phi = -3.14159265358979323846"));

    // Perfil de μ por BCID (lacuna 10). A configuração válida cobre os
    // BCIDs 7 a 9.
    {
      const auto& dir = temporary.Path();
      Require(configuration.muProfile.empty() &&
                  configuration.NormalizedText().find("mu_profile") ==
                      std::string::npos &&
                  configuration.MuForBcid(123) == 1.5,
              "configuration without mu_profile changed");

      // SHA-256: vetores do FIPS 180-2 e conteúdo vazio.
      Write(dir / "abc.txt", "abc");
      Require(ProfileSha256(dir / "abc.txt") ==
                  "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad",
              "SHA-256 of 'abc'");
      Write(dir / "two-blocks.txt",
            "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq");
      Require(ProfileSha256(dir / "two-blocks.txt") ==
                  "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1",
              "SHA-256 of the 56-byte vector");
      Write(dir / "million.txt", std::string(1000000, 'a'));
      Require(ProfileSha256(dir / "million.txt") ==
                  "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0",
              "SHA-256 of one million 'a'");
      Write(dir / "empty.txt", "");
      Require(ProfileSha256(dir / "empty.txt") ==
                  "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855",
              "SHA-256 of empty content");

      Write(dir / "profile.txt", "7 0\n8 1.5\n9 50\n");
      Write(configPath, WithProfile("profile.txt"));
      const pg::Configuration profiled = pg::Configuration::Load(configPath);
      Require(profiled.MuForBcid(7) == 0.0 && profiled.MuForBcid(8) == 1.5 &&
                  profiled.MuForBcid(9) == 50.0,
              "profile values not used per BCID");
      Require(profiled.muProfileSha256 ==
                  "bff88e8fa98033b9988319f81d6305b8d73a2620daad679461a38ee02808388e",
              "profile SHA-256 not recorded");
      const std::string text = profiled.NormalizedText();
      Require(text.find("mean_interactions = 1.5\nmu_profile = ") !=
                      std::string::npos &&
                  text.find("mu_profile_sha256 = bff88e8fa98033b9988319f81d6305b8d73a2620daad679461a38ee02808388e\n") !=
                      std::string::npos &&
                  text.find("mean_interactions_ignored = true\n") !=
                      std::string::npos,
              "normalized configuration does not record the profile");
      bool missingThrew = false;
      try {
        (void)profiled.MuForBcid(10);
      } catch (const std::exception& error) {
        missingThrew = std::string(error.what()).find("BCID ausente do perfil de μ: 10") !=
                       std::string::npos;
      }
      Require(missingThrew, "MuForBcid accepted a BCID outside the profile");

      pg::Configuration extended = profiled;
      extended.events = 4;
      bool extendedThrew = false;
      try {
        extended.Validate();
      } catch (const std::exception& error) {
        extendedThrew = std::string(error.what()).find("BCID ausente do perfil de μ: 10") !=
                        std::string::npos;
      }
      Require(extendedThrew,
              "Validate accepted a run longer than the profile");

      Write(dir / "commented.txt",
            "# perfil\n\n  5 3.0  # antes\n7 2\n8 2.5\n9 0.25\n10 1\n");
      ExpectAccepted(configPath, WithProfile("commented.txt"));

      const std::pair<std::string, std::string> invalid[] = {
          {"7 1\n7 2\n8 1\n9 1\n", "BCID repetido no perfil de μ: 7"},
          {"7 1\n8 1\n", "BCID ausente do perfil de μ: 9"},
          {"7 1\n8 -0.5\n9 1\n", "μ negativo no perfil: -0.5"},
          {"7 1\n8 nan\n9 1\n", "Valor numérico inválido para mu"},
          {"7 1\n8 x\n9 1\n", "Valor numérico inválido para mu"},
          {"7 1\n8.5 1\n9 1\n", "Valor inteiro inválido para bcid"},
          {"-1 1\n7 1\n8 1\n9 1\n", "BCID negativo no perfil de μ"},
          {"7 1 2\n8 1\n9 1\n", "esperado 'bcid mu'"},
          {"7\n8 1\n9 1\n", "esperado 'bcid mu'"},
          {"# só comentário\n", "Perfil de μ vazio"},
      };
      int index = 0;
      for (const auto& [content, message] : invalid) {
        const std::string name = "invalid" + std::to_string(index++) + ".txt";
        Write(dir / name, content);
        ExpectRejected(configPath, WithProfile(name), message);
      }
      ExpectRejected(configPath, WithProfile("missing.txt"),
                     "Não foi possível abrir o perfil de μ");
      ExpectRejected(configPath,
                     Replace(WithProfile("profile.txt"),
                             "interaction_mode = poisson",
                             "interaction_mode = fixed"),
                     "mu_profile exige interaction_mode = poisson");
      Write(dir / "single.txt", "9 1\n10 1\n");
      ExpectRejected(configPath,
                     ValidSingleParticleConfiguration() +
                         "mu_profile = single.txt\n",
                     "mu_profile exige generator_mode = pythia");
    }

    // Campo solenoidal e material à frente do calorímetro (lacuna 7).
    {
      const std::string solenoid =
          "solenoid_field_tesla = 2.0\nsolenoid_radius_mm = 1200\n"
          "solenoid_half_length_mm = 2900\n";
      const std::string upstream =
          "upstream_material = G4_Al\nupstream_inner_radius_mm = 1100\n"
          "upstream_thickness_mm = 50\nupstream_half_length_mm = 2800\n";

      Write(configPath, ValidConfiguration());
      const auto plain = pg::Configuration::Load(configPath);
      Require(!plain.HasSolenoid() && !plain.HasUpstreamMaterial() &&
                  plain.NormalizedText().find("solenoid") ==
                      std::string::npos &&
                  plain.NormalizedText().find("upstream") ==
                      std::string::npos,
              "field or material active without keys");
      ExpectAccepted(configPath,
                     ValidConfiguration() + "solenoid_field_tesla = 0\n");
      Write(configPath, ValidConfiguration() + "solenoid_field_tesla = 0\n");
      Require(pg::Configuration::Load(configPath).NormalizedText() ==
                  plain.NormalizedText(),
              "solenoid_field_tesla = 0 changed the normalized text");

      Write(configPath, ValidConfiguration() + solenoid + upstream);
      const auto both = pg::Configuration::Load(configPath);
      const std::string text = both.NormalizedText();
      Require(both.HasSolenoid() && both.HasUpstreamMaterial() &&
                  both.UpstreamInsideSolenoid(),
              "inner material cylinder not placed in the solenoid");
      Require(text.find("production_cut_mm = 1\n"
                        "solenoid_field_tesla = 2\n"
                        "solenoid_radius_mm = 1200\n"
                        "solenoid_half_length_mm = 2900\n"
                        "upstream_material = G4_Al\n"
                        "upstream_inner_radius_mm = 1100\n"
                        "upstream_thickness_mm = 50\n"
                        "upstream_half_length_mm = 2800\n"
                        "upstream_in_field = true\n"
                        "beam_sigma_x_mm") != std::string::npos,
              "unexpected normalized field and material lines:\n" + text);

      // Material fora do raio do solenoide, encostado nele e no PSB.
      Write(configPath,
            ValidConfiguration() + solenoid +
                Replace(Replace(upstream, "inner_radius_mm = 1100",
                                "inner_radius_mm = 1200"),
                        "thickness_mm = 50", "thickness_mm = 260"));
      const auto outside = pg::Configuration::Load(configPath);
      Require(!outside.UpstreamInsideSolenoid() &&
                  outside.NormalizedText().find("upstream_in_field = false") !=
                      std::string::npos,
              "outer material cylinder reported inside the field");
      // Corte de tempo no campo: só com solenoide, em volume com campo, para
      // partícula carregada e tempo estritamente acima de kFieldMaxTimeNs.
      {
        const double cut = pg::Configuration::kFieldMaxTimeNs;
        Require(cut == 10000.0, "field time cut is not 10000 ns");
        Require(both.KillsInField(true, -1.0, cut + 1.0) &&
                    both.KillsInField(true, 1.0, 1.0e9),
                "charged particle past the cut not killed in the field");
        Require(!both.KillsInField(true, -1.0, cut) &&
                    !both.KillsInField(true, -1.0, cut - 1.0),
                "particle killed at or before the cut");
        Require(!both.KillsInField(true, 0.0, cut + 1.0),
                "neutral particle killed by the field time cut");
        Require(!both.KillsInField(false, -1.0, cut + 1.0),
                "particle killed outside the field volumes");
      }
      // Só material, e só campo encostado no PSB.
      Write(configPath, ValidConfiguration() + upstream);
      Require(!pg::Configuration::Load(configPath).UpstreamInsideSolenoid(),
              "material without solenoid reported inside the field");
      Require(!pg::Configuration::Load(configPath).KillsInField(true, -1.0, 1.0e9),
              "field time cut active without solenoid");
      ExpectAccepted(configPath,
                     ValidConfiguration() +
                         Replace(solenoid, "radius_mm = 1200",
                                 "radius_mm = 1460"));
      ExpectAccepted(configPath, ValidSingleParticleConfiguration() +
                                     solenoid + upstream);
      ExpectAccepted(configPath, ValidConfiguration() +
                                     Replace(solenoid, "tesla = 2.0",
                                             "tesla = -2.0"));

      const std::pair<std::string, std::string> invalid[] = {
          {"solenoid_radius_mm = 1200\n",
           "solenoid_radius_mm exige solenoid_field_tesla diferente de 0"},
          {"solenoid_field_tesla = 0\nsolenoid_half_length_mm = 10\n",
           "solenoid_half_length_mm exige solenoid_field_tesla"},
          {"solenoid_field_tesla = 2\nsolenoid_half_length_mm = 10\n",
           "Chave obrigatória ausente: solenoid_radius_mm"},
          {"solenoid_field_tesla = 2\nsolenoid_radius_mm = 10\n",
           "Chave obrigatória ausente: solenoid_half_length_mm"},
          {"solenoid_field_tesla = nan\n", "solenoid_field_tesla"},
          {Replace(solenoid, "radius_mm = 1200", "radius_mm = 1460.5"),
           "solenoid_radius_mm deve estar em (0, 1460]"},
          {Replace(solenoid, "radius_mm = 1200", "radius_mm = 0"),
           "solenoid_radius_mm deve estar em (0, 1460]"},
          {Replace(solenoid, "half_length_mm = 2900",
                   "half_length_mm = 10001"),
           "solenoid_half_length_mm deve estar em (0, 10000]"},
          {"upstream_thickness_mm = 5\n",
           "upstream_thickness_mm exige upstream_material"},
          {Replace(upstream, "upstream_half_length_mm = 2800\n", ""),
           "Chave obrigatória ausente: upstream_half_length_mm"},
          {Replace(upstream, "inner_radius_mm = 1100", "inner_radius_mm = 0"),
           "upstream_inner_radius_mm deve ser finito e positivo"},
          {Replace(upstream, "thickness_mm = 50", "thickness_mm = -1"),
           "upstream_thickness_mm deve ser finita e positiva"},
          {Replace(upstream, "thickness_mm = 50", "thickness_mm = 361"),
           "o cilindro de material deve terminar antes do PSB"},
          {Replace(upstream, "half_length_mm = 2800", "half_length_mm = 0"),
           "upstream_half_length_mm deve estar em (0, 10000]"},
          {solenoid + Replace(upstream, "thickness_mm = 50",
                              "thickness_mm = 150"),
           "sobrepõe parcialmente o volume do solenoide"},
          {solenoid + Replace(upstream, "half_length_mm = 2800",
                              "half_length_mm = 3000"),
           "sobrepõe parcialmente o volume do solenoide"},
      };
      for (const auto& [keys, message] : invalid) {
        ExpectRejected(configPath, ValidConfiguration() + keys, message);
      }
    }

    // Janela de integração (lacuna 2).
    {
      const std::string window =
          "time_window_min_ns = -12.5\ntime_window_max_ns = 25\n";

      Write(configPath, ValidConfiguration());
      const auto plain = pg::Configuration::Load(configPath);
      Require(!plain.HasTimeWindow() &&
                  plain.NormalizedText().find("time_window") ==
                      std::string::npos,
              "time window active without keys");
      Require(plain.InTimeWindow(-1.0e300) && plain.InTimeWindow(1.0e300),
              "disabled time window rejected a time");

      Write(configPath, ValidConfiguration() + window);
      const auto windowed = pg::Configuration::Load(configPath);
      Require(windowed.HasTimeWindow() && windowed.timeWindowMinNs == -12.5 &&
                  windowed.timeWindowMaxNs == 25.0,
              "time window keys not loaded");
      Require(windowed.InTimeWindow(-12.5) && windowed.InTimeWindow(0.0) &&
                  windowed.InTimeWindow(25.0),
              "time window must be closed at both ends");
      Require(!windowed.InTimeWindow(-12.5000001) &&
                  !windowed.InTimeWindow(25.0000001),
              "time outside the window accepted");
      Require(windowed.NormalizedText().find("time_window_min_ns = -12.5\n"
                                             "time_window_max_ns = 25\n") !=
                  std::string::npos,
              "time window missing from the normalized text");
      ExpectAccepted(configPath,
                     ValidConfiguration() +
                         "time_window_min_ns = 5\ntime_window_max_ns = 5\n");

      const std::vector<std::pair<std::string, std::string>> invalid{
          {"time_window_min_ns = 0\n",
           "time_window_min_ns exige time_window_max_ns"},
          {"time_window_max_ns = 25\n",
           "time_window_max_ns exige time_window_min_ns"},
          {"time_window_min_ns = 30\ntime_window_max_ns = 25\n",
           "time_window_min_ns não pode ser maior que time_window_max_ns"},
          {"time_window_min_ns = nan\ntime_window_max_ns = 25\n",
           "time_window_min_ns"},
          {"time_window_min_ns = 0\ntime_window_max_ns = inf\n",
           "time_window_max_ns"},
          {"time_window_min_ns = zero\ntime_window_max_ns = 25\n",
           "time_window_min_ns"},
      };
      for (const auto& [keys, message] : invalid) {
        ExpectRejected(configPath, ValidConfiguration() + keys, message);
      }

      pg::Configuration direct = windowed;
      direct.timeWindowMaxNs = std::numeric_limits<double>::infinity();
      bool rejected = false;
      try {
        direct.Validate();
      } catch (const std::exception& error) {
        rejected = std::string(error.what()).find("devem ser finitos") !=
                   std::string::npos;
      }
      Require(rejected, "Validate accepted a non-finite time window");
    }

    // Calorímetros do end-cap (lacuna 8): false é igual à chave ausente;
    // true entra no texto normalizado, permite max_abs_eta até 4,9 e exige
    // solenoide e material antes do presampler do end-cap.
    {
      Write(configPath, ValidConfiguration());
      const auto plain = pg::Configuration::Load(configPath);
      Write(configPath, ValidConfiguration() + "endcap_calorimeters = false\n");
      const auto explicitOff = pg::Configuration::Load(configPath);
      Require(!plain.endcapCalorimeters && !explicitOff.endcapCalorimeters,
              "end-cap enabled without the key set to true");
      Require(explicitOff.NormalizedText() == plain.NormalizedText() &&
                  plain.NormalizedText().find("endcap") == std::string::npos,
              "endcap_calorimeters = false changed the normalized text");

      const std::string endcap =
          Replace(ValidConfiguration(), "max_abs_eta = 1.8",
                  "max_abs_eta = 4.9") +
          "endcap_calorimeters = true\n";
      Write(configPath, endcap);
      const auto on = pg::Configuration::Load(configPath);
      Require(on.endcapCalorimeters && on.maxAbsEta == 4.9,
              "endcap_calorimeters = true not loaded");
      Require(on.NormalizedText().find("endcap_calorimeters = true\n") !=
                  std::string::npos,
              "endcap_calorimeters = true missing from the normalized text");
      ExpectRejected(configPath,
                     Replace(endcap, "max_abs_eta = 4.9",
                             "max_abs_eta = 4.9001"),
                     "(0, 4.9]");
      ExpectRejected(configPath,
                     Replace(ValidConfiguration(), "max_abs_eta = 1.8",
                             "max_abs_eta = 3.2"),
                     "(0, 1.8]");
      const std::string solenoid =
          "solenoid_field_tesla = 2\nsolenoid_radius_mm = 1150\n";
      Write(configPath,
            endcap + solenoid + "solenoid_half_length_mm = 3625\n");
      Require(pg::Configuration::Load(configPath).HasSolenoid(),
              "solenoid ending at the end-cap presampler rejected");
      ExpectRejected(configPath,
                     endcap + solenoid + "solenoid_half_length_mm = 3626\n",
                     "solenoid_half_length_mm deve ser no");
      ExpectRejected(configPath,
                     endcap +
                         "upstream_material = G4_Al\n"
                         "upstream_inner_radius_mm = 1150\n"
                         "upstream_thickness_mm = 50\n"
                         "upstream_half_length_mm = 3700\n",
                     "upstream_half_length_mm deve ser no");
      ExpectRejected(configPath,
                     ValidConfiguration() + "endcap_calorimeters = sim\n",
                     "endcap_calorimeters");
    }

    // Região luminosa (lacuna 3).
    {
      Write(configPath, ValidConfiguration());
      const auto plain = pg::Configuration::Load(configPath);
      const std::string plainText = plain.NormalizedText();
      Require(!plain.HasLuminousRegionModel() &&
                  plainText.find("beam_mean") == std::string::npos &&
                  plainText.find("beam_zt") == std::string::npos &&
                  plainText.find("crossing") == std::string::npos,
              "luminous region active without keys");
      const auto same = plain.CollisionPoint(-0.0, 1.25, -3.5, 0.75);
      Require(std::signbit(same[0]) && same[0] == 0.0 && same[1] == 1.25 &&
                  same[2] == -3.5 && same[3] == 0.75,
              "disabled luminous region changed the draws");

      const std::string centre =
          "beam_mean_x_mm = -0.75\nbeam_mean_y_mm = -0.62\n"
          "beam_mean_z_mm = 3\nbeam_mean_t_ns = 0.5\n";
      Write(configPath, ValidConfiguration() + centre);
      const auto centred = pg::Configuration::Load(configPath);
      Require(centred.HasBeamCentre() && !centred.HasZtCorrelation() &&
                  !centred.HasCrossingAngle(),
              "beam centre keys not loaded");
      const auto shifted = centred.CollisionPoint(0.0, 0.0, 0.0, 0.0);
      Require(shifted[0] == -0.75 && shifted[1] == -0.62 &&
                  shifted[2] == 3.0 && shifted[3] == 0.5,
              "beam centre not applied");
      Require(centred.NormalizedText().find(
                  "beam_mean_x_mm = -0.75\nbeam_mean_y_mm = -0.62\n"
                  "beam_mean_z_mm = 3\nbeam_mean_t_ns = 0.5\n") !=
                  std::string::npos,
              "beam centre missing from the normalized text");

      const std::string sigmas = Replace(
          Replace(ValidConfiguration(), "beam_sigma_z_mm = 0.0",
                  "beam_sigma_z_mm = 2.0"),
          "beam_sigma_t_ns = 0.0", "beam_sigma_t_ns = 0.5");
      Write(configPath, sigmas + "beam_zt_correlation = 0.6\n");
      const auto correlated = pg::Configuration::Load(configPath);
      Require(correlated.HasZtCorrelation() && !correlated.HasBeamCentre(),
              "z-t correlation not loaded");
      const auto mixed = correlated.CollisionPoint(0.0, 0.0, 1.0, 1.0);
      Require(mixed[2] == 1.0 &&
                  std::abs(mixed[3] - (0.6 * 0.25 + 0.8)) < 1.0e-15,
              "z-t correlation formula");
      Require(correlated.NormalizedText().find("beam_zt_correlation = 0.6\n") !=
                  std::string::npos,
              "z-t correlation missing from the normalized text");
      {
        std::mt19937_64 engine(20261217ULL);
        std::normal_distribution<double> drawZ(0.0, 2.0);
        std::normal_distribution<double> drawT(0.0, 0.5);
        constexpr int kSamples = 200000;
        double sumZ = 0.0, sumT = 0.0, sumZZ = 0.0, sumTT = 0.0, sumZT = 0.0;
        for (int sample = 0; sample < kSamples; ++sample) {
          const double gz = drawZ(engine);
          const double gt = drawT(engine);
          const auto point = correlated.CollisionPoint(0.0, 0.0, gz, gt);
          sumZ += point[2];
          sumT += point[3];
          sumZZ += point[2] * point[2];
          sumTT += point[3] * point[3];
          sumZT += point[2] * point[3];
        }
        const double n = kSamples;
        const double varZ = sumZZ / n - (sumZ / n) * (sumZ / n);
        const double varT = sumTT / n - (sumT / n) * (sumT / n);
        const double cov = sumZT / n - (sumZ / n) * (sumT / n);
        const double rho = cov / std::sqrt(varZ * varT);
        // Erro padrão de rho perto de (1 - rho^2) / sqrt(n) = 0.0014.
        Require(std::abs(rho - 0.6) < 0.01, "sampled z-t correlation");
        Require(std::abs(std::sqrt(varT) - 0.5) < 0.005,
                "z-t correlation changed sigma_t");
      }
      ExpectAccepted(configPath, sigmas + "beam_zt_correlation = 1\n");
      ExpectAccepted(configPath, sigmas + "beam_zt_correlation = -1\n");

      const std::string crossing =
          "beam_half_crossing_angle_urad = 160\nbeam_crossing_plane = y\n";
      Write(configPath, ValidConfiguration() + crossing);
      const auto crossed = pg::Configuration::Load(configPath);
      Require(crossed.HasCrossingAngle() && crossed.HasLuminousRegionModel() &&
                  crossed.beamCrossingPlane == "y" &&
                  crossed.beamHalfCrossingAngleUrad == 160.0,
              "crossing angle not loaded");
      Require(crossed.NormalizedText().find(
                  "beam_half_crossing_angle_urad = 160\n"
                  "beam_crossing_plane = y\n") != std::string::npos,
              "crossing angle missing from the normalized text");
      const double alpha = 160.0e-6;
      Require(std::abs(crossed.CrossingBoostBeta(1.0) - std::sin(alpha)) <
                  1.0e-18,
              "crossing boost for massless beams");
      // Feixe do centro de massa (0, 0, p, E) com p / E = 0.99, levado pelo
      // boost transversal: p_perp / p_z deve ser tan(alpha).
      for (const double velocity : {0.99, 0.999999995}) {
        const double beta = crossed.CrossingBoostBeta(velocity);
        const double gamma = 1.0 / std::sqrt(1.0 - beta * beta);
        const double energy = 7000.0;
        const double pz = velocity * energy;
        const double pPerp = gamma * beta * energy;
        Require(std::abs(pPerp / pz - std::tan(alpha)) < 1.0e-15,
                "crossing boost does not give the half angle");
      }
      Write(configPath,
            ValidConfiguration() +
                "beam_half_crossing_angle_urad = -160\nbeam_crossing_plane = x\n");
      Require(pg::Configuration::Load(configPath).CrossingBoostBeta(1.0) < 0.0,
              "negative crossing angle must boost towards -axis");

      const std::vector<std::pair<std::string, std::string>> invalid{
          {"beam_mean_x_mm = nan\n", "beam_mean_x_mm"},
          {"beam_mean_t_ns = inf\n", "beam_mean_t_ns"},
          {"beam_mean_z_mm = zero\n", "beam_mean_z_mm"},
          {"beam_zt_correlation = 0.5\n",
           "beam_zt_correlation exige beam_sigma_z_mm e beam_sigma_t_ns"},
          {"beam_half_crossing_angle_urad = 160\n",
           "beam_half_crossing_angle_urad exige beam_crossing_plane"},
          {"beam_crossing_plane = y\n",
           "beam_crossing_plane exige beam_half_crossing_angle_urad"},
          {"beam_half_crossing_angle_urad = 160\nbeam_crossing_plane = z\n",
           "beam_crossing_plane deve ser x ou y"},
          {"beam_half_crossing_angle_urad = 2e6\nbeam_crossing_plane = x\n",
           "beam_half_crossing_angle_urad deve ser finito"},
          {"beam_half_crossing_angle_urad = nan\nbeam_crossing_plane = x\n",
           "beam_half_crossing_angle_urad"},
      };
      for (const auto& [keys, message] : invalid) {
        ExpectRejected(configPath, ValidConfiguration() + keys, message);
      }
      ExpectRejected(configPath, sigmas + "beam_zt_correlation = 1.5\n",
                     "beam_zt_correlation deve estar em [-1, 1]");
      ExpectRejected(configPath, sigmas + "beam_zt_correlation = nan\n",
                     "beam_zt_correlation");
      ExpectRejected(configPath, ValidSingleParticleConfiguration() + crossing,
                     "o ângulo de cruzamento só vale com generator_mode");
      ExpectAccepted(configPath, ValidSingleParticleConfiguration() + centre);

      pg::Configuration direct = centred;
      direct.beamMeanYmm = std::numeric_limits<double>::quiet_NaN();
      bool rejected = false;
      try {
        direct.Validate();
      } catch (const std::exception& error) {
        rejected = std::string(error.what()).find("o centro do feixe deve ser finito") !=
                   std::string::npos;
      }
      Require(rejected, "Validate accepted a non-finite beam centre");
    }

    std::cout << "Configuration tests passed" << std::endl;
    return 0;
  } catch (const std::exception& error) {
    std::cerr << "Configuration test failed: " << error.what() << std::endl;
    return 1;
  }
}
