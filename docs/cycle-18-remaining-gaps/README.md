# Ciclo 18: lacunas 2, 3, 4 e 9, e calibração com material

Concluído em 2026-12-19. Resolve as lacunas 2, 3 e 4 da seção 2 de
`docs/plano-reorganizacao.md`, resolve a 9 em parte e mede a segunda tabela
de calibração que o Ciclo 17 deixou pendente, pelo plano aprovado no PR
18.0 (`plan.md`). A lacuna 8 ficou para um ciclo próprio, com o escopo em
`lacuna-8-escopo.md`.

| PR | Conteúdo | Merge | Registro |
|---|---|---|---|
| 18.0 (#46) | Plano | `6f0d975` | `plan.md` |
| 18.1 (#47) | Lacuna 4: `minbias cells` e mapa de células | `e550ed0` | `pr-18.1.md` |
| 18.2 (#48) | Lacuna 9: `.cmnd` do A3 e comparação com o Monash | `db753a6` | `pr-18.2.md` |
| 18.3 (#49) | Lacuna 2: janela de integração | `cc25f14` | `pr-18.3.md` |
| 18.4 (#50) | Lacuna 3: região luminosa | `a16ddff` | `pr-18.4.md` |
| 18.4a (#51) | Corte de tempo no campo do solenoide | `634eb1a` | `pr-18.4a.md` |
| 18.5 (#52) | Calibração com campo e material | `88bd93f` | `pr-18.5.md` |
| 18.6 (#53) | Revisão 3 do contrato e gate refeito | `6901014` | `pr-18.6.md` e `contract-revision-3.md` |
| 18.7 | Este fechamento, o escopo da lacuna 8 e a auditoria de release do `master` `6901014` (A4 PASS, CTest 45) | | `release-audit-6901014.md` e `lacuna-8-escopo.md` |

## Resultado

- Lacuna 4: `minbias cells` soma os hits por `(BC, célula)`, com `cell_id`
  inteiro, e escreve o mapa das 134.144 células endereçáveis, gerado pelo
  mesmo código de segmentação do simulador. Nos blocos 00 e 01 da produção
  do Ciclo 14 (200 BCs, 39,8 milhões de hits), uma conferência
  independente em Python deu diferença relativa máxima de 5,6e-16 na
  energia.
- Lacuna 9: `config/pythia_minbias_a3.cmnd` traz os nove parâmetros do A3,
  da nota ATL-PHYS-PUB-2016-017. O critério era a seção de choque
  inelástica fiducial da tabela 6 da nota, dentro de 1%. No PYTHIA 8.186, a
  versão da nota, o A3 dá 69,90 mb contra 69,9 mb. No 8.312, o do
  simulador, dá 73,49 mb (+5,1%), e o critério falhou. A causa não foi
  identificada; a falha ficou registrada por decisão do responsável, e a
  lacuna fica aberta nessa parte. Com o mesmo simulador e as mesmas
  sementes, o A3 dá 0,934 ± 0,026 da energia visível por BC do Monash.
- Lacuna 2: `time_window_min_ns` e `time_window_max_ns` descartam no
  detector sensível os passos fora da janela; a energia descartada sai no
  log por BC, e o esquema continua 4. Um critério falhou: a janela de
  ±1e12 ns, que devia conter todos os depósitos, deixou fora 0,329 MeV de
  dois passos a cerca de 2000 s do cruzamento. O critério estava errado, e
  a falha ficou registrada.
- Lacuna 3: centro da região luminosa, correlação z–t por coeficiente e
  meio-ângulo de cruzamento, com boost do evento do PYTHIA. O vértice usa os
  sorteios que já existiam; nenhum sorteio novo. Um critério falhou: o
  momento total por interação, com tolerância escolhida num smoke de 12
  interações. O mesmo desvio aparece sem boost, nas mesmas interações; é a
  não conservação do próprio PYTHIA, e a falha ficou registrada.
- PR 18.4a: a primeira campanha do 18.5 travou num elétron de 0,11 MeV que
  girava sem fim no vácuo do solenoide. Com o solenoide ligado, uma
  partícula carregada num volume com campo é morta depois de 10000 ns, e o
  log conta essas partículas por BC. Com o solenoide desligado, nada muda.
- Calibração com material: `config/calibration-material.csv`, com
  solenoide de 2 T e 1,9 X0 de G4_Al fora do campo, em raio de 1250 mm.
  LAr 5,022 ± 0,015 e Tile 11,44 ± 0,13, contra 4,154 e 11,88 da tabela sem
  material. A dispersão da constante do LAr entre os 15 pontos de elétron
  vai de 6,2% sem material para 104%: o elétron de 1 GeV perde boa parte da
  energia no alumínio, e a constante, média simples dos pontos, não
  descreve bem nenhuma faixa de energia.
- Contrato: a revisão 3 mantém os 19 arquivos do inventário, 6 com hash
  novo. O gate foi declarado fechado pelo responsável em 2026-12-19. Ela
  autoriza só o perfil nominal; produção com A3, janela, região luminosa,
  `mu_profile`, campo ou material exige contrato próprio.

Com as chaves novas desligadas, os PRs 18.3, 18.4 e 18.4a deram resultado
idêntico ao da base fora de `git_commit` e `git_describe`, nos critérios C1
a C5 do Ciclo 15. Os PRs 18.1, 18.2 e 18.5 não mudaram `src/`, `include/`,
`config/production.conf` nem `config/pythia_minbias.cmnd`.

Contagens, de `docs/operations/quality-gates.md`:

| Item | Antes do Ciclo 18 (`bbca563`) | Depois |
|---|---|---|
| Testes do CTest | 43 | 45 |
| Arquivos C/C++ rastreados | 54 | 57 |
| Testes do lightweight | 27 | 28 |
| Unidades do clang-tidy | 19 | 20 |
| Cobertura global de linhas | 1121/2183 | 1247/2383 |
| Cobertura global de ramos | 1547/4687 | 1749/5238 |

## O que fica para depois

- Lacuna 8: EMEC, HEC e FCal, num ciclo próprio, com uma revisão 4 do
  contrato (`lacuna-8-escopo.md`).
- Lacuna 9: achar por que o A3 no PYTHIA 8.312 não reproduz a seção de
  choque fiducial da nota. A inferência registrada no PR 18.2, não
  verificada, é uma mudança no modelo difrativo entre o 8.186 e a série
  8.3.
- A constante do LAr com material varia muito com a energia e o η; a
  tabela vale só para a configuração registrada.
- O overlay e o `minbias cells` da produção inteira foram estimados e não
  medidos.
- Uma produção com qualquer das chaves novas precisa de contrato próprio.
