# Ciclo 14: produção nominal de minimum bias

## Resultado

Concluída. 3000 BCs da configuração nominal (PYTHIA 8.312, `SoftQCD:inelastic`
a 14 TeV, pile-up Poisson com μ = 50, Geant4 11.3.2 com `FTFP_BERT_ATL`,
`seed_base = 512`, `threads = 1`), na tag `cycle-14.1-pre-reorganization`
(`51240a8`), executados de 2026-12-03 19:14 a 2026-12-05 03:30.

| Verificação | Resultado |
|---|---|
| `audit_root.C(arquivo, 51240a8...)` nos 30 arquivos | PASS em todos, schema 4, 100 eventos cada |
| Cobertura de BCID | 0 a 2999, contínua, sem repetição |
| Código de saída dos 30 processos | 0 em todos |
| `generation_failures`, `unknown_pdg_particles`, `unlineaged_steps`, `segmentation_failures` | zero nos 3000 BCs |
| Interações geradas igual a pedidas | sim, nos 3000 BCs |
| BCs 0 a 99 contra `monolithic.root` do piloto 14.2 | PASS: `events` e `hits` idênticos bit a bit, metadados iguais fora de `OPERATIONAL_METADATA` |
| Pile-up | média 50,28, pull +2,19; razão variância/média 0,984, pull -0,63. O sorteador reproduz μ = 50 em 10⁶ BCIDs (ver abaixo) |

Binário: SHA-256 `450ac1b9...25d4`, o mesmo do piloto, não recompilado.
Ambiente igual ao de `evidence/environment.txt`. Os 19 hashes de
`evidence/physics-contract-files.sha256` conferem no checkout usado.

## Desvio em relação ao plano: 30 arquivos em vez de um

O plano (seção 4, item 2) previa `./run.sh config/production.conf`, gerando
um único `minbias_mu50.root`. A produção saiu em 30 arquivos,
`block-00.root` a `block-29.root`, de 100 BCs cada, rodados em 3 filas
paralelas de 10 blocos. O motivo são as duas tentativas perdidas, descritas
abaixo: um arquivo único só é publicado no fim, e uma interrupção perde tudo.
Em blocos, uma interrupção perde no máximo o bloco em andamento.

A física não muda. A semente é event-stable por BCID, e o piloto 14.2
mostrou que a partição produz árvores idênticas bit a bit às do arquivo
único. Esta produção repete a verificação nos BCs 0 a 99 contra o
monolítico do piloto, com o mesmo resultado.

Cada `block-NN.conf` difere de `config/production.conf` só em:

- `events = 100` e `first_bcid = 100·NN`;
- `output = .../outputs/cycle14-production/block-NN.root`;
- `pythia_config` com o caminho absoluto do mesmo `config/pythia_minbias.cmnd`,
  como no `shard-b.conf` do piloto;
- o comentário da primeira linha.

As 30 configurações foram conferidas por `diff` contra `production.conf`.
`evidence/production/block-00.conf` é um exemplo; todas estão em
`artifacts.sha256`.

Consequência para os PRs 15.1 a 15.6: a comparação de um subconjunto de BCIDs
com "o arquivo de produção" passa a usar o bloco correspondente. Para os BCs
0 a 99 vale `block-00.root`, que é idêntico ao `monolithic.root` do piloto.
`scripts/analyze_partition_root.py` não cabe na memória desta máquina com
100 BCs (piloto 14.2); a comparação usa
`evidence/pilot-14.2/scripts/compare_partition_stream.py`.

## Tentativas substituídas

| Tentativa | Início | Topologia | Fim | Causa |
|---|---|---|---|---|
| 1 | 2026-11-27 19:30 | 1 processo, 3000 BCs | 2026-11-29 09:02, após o BC 1800 | SIGKILL durante desligamento pedido pela sessão gráfica; o `systemd-inhibit` cobria só `idle:sleep`, não `shutdown` |
| 2 | 2026-12-02 21:07 | 3 processos, 1000 BCs cada | 2026-12-03 15:54, cerca de 600 BCs por processo | memória esgotada; o kernel matou o processo do aplicativo que havia lançado a produção, e o systemd encerrou o grupo de processos dele, levando os três `pythia_geant` |
| 3 | 2026-12-03 19:14 | 3 filas de 10 blocos de 100 BCs | 2026-12-05 03:30 | concluída |

Nas tentativas 1 e 2 o arquivo em gravação (`.X.root.partial.root`) não abre
no ROOT, e não há retomada. Os parciais, logs, configurações e o trecho do
journal de cada falha estão em
`outputs/cycle14-production/superseded/attempt-1-monolithic/` e
`superseded/attempt-2-shards/`, com um `README.txt` em cada pasta.

Mudanças na tentativa 3: cada fila roda como unidade própria do systemd
(`systemd-run --user`), fora do grupo de processos de qualquer aplicativo,
sob `systemd-inhibit --what=shutdown:sleep:idle --mode=block`. A memória
voltou a se esgotar duas vezes durante a tentativa 3 (03/12 19:16 e 04/12
21:15); nas duas o kernel matou outro processo, e as filas seguiram.

## Física, por BC (3000 BCs)

| Grandeza | Média | Desvio-padrão | Mín. | Máx. | Piloto 14.2 (média) |
|---|---|---|---|---|---|
| Interações geradas | 50,28 | 7,03 | 28 | 75 | 49,77 |
| Partículas do gerador | 27 867 | 5 509 | 11 878 | 46 492 | 27 423 |
| Partículas transportadas | 2 765 | 558 | 1 182 | 4 710 | 2 717 |
| Energia depositada (GeV) | 334,0 | 73,1 | 133,1 | 585,2 | 327,8 |

Hits: 600 961 539 no total. A árvore `generator` está vazia porque
`generator_audit = false` na configuração nominal.

### Pile-up

A média de `n_interactions_requested` é 50,28, com pull de +2,19 em relação
a μ = 50 (desvio-padrão da média sqrt(50/3000) = 0,129). A razão
variância/média é 0,984, a -0,63 sigma de 1.

Para separar flutuação de viés, o sorteador (`DrawStablePoisson`) foi
executado fora da simulação para os BCIDs 0 a 999 999, com o mesmo
compilador e a mesma semente (`evidence/production/scripts/poisson_check.cc.txt`):

- os 3000 primeiros valores coincidem um a um com os dos arquivos;
- em 10⁶ BCIDs a média é 50,004 (pull 0,57) e a razão variância/média 0,998;
- em 333 janelas de 3000 BCIDs, o desvio-padrão da média é 0,133, perto do
  esperado 0,129, e 4,8% das janelas têm |pull| ≥ 2,19.

Conclusão: o sorteador não tem viés mensurável, e os +2,19 sigma são
flutuação deste conjunto de BCIDs com `seed_base = 512`. A amostra é a que a
configuração define; não há o que corrigir. Quem usar a produção como
amostra de μ = 50 deve usar a média realizada, 50,28, nas normalizações por
interação.

## Mensagens do PYTHIA

Os logs registram `BeamRemnants::setKinematics`,
`SimpleSpaceShower::pT2nearThreshold`, `StringFragmentation::fragment` e
`Pythia::next` como erros, além de avisos de `MultipartonInteractions`,
`SimpleSpaceShower`, `Pythia::check` e `HadronWidths`. As contagens em
`physics-summary.json` são de linhas de log, e o PYTHIA imprime cada
mensagem só nas primeiras ocorrências de cada processo, então não medem
frequência (mesma limitação do piloto 14.2). O indicador de perda,
`generation_failures`, é zero nos 3000 BCs.

## Recursos

| Grandeza | Valor |
|---|---|
| CPU total | 344 996 s (95,8 h), 115 s por BC |
| Parede da tentativa 3 | 32 h 17 min, com 3 processos simultâneos |
| Parede por bloco | 2 h 31 a 3 h 50 (`timing.tsv`) |
| Memória máxima de um processo | 222 MB |
| Tamanho | 36,6 GB, 12,2 MB por BC |

O piloto mediu 87 s por BC com o processo sozinho. Os 115 s refletem três
processos simultâneos e o uso da máquina por outros programas; os blocos da
madrugada levaram cerca de 30% menos que os da noite.

## Evidência

`evidence/production/`:

- `artifacts.sha256`: os 30 ROOT, os 30 manifestos, as 30 configurações,
  `run-lane.sh` e `production.start`;
- `audit.txt`: resultado de `audit_root.C` por bloco;
- `physics-summary.json`: resumo por BC, cobertura de BCID e pile-up;
- `pilot-vs-block00.json`: comparação com o monolítico do piloto;
- `poisson-sampler-check.txt`: verificação do sorteador;
- `timing.tsv`: início, fim, CPU, memória e código de saída por bloco;
- `production.start`, `block-00.conf`;
- `scripts/`: filas de execução, pós-produção, resumo físico e verificação
  do sorteador.

Os ROOT (36,6 GB) e os manifestos não estão versionados. Ficam em
`outputs/cycle14-production/` no disco de trabalho, conferíveis por
`artifacts.sha256`.
