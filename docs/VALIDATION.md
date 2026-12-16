# Protocolo de validação

Não inicie a produção de 3.000 bunch crossings antes de completar esta ordem.

## 1. Instalação

```bash
./minbias build
./minbias run --config config/smoke.conf --dry-run
./minbias run --config config/smoke.conf
```

`./minbias check` valida `config/smoke.conf`, executa o smoke duas vezes e
aplica as verificações da seção 6.

Critérios:

- PYTHIA inicializa sem configurações desconhecidas;
- `FTFP_BERT_ATL` é encontrada;
- não há sobreposições geométricas no smoke test;
- o ROOT contém `events`, `hits`, `generator` e `metadata`;
- `metadata` schema 4 contém exatamente uma entrada e 48 branches;
- `generator` está preenchida quando `generator_audit = true`.

## 2. Testes de regressão

Após configurar e compilar, executar:

```bash
ctest --test-dir build -N
ctest --test-dir build --output-on-failure
```

Devem estar registrados e aprovados os 43 testes abaixo.

Núcleo (23):

- `particle_decision`;
- `cell_segmentation`;
- `seed_policy`;
- `root_schema`;
- `transport_seed_policy`;
- `event_state_transport_seed`;
- `event_state_behavior`;
- `lineage_info`;
- `stable_random`;
- `pythia_reseed`;
- `configuration`;
- `output_transaction`;
- `interruption`;
- `cli_invalid_inputs`;
- `single_particle_kinematics`;
- `root_schema_contract`;
- `compare_root_exclusions`;
- `minbias_cli`;
- `build_info_generation`;
- `check_blocks`;
- `overlay_bcs`;
- `apply_calibration`;
- `calibration_constants`.

Validação histórica (20), com o código em `validation/`:

- `single_particle_analysis`;
- `single_particle_analyzer_cli`;
- `statistical_aggregator`;
- `statistical_campaign_executor`;
- `longitudinal_containment`;
- `hadronic_tail_systematics`;
- `hadronic_tail_aggregator`;
- `integrated_minbias_preflight`;
- `integrated_minbias_executor`;
- `neutrino_transport_preflight`;
- `neutrino_transport_executor`;
- `neutrino_transport_stage83_preflight`;
- `neutrino_transport_stage83_executor`;
- `performance_reproducibility_preflight`;
- `performance_reproducibility_analyzer`;
- `performance_reproducibility_executor`;
- `partition_stability_analyzer`;
- `partition_root_adapter`;
- `cycle10_metadata_analyzer`;
- `cycle11_schema4_analyzer`.

Os testes `seed_policy`, `transport_seed_policy`, `event_state_transport_seed`
e `stable_random` cobrem os vetores conhecidos, domínios, limites e a
independência de partição/thread dos fluxos científicos. `root_schema` e
`root_schema_contract` fixam o schema corrente 4 e as interpretações históricas
explícitas dos schemas 2 e 3.
O teste `configuration` cobre resolução de caminhos, chaves desconhecidas,
números malformados ou não finitos, sigmas negativos e overflow de BCID.
O teste `single_particle_analysis` cobre estatísticas de energia, samplings
sem depósito, larguras ponderadas e tratamento periódico de phi sem depender
de um arquivo ROOT externo.

## 3. Geração

Em uma amostra com `generator_audit = true`, verificar:

- todos os beams são prótons;
- `sqrt(s) = 14 TeV`;
- somente processos inelásticos foram habilitados;
- distribuição de `n_interactions_requested` compatível com Poisson;
- simetria de eta e uniformidade de phi;
- taxa de falhas do `pythia.next()` próxima de zero.

## 4. Transporte unitário

A validação com partículas únicas (elétrons, fótons e píons positivos em 1, 10
e 100 GeV) foi feita nos Ciclos 6.3 a 6.6. Os critérios, os comandos e os
resultados de cada etapa estão nos relatórios, e o código em
`validation/cycle-06/`:

| Etapa | Relatório |
|---|---|
| 6.3, analisador ROOT | `docs/cycle-6.3-root-analysis/root-analyzer-spec.md` |
| 6.3, campanha 3 × 3 | `docs/cycle-6.3-single-particle-campaign/campaign-spec.md` e `campaign-report.md` |
| 6.4, estatística multi-semente | `docs/cycle-6.4-statistical-validation/campaign-report.md` |
| 6.5, contenção longitudinal | `docs/cycle-6.5-longitudinal-containment/analysis-report.md` |
| 6.6, cauda hadrônica | `docs/cycle-6.6-hadronic-tail-systematics/analysis-report.md` |

A tabela completa dos ciclos, com o commit de cada campanha e a forma de
reproduzi-la, está em `validation/README.md`. Os comandos dos relatórios
citam os caminhos anteriores à reorganização do Ciclo 15; no `master`, os
scripts estão em `validation/cycle-06/scripts/`.

## 5. Geometria

Conferir separadamente:

- materiais NIST;
- raios e extensões em z;
- número e espessura das placas;
- granularidade lógica em eta e phi;
- transição barrel/extended barrel;
- células na fronteira de phi.

## 6. Reprodutibilidade

Executar duas vezes com a mesma configuração e comparar:

- `<saida>.manifest.txt` e a entrada de `metadata`;
- número de interações;
- número de partículas transportadas;
- soma de energia por evento/célula.

Conferir em `metadata`, no mínimo:

- versões do projeto, Git, ROOT, Geant4 e PYTHIA;
- `threads`, `seed_base`, política, identidade e mixer dos seeds;
- `pythia_initialization_seed`, `pythia_seed_max` e escopo de reseed;
- contrato do seed de transporte Geant4 e seu valor por BCID;
- `normalized_config`.

Para o mesmo `seed_base`, intervalo de BCIDs e configuração física, mudanças
entre uma e duas threads devem preservar exatamente o resultado científico
canônico. O campo `threads` permanece diferente na proveniência operacional e
deve ser excluído da comparação científica, conforme o contrato do Ciclo 11.

Para a candidata de release, `scripts/audit_release.sh` automatiza duas
execuções com `threads = 1`, a mesma configuração, a mesma semente e o mesmo
caminho lógico de saída. O script exige manifestos idênticos e compara, branch
a branch e entrada a entrada, as TTrees `events`, `hits`, `generator` e
`metadata` por meio de `scripts/compare_root.C`.

## 7. Produção

Executar primeiro:

```bash
./minbias run --events 10 --mu 10 --output outputs/production-mu10.root
./minbias run --events 100 --mu 50 --output outputs/production-mu50.root
```

Somente depois:

```bash
./minbias run
```

Registrar tempo, memória máxima e tamanho do ROOT. Antes de arquivar a campanha,
confirmar que as versões e a configuração normalizada estão presentes em
`metadata` e que o manifesto correspondente foi preservado.

## 8. Fechamento técnico de release

O Ciclo A4 deve ser executado sobre um commit já criado e com a árvore
rastreada limpa:

```bash
./scripts/audit_release.sh
```

A auditoria somente é aprovada quando o log termina com:

```text
AUDIT_RESULT=PASS
COMPARE_RESULT=PASS
A4_RESULT=PASS commit=<SHA de 40 caracteres>
```

O SHA impresso deve ser o mesmo gravado em `metadata.git_commit` e o mesmo que
receberá a tag da release. A auditoria técnica não substitui a campanha de
partículas únicas da Seção 4: sem essa campanha, a versão pode ser publicada
como simulador técnico de geometria simplificada, mas não como resposta
calorimétrica fisicamente validada ou representação oficial do ATLAS.
