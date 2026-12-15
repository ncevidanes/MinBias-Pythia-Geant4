#include <TBranch.h>
#include <TFile.h>
#include <TLeaf.h>
#include <TLeafC.h>
#include <TObjArray.h>
#include <TTree.h>

#include <algorithm>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <map>
#include <memory>
#include <set>
#include <sstream>
#include <string>
#include <vector>

// Uso:
//   root -l -b -q 'scripts/check_blocks.C("lista.txt")'
//
// lista.txt traz um arquivo ROOT por linha (linhas vazias são ignoradas), na
// ordem que for. Verifica se os arquivos formam uma produção única dividida
// em blocos com --first-bcid (lacuna 11 do plano de reorganização):
//
// - cada arquivo tem events, hits, generator e metadata, e metadata tem uma
//   entrada;
// - events tem metadata.events entradas, e os bcid são exatamente
//   first_bcid, first_bcid+1, ..., cada um uma vez, em qualquer ordem (com
//   threads > 1 a ordem de gravação não segue o BCID);
// - todo bcid de hits e de generator cai no intervalo do próprio bloco;
// - os metadados são iguais em todos os blocos, exceto os operacionais
//   (events, first_bcid, threads, output_file, config_file) e, em
//   normalized_config, as linhas config, events, first_bcid, threads e
//   output. git_commit e git_describe precisam ser iguais;
// - ordenados por first_bcid, os blocos são contíguos, sem lacuna nem
//   sobreposição.
//
// Lê só a coluna bcid de events, hits e generator; não carrega o arquivo na
// memória. Não substitui audit_root.C, que confere o esquema de cada arquivo.
// A última linha é BLOCKS_RESULT=PASS ou BLOCKS_RESULT=FAIL.

namespace {

const std::set<std::string> kOperationalMetadata = {
    "events", "first_bcid", "threads", "output_file", "config_file",
    "normalized_config"};
const std::set<std::string> kOperationalConfigKeys = {
    "config", "events", "first_bcid", "threads", "output"};

class Result {
 public:
  void Fail(const std::string& message) {
    ++failures_;
    std::cerr << "[FAIL] " << message << '\n';
  }
  int Failures() const { return failures_; }

 private:
  int failures_ = 0;
};

TLeaf* FindOnlyLeaf(TBranch& branch) {
  if (auto* leaf = branch.GetLeaf(branch.GetName())) {
    return leaf;
  }
  TObjArray* leaves = branch.GetListOfLeaves();
  if (leaves && leaves->GetEntries() == 1) {
    return static_cast<TLeaf*>(leaves->At(0));
  }
  return nullptr;
}

std::string LeafText(TLeaf& leaf) {
  if (auto* text = dynamic_cast<TLeafC*>(&leaf)) {
    return text->GetValueString();
  }
  char buffer[64];
  std::snprintf(buffer, sizeof(buffer), "%.17g", leaf.GetValue());
  return buffer;
}

// Remove de normalized_config as linhas "chave = valor" operacionais.
std::string PhysicsConfig(const std::string& normalized) {
  std::stringstream input(normalized);
  std::string line;
  std::string output;
  while (std::getline(input, line)) {
    const auto equal = line.find(" = ");
    const std::string key = equal == std::string::npos ? line : line.substr(0, equal);
    if (kOperationalConfigKeys.count(key) != 0) {
      continue;
    }
    output += line + '\n';
  }
  return output;
}

struct Block {
  std::string path;
  long long firstBcid = -1;
  long long events = -1;
  std::map<std::string, std::string> metadata;
  std::string physicsConfig;
};

bool ReadMetadata(TFile& file, Block& block, Result& result) {
  auto* metadata = file.Get<TTree>("metadata");
  if (!metadata) {
    result.Fail(block.path + ": TTree ausente: metadata");
    return false;
  }
  if (metadata->GetEntries() != 1) {
    result.Fail(block.path + ": metadata deveria ter 1 entrada");
    return false;
  }
  metadata->GetEntry(0);
  TObjArray* branches = metadata->GetListOfBranches();
  for (int index = 0; index < branches->GetEntries(); ++index) {
    auto* branch = static_cast<TBranch*>(branches->At(index));
    TLeaf* leaf = FindOnlyLeaf(*branch);
    if (!leaf) {
      result.Fail(block.path + ": metadata." + branch->GetName() +
                  ": folha não encontrada");
      return false;
    }
    block.metadata[branch->GetName()] = LeafText(*leaf);
  }
  for (const char* name : {"events", "first_bcid", "normalized_config"}) {
    if (block.metadata.count(name) == 0) {
      result.Fail(block.path + ": metadata sem " + name);
      return false;
    }
  }
  block.events = std::stoll(block.metadata["events"]);
  block.firstBcid = std::stoll(block.metadata["first_bcid"]);
  block.physicsConfig = PhysicsConfig(block.metadata["normalized_config"]);
  if (block.events <= 0 || block.firstBcid < 0) {
    result.Fail(block.path + ": events ou first_bcid inválido em metadata");
    return false;
  }
  return true;
}

TLeaf* BcidLeaf(TTree& tree, const std::string& path, Result& result) {
  TBranch* branch = tree.GetBranch("bcid");
  TLeaf* leaf = branch ? FindOnlyLeaf(*branch) : nullptr;
  if (!leaf) {
    result.Fail(path + ": " + tree.GetName() + ".bcid ausente");
    return nullptr;
  }
  tree.SetBranchStatus("*", false);
  tree.SetBranchStatus("bcid", true);
  return leaf;
}

void CheckEvents(TFile& file, const Block& block, Result& result) {
  auto* events = file.Get<TTree>("events");
  if (!events) {
    result.Fail(block.path + ": TTree ausente: events");
    return;
  }
  if (events->GetEntries() != block.events) {
    result.Fail(block.path + ": events tem " +
                std::to_string(events->GetEntries()) +
                " entradas, metadata.events = " + std::to_string(block.events));
    return;
  }
  TLeaf* leaf = BcidLeaf(*events, block.path, result);
  if (!leaf) {
    return;
  }
  // Com threads > 1 a ordem de gravação não segue o BCID; vale o conjunto.
  std::vector<long long> bcids;
  bcids.reserve(static_cast<std::size_t>(events->GetEntries()));
  for (Long64_t entry = 0; entry < events->GetEntries(); ++entry) {
    events->GetEntry(entry);
    bcids.push_back(static_cast<long long>(leaf->GetValue()));
  }
  std::sort(bcids.begin(), bcids.end());
  for (std::size_t index = 0; index < bcids.size(); ++index) {
    const long long expected = block.firstBcid + static_cast<long long>(index);
    if (bcids[index] != expected) {
      result.Fail(block.path + ": events.bcid não cobre exatamente " +
                  std::to_string(block.firstBcid) + " a " +
                  std::to_string(block.firstBcid + block.events - 1) +
                  " (primeira divergência: " + std::to_string(bcids[index]) +
                  ", esperado " + std::to_string(expected) + ")");
      return;
    }
  }
}

void CheckRange(TFile& file, const char* name, const Block& block,
                Result& result) {
  auto* tree = file.Get<TTree>(name);
  if (!tree) {
    result.Fail(block.path + ": TTree ausente: " + name);
    return;
  }
  TLeaf* leaf = BcidLeaf(*tree, block.path, result);
  if (!leaf) {
    return;
  }
  const long long last = block.firstBcid + block.events - 1;
  for (Long64_t entry = 0; entry < tree->GetEntries(); ++entry) {
    tree->GetEntry(entry);
    const auto bcid = static_cast<long long>(leaf->GetValue());
    if (bcid < block.firstBcid || bcid > last) {
      result.Fail(block.path + ": " + name + ".bcid = " +
                  std::to_string(bcid) + " na entrada " +
                  std::to_string(entry) + ", fora de [" +
                  std::to_string(block.firstBcid) + ", " +
                  std::to_string(last) + "]");
      return;
    }
  }
}

std::vector<std::string> ReadList(const char* listFile, Result& result) {
  std::vector<std::string> paths;
  std::ifstream input(listFile);
  if (!input) {
    result.Fail(std::string("lista não pôde ser lida: ") + listFile);
    return paths;
  }
  std::string line;
  while (std::getline(input, line)) {
    const auto first = line.find_first_not_of(" \t\r");
    if (first == std::string::npos) {
      continue;
    }
    const auto last = line.find_last_not_of(" \t\r");
    paths.push_back(line.substr(first, last - first + 1));
  }
  return paths;
}

}  // namespace

void check_blocks(const char* listFile) {
  Result result;
  const std::vector<std::string> paths = ReadList(listFile, result);
  if (paths.empty() && result.Failures() == 0) {
    result.Fail("lista vazia");
  }
  if (std::set<std::string>(paths.begin(), paths.end()).size() != paths.size()) {
    result.Fail("a lista repete um arquivo");
  }

  std::vector<Block> blocks;
  for (const auto& path : paths) {
    std::unique_ptr<TFile> file(TFile::Open(path.c_str(), "READ"));
    if (!file || file->IsZombie()) {
      result.Fail(path + ": não pôde ser aberto");
      continue;
    }
    Block block;
    block.path = path;
    if (!ReadMetadata(*file, block, result)) {
      continue;
    }
    CheckEvents(*file, block, result);
    CheckRange(*file, "hits", block, result);
    CheckRange(*file, "generator", block, result);
    blocks.push_back(block);
  }

  std::sort(blocks.begin(), blocks.end(),
            [](const Block& left, const Block& right) {
              return left.firstBcid < right.firstBcid;
            });

  long long total = 0;
  for (std::size_t index = 0; index < blocks.size(); ++index) {
    const Block& block = blocks[index];
    const long long last = block.firstBcid + block.events - 1;
    total += block.events;
    std::cout << "BLOCK " << index << " bcid=" << block.firstBcid << ".."
              << last << " events=" << block.events << " file="
              << block.path << '\n';
    if (index == 0) {
      continue;
    }
    const Block& reference = blocks.front();
    const Block& previous = blocks[index - 1];
    const long long expected = previous.firstBcid + previous.events;
    if (block.firstBcid < expected) {
      result.Fail("sobreposição: " + block.path + " começa em " +
                  std::to_string(block.firstBcid) + ", antes do fim de " +
                  previous.path + " (" + std::to_string(expected - 1) + ")");
    } else if (block.firstBcid > expected) {
      result.Fail("lacuna: BCIDs " + std::to_string(expected) + " a " +
                  std::to_string(block.firstBcid - 1) +
                  " ausentes entre " + previous.path + " e " + block.path);
    }
    for (const auto& [name, value] : reference.metadata) {
      if (kOperationalMetadata.count(name) != 0) {
        continue;
      }
      const auto other = block.metadata.find(name);
      if (other == block.metadata.end()) {
        result.Fail(block.path + ": metadata sem " + name);
      } else if (other->second != value) {
        result.Fail("metadata." + name + " difere: " + block.path + " tem '" +
                    other->second + "', " + reference.path + " tem '" + value +
                    "'");
      }
    }
    if (block.metadata.size() != reference.metadata.size()) {
      result.Fail(block.path + ": número de branches de metadata difere de " +
                  reference.path);
    }
    if (block.physicsConfig != reference.physicsConfig) {
      result.Fail("normalized_config difere fora das linhas operacionais: " +
                  block.path + " contra " + reference.path);
    }
  }

  if (!blocks.empty()) {
    const Block& last = blocks.back();
    std::cout << "BLOCKS_RANGE=" << blocks.front().firstBcid << ".."
              << last.firstBcid + last.events - 1 << '\n';
    std::cout << "BLOCKS_COMMIT=" << blocks.front().metadata["git_commit"]
              << '\n';
  }
  if (result.Failures() == 0) {
    std::cout << "BLOCKS_RESULT=PASS blocks=" << blocks.size()
              << " bcids=" << total << '\n';
  } else {
    std::cout << "BLOCKS_RESULT=FAIL failures=" << result.Failures() << '\n';
  }
}
