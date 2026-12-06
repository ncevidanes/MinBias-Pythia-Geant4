# Validação histórica

Esta pasta guarda o código dos ciclos de validação: scripts de campanha,
preflights, analisadores, testes e arquivos `.conf`. Nada aqui é necessário
para rodar o simulador de minimum bias com `minbias`. Os relatórios e as
evidências de cada ciclo continuam em `docs/cycle-*`, onde estavam, porque os
arquivos de hashes citam esses caminhos.

Os arquivos vieram do núcleo na reorganização do Ciclo 15 (PRs 15.3 e 15.4,
registrados em `docs/cycle-15-reorganization/`). Os testes continuam
registrados no CTest com os mesmos nomes.

## Ciclos

| Ciclo | Pasta | Commit da campanha | Onde o commit está registrado | Evidência |
|---|---|---|---|---|
| 6.3, analisador ROOT | `cycle-06/` | sem campanha | | `docs/cycle-6.3-root-analysis/` |
| 6.3, campanha 3 × 3 | `cycle-06/` | `a77bb1f` | `evidence/campaign_environment.txt` | `docs/cycle-6.3-single-particle-campaign/` |
| 6.4, estatística multi-semente | `cycle-06/` | `a7c24f9` | `evidence/campaign_environment.txt` | `docs/cycle-6.4-statistical-validation/` |
| 6.5, contenção longitudinal | `cycle-06/` | `496ce4a` (analisador; dados do 6.4, `a7c24f9`) | `analysis-report.md` | `docs/cycle-6.5-longitudinal-containment/` |
| 6.6, cauda hadrônica | `cycle-06/` | `6a4aa8e` | `evidence/campaign_environment.txt` | `docs/cycle-6.6-hadronic-tail-systematics/` |
| 7, minimum bias integrado | `cycle-07/` | `6f248fe` | `evidence/validation.txt` | `docs/cycle-7-integrated-minbias-validation/` |
| 8, transporte de neutrinos, piloto | `cycle-08/` | `56d44bd` | `evidence/validation.txt` | `docs/cycle-8-neutrino-transport-systematics/` |
| 8.3, transporte de neutrinos, produção | `cycle-08/` | `f5be2f6` | `stage-8.3-analysis-report.md` | `docs/cycle-8-neutrino-transport-systematics/` |
| 9, desempenho e reprodutibilidade | `cycle-09/` | `70c1cc4` | `results.md` | `docs/cycle-9-performance-reproducibility/` |
| 10, reprodutibilidade event-stable | `cycle-10/` | `cc05be4` | `results.md` | `docs/cycle-10-event-stable-reproducibility/` |
| 11, produção estável por partição | `cycle-11/` | `d5e708c` | `benchmark-closeout.md` | `docs/cycle-11-partition-stable-production/` |

A coluna "Onde o commit está registrado" é relativa à pasta de evidência da
mesma linha. Os commits são abreviados; o SHA completo está no arquivo
indicado. Todos são ancestrais da tag `cycle-14.1-pre-reorganization`.

Os Ciclos 12 e 14 não têm pasta aqui: o que eles acrescentaram ficou no
núcleo ou em `docs/`. No Ciclo 12, foram os contratos de schema e os
auditores. O Ciclo 14 é
o contrato físico da produção vigente, em
`docs/cycle-14-minimum-bias-physics-production/`.

## Dependências entre pastas

O analisador `cycle-09/scripts/analyze_performance_reproducibility.py` é usado
pelos Ciclos 10 e 11. Os scripts e testes de `cycle-11/` acrescentam
`cycle-09/scripts` ao `sys.path`, e o teste de `cycle-10/` carrega o
analisador pelo caminho.

O código C++ do Ciclo 6 (`cycle-06/app`, `include` e `src`) é compilado pelo
`CMakeLists.txt` da raiz, junto com o simulador.

## Reprodução

Os comandos dos relatórios em `docs/cycle-*` citam os caminhos da época, como
`scripts/run_single_particle_campaign.sh` e `config/single_particle.conf`.
Há duas formas de reproduzi-los:

- Exatamente como foram executados: faça checkout do commit da campanha, ou da
  tag `cycle-14.1-pre-reorganization`, que é o último commit antes da
  reorganização e tem todos os arquivos nos caminhos antigos.
- No `master`: use os caminhos novos. Os scripts localizam a raiz do
  repositório a partir da própria pasta, e os executores de campanha chamam
  `run.sh` (Ciclos 6.3, 6.4 e 6.6) ou `build/pythia_geant` (Ciclos 7 a 9),
  como antes. Os `.conf` dos Ciclos 7 e 8 apontam para
  `../../config/pythia_minbias.cmnd` e gravam em `../../outputs/`.

`run.sh` é mantido como motor dessas campanhas: valida o `.conf`, compila a
cada chamada e repassa ao binário todas as opções, inclusive `--particle-*`.
O cabeçalho do script descreve o uso.

Vários executores de campanha recusam rodar com a árvore rastreada suja,
porque gravam o commit como proveniência.

### Exemplo: analisador de partícula única

O executável `single_particle_analyzer` analisa, sem modificar, um ROOT com
`schema_version` 2, 3 ou 4 e `generator_mode = single_particle`:

```bash
./minbias run --config validation/cycle-06/single_particle.conf \
  --output outputs/single_particle.root
./build/single_particle_analyzer \
  --input outputs/single_particle.root \
  --summary-csv outputs/single_particle_summary.csv \
  --sampling-csv outputs/single_particle_samplings.csv
```

Em caso de sucesso, imprime `ANALYSIS_RESULT=PASS`. O primeiro CSV tem uma
linha de resumo da execução; o segundo, dez linhas, uma por sampling,
inclusive com depósito zero. A especificação está em
`docs/cycle-6.3-root-analysis/root-analyzer-spec.md`.

### Exemplo: campanha 3 × 3 do Ciclo 6.3

```bash
./validation/cycle-06/scripts/run_single_particle_campaign.sh --dry-run
./validation/cycle-06/scripts/run_single_particle_campaign.sh
```

A matriz, as sementes e os critérios estão em
`docs/cycle-6.3-single-particle-campaign/campaign-spec.md`. O protocolo de
cada ciclo está resumido em `docs/VALIDATION.md`, seção 4.
