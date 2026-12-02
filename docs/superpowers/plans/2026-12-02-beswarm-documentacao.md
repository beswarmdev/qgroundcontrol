# Documentação do fork BeSwarm — plano de implementação

> **Para agentes:** SUB-SKILL OBRIGATÓRIA: use superpowers:subagent-driven-development (recomendado) ou
> superpowers:executing-plans para executar este plano tarefa a tarefa. Os passos usam caixas de seleção (`- [ ]`).

**Objetivo:** escrever o guia do desenvolvedor (pt-BR, com capturas) e o guia de merge arquivo por arquivo (inglês) do
fork, mais o teste que refaz as capturas e a regra no `AGENTS.md`.

**Arquitetura:** um teste de tela que só roda pelo nome gera as imagens em `docs/beswarm/imagens/`. O guia de merge tem
um arquivo de entrada (`docs/beswarm/MERGE-GUIDE.md`) e quatro arquivos por área em `docs/beswarm/merge-guide/`, com uma
entrada por arquivo do fork. O guia do desenvolvedor é um arquivo só. Verificações por `grep` provam a cobertura.

**Tecnologia:** Markdown, QtTest (`QmlUITestBase`), git, prek (`just lint`).

**Desenho:** `docs/superpowers/specs/2026-12-02-beswarm-documentacao-design.md`

## Restrições globais

- Ponto de partida do fork: `BASE=6eb58f084` (`git merge-base master upstream/master`).
- Guia do desenvolvedor em pt-BR: `docs/beswarm/guia-do-desenvolvedor.md`. Guia de merge em inglês:
  `docs/beswarm/MERGE-GUIDE.md` e `docs/beswarm/merge-guide/{vehicle,views,planning-and-tools,platform-and-build}.md`.
- Imagens: `docs/beswarm/imagens/NN-<slug>.png`, PNG, janela 1600×900 (1280×720 só onde o tamanho é o assunto), total
  ≤ 10 MB, referenciadas por caminho relativo e com texto alternativo em pt-BR.
- Fora de `docs/beswarm/` só: `test/QmlUITests/BeSwarmDocsTourUITest.{h,cc}`, as duas linhas dele em
  `test/QmlUITests/CMakeLists.txt` e a regra no fim do `AGENTS.md`. Não mexer em `docs/en` nem `CLAUDE.md`.
- Toda afirmação sobre comportamento é conferida no código do `HEAD`, não só na mensagem de commit.
- Sem dados pessoais: nenhum e-mail, nome de autor de commit ou caminho de usuário além de `C:\gits\...`.
- Teste das capturas: `UT_REGISTER_TEST_STANDALONE`, sem `add_qgc_test`; pasta de saída em `BESWARM_DOCS_SHOTS_DIR`
  (sem ela, `QSKIP`); sem `QTest::qWait(n)` nem `QTest::ignoreMessage`.
- Commits em Conventional Commits com `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`; sem push nem merge no
  `master` sem o OK do usuário.
- Em execução paralela (tarefas 3 a 7), quem escreve não faz commit; o controlador faz um commit por tarefa, depois da
  revisão dela, um de cada vez.

### Decisão deste plano sobre o desenho

O desenho pede um `MERGE-GUIDE.md`. O plano mantém esse arquivo como entrada e põe as entradas por arquivo em quatro
arquivos por área (`docs/beswarm/merge-guide/`): cada um fica com 40 a 90 entradas, legível por um agente de uma vez, e
os quatro podem ser escritos em paralelo.

## Foco de revisão

1. Valor citado no guia que não bate com o código (padrões e faixas: espera por link perdido 60 s, 10–600 s; raio de
   proximidade 2 m, 0,5–100 m; TAKEOFF ALL 5 m; reenvio "3 vezes a cada 2 s"): cada número citado é achado no código.
2. Imagem citada que não existe, ou imagem que nenhuma seção usa: a verificação de imagens da tarefa 7 pega os dois.
3. Entrada de arquivo do QGC alterado sem dizer o que reaplicar: toda entrada "modified" tem a linha
   `Re-apply on conflict`.
4. Dado pessoal nos documentos: a busca por e-mail e por nome de autor da tarefa 8 não acha nada.
5. Markdown que reprova no lint (linhas longas, títulos, palavras): `prek run --files` passa em todos os arquivos.

## Formato da entrada por arquivo (guia de merge)

```markdown
### `src/Path/To/File.cc`

- **Status:** modified upstream file | added by the fork
- **Commits:** `abc1234` subject; `def5678` subject
- **What changed:** (modified) each hunk's intent, naming the functions, properties or QML ids it touches
- **Purpose:** (added) what the file does for the fork
- **Why:** the reason, in one or two sentences
- **Re-apply on conflict:** (modified) how to bring the change back over a new upstream version of the file
- **Registered in / depends on:** (added) CMake list, QML module, resource or test list; upstream APIs it uses
- **Tests:** the tests that cover it, or "none"
```

Grupos de arquivos parecidos (ícones Android e iOS, planos e desenhos em `docs/superpowers`, imagens do guia) podem
dividir uma entrada, desde que cada caminho apareça escrito entre crases.

Commits de um arquivo: `git log --format='%h %s' 6eb58f084..HEAD -- <caminho>`. Diff: `git diff 6eb58f084 HEAD --
<caminho>`.

## Verificação de cobertura (usada nas tarefas 3 a 6 e 8)

```bash
# AREA_FILE e PATTERN por tarefa; para platform-and-build, trocar "grep -E" por "grep -vE" com os três padrões juntos
git diff --name-only 6eb58f084 HEAD | grep -E "$PATTERN" | while read -r f; do
  grep -qF "\`$f\`" "$AREA_FILE" || echo "MISSING $f"
done
```

| Área | `AREA_FILE` | `PATTERN` |
| --- | --- | --- |
| vehicle | `docs/beswarm/merge-guide/vehicle.md` | `^(src\|test)/Vehicle/` |
| views | `docs/beswarm/merge-guide/views.md` | `^src/(FlyView\|FleetView\|FlightMap\|Toolbar\|MainWindow)/\|^test/QmlUITests/` |
| planning-and-tools | `docs/beswarm/merge-guide/planning-and-tools.md` | `^src/(MissionManager\|PlanView\|QmlControls\|AnalyzeView\|AppSettings\|Settings)/\|^test/MissionManager/` |
| platform-and-build | `docs/beswarm/merge-guide/platform-and-build.md` | tudo o que não casa com os três acima |

---

### Task 1: teste das capturas e imagens do guia

**Arquivos:**

- Criar: `test/QmlUITests/BeSwarmDocsTourUITest.h`, `test/QmlUITests/BeSwarmDocsTourUITest.cc`
- Modificar: `test/QmlUITests/CMakeLists.txt` (duas linhas depois de `FleetViewUITest.h`, antes do comentário
  `# Manual perf benchmark`)
- Criar: `docs/beswarm/imagens/*.png`

**Interfaces:**

- Consome: o roteiro temporário `FleetVisualTourUITest.{h,cc}` em
  `visual/tour-source/` do scratchpad da sessão que escreveu este plano (fora do repositório)
  (com `HOW-TO-RUN.txt`), e as montagens dos testes `FleetSbcColorsUITest`, `FlyViewFleetPanelUITest`,
  `FleetToolsUITest`, `FleetMultiVehicleUITest`, `FleetViewUITest` e `FleetMissionUITest` para os estados de cada tela.
- Produz: as imagens abaixo (o número segue a ordem de captura; o slug é o que as tarefas 7 e 6 usam).

| Slug | Tela e estado |
| --- | --- |
| `menu-principal` | menu principal com a entrada da frota e a marca BeSwarm |
| `painel-solo` | painel da frota no Fly, dois drones no chão, Cards |
| `painel-opcoes` | menu de alvo, retorno ou decolar/pousar aberto |
| `painel-confirmacao` | confirmação de START MISSION ALL |
| `painel-voando-cards` e `painel-voando-tabela` | dois drones voando, Cards e Table |
| `painel-720p` | Table em 1280×720 |
| `painel-modo-para-todos` | lista "Mode for ALL" aberta |
| `painel-sbc` | balão do SBC de um drone |
| `painel-grupos` | diálogo de grupos e camadas de RTL |
| `painel-motivos-armar` | motivos de não armar |
| `painel-mavsysid-repetido` | aviso de MAV_SYSID repetido |
| `mapa-cores` | recorte do mapa com os dois ícones nas cores da frota |
| `proximidade` | faixa de proximidade e círculo no mapa |
| `fim-de-voo` | aviso de fim do voo da frota |
| `fleet-<chave>` | uma por seção da tela Fleet: `flightStatus`, `messages`, `goNoGo`, `fleetMission`, `fenceRally`, `parameters`, `parameterProfiles`, `flightSummary` (tabela e linha do tempo), `fleetLogs`, `operatorLog`, `restartAll`, `fleetSettings` |
| `plan-fleet-mission` e `plan-bloqueio` | painel Fleet mission no Plan, normal e com bloqueio |
| `plan-fence-rally` | painel Fleet fence & rally |
| `config-beswarm-fleet` e `config-fly-view` | página BeSwarm Fleet (topo e proximidade/espera) e opções da frota em Fly View |
| `parametros-definir-em-todos` e `parametros-comparar` | diálogo "definir em todos" e comparação de parâmetros |

- [ ] **Passo 1: ver falhar** — compilar e rodar `QGroundControl.exe --unittest:BeSwarmDocsTourUITest --onscreen
  --allow-multiple` com `BESWARM_DOCS_SHOTS_DIR` numa pasta vazia. Esperado: teste desconhecido e pasta vazia.
- [ ] **Passo 2: escrever o teste** — copiar o roteiro, renomear a classe, ler a pasta de `BESWARM_DOCS_SHOTS_DIR`
  (`QSKIP` sem ela), tratar o aviso `QWindowsWindow::setGeometry` com `ignoreLogMessage`, e cobrir a tabela acima. Um
  passo que não consegue chegar à sua tela falha o teste com o nome da tela (não é mais só anotado). Para o fundo do
  mapa, tentar os mapas reais do provedor padrão; se o teste não conseguir baixá-los, seguir com o fundo do simulador
  (a tarefa 7 diz isso no guia).
- [ ] **Passo 3: rodar** com `BESWARM_DOCS_SHOTS_DIR=docs/beswarm/imagens` (caminho absoluto). Esperado: saída 0, uma
  imagem por linha da tabela, `tour-notes.txt` sem `FAIL`. Mover `tour-notes.txt` e `tour-log.txt` para fora da pasta.
- [ ] **Passo 4: conferir** — olhar cada imagem (o assunto aparece, nada cortado, nenhum diálogo perdido por cima) e o
  total: `du -ch docs/beswarm/imagens/*.png | tail -1` ≤ 10 MB.
- [ ] **Passo 5: commit** — `test(docs): add the BeSwarm docs screenshot tour` com o teste, o CMake e as imagens.

### Task 2: entrada do guia de merge e regra no AGENTS.md

**Arquivos:**

- Criar: `docs/beswarm/MERGE-GUIDE.md`
- Modificar: `AGENTS.md` (nova seção no fim)

**Interfaces:**

- Produz: as seções 1–3 e 6–9 do desenho (uso do guia, ponto de partida, procedimento de merge, pontos de conflito,
  registros e build, checklist da marca, verificação depois do merge, como manter em dia), com links para os quatro
  arquivos de área. A seção 10 (índice) fica para a tarefa 8.

- [ ] **Passo 1: ver falhar** — `test -f docs/beswarm/MERGE-GUIDE.md && grep -q "docs/beswarm" AGENTS.md`. Esperado:
  falha.
- [ ] **Passo 2: escrever o `MERGE-GUIDE.md`.** Pontos de conflito em ordem pelo tamanho da mudança do fork
  (`git diff --numstat --diff-filter=M 6eb58f084 HEAD | sort -k1,1nr`). A verificação depois do merge lista os comandos
  de build Windows e Linux, os testes da frota, os testes de tela na tela, as falhas já conhecidas no Windows desta
  equipe e o teste de abertura dos pacotes. As falhas conhecidas (ctest `Unit|Integration` sem `Flaky|Network`, testes
  de tela excluídos, em 00f63bcd0) são, por nome: `BluetoothWorkerTest`, `CMake.CoverageCleanWithoutGcovr`,
  `CMake.CoverageProjectTargets`, `CMake.CoverageReleaseRequest`, `CMake.MoccacheLauncherStable`,
  `CMake.PythonVenvStaleCache`, `CMake.SanitizerProjectTargets`, `CMake.SanitizerReleaseRequest`,
  `ComponentInformationCacheTest`, `GPSProtocolRuntimeTest`, `GStreamer.test_windows_installer_guard`,
  `GeoTagControllerTest`, `GstSourceFactoryStreamTest`, `GstVideoReceiverPipelineTest`,
  `GstVideoReceiverReconnectTest`, `JsonResourceAuditTest`, `LinkManagerTest`, `MissionCommandTreeEditorTest`,
  `NTRIPHttpSessionTest`, `ParameterManagerTest.2`, `PlatformTest`, `QGCArchiveModelTest`, `QGCCompressionTest`,
  `VideoManagerTest`; `ParameterManagerTest.1` falha só sob carga paralela. Os testes de tela não rodam no ctest do
  Windows (saem com 0xc0000409): rodam com `--unittest:<Nome> --onscreen`, com a tela ligada.
- [ ] **Passo 3: acrescentar ao `AGENTS.md`** (texto exato):

```markdown
## BeSwarm Fork

This repository is the BeSwarm Vehicle GS fork of QGroundControl. A change to anything the fork added or changed
(listed in `docs/beswarm/MERGE-GUIDE.md`) also updates `docs/beswarm/`: its entry in the merge guide and, when users
see it, the developer guide `docs/beswarm/guia-do-desenvolvedor.md` and its screenshots.
```

- [ ] **Passo 4: verificar** — o comando do passo 1 passa; `prek run --files docs/beswarm/MERGE-GUIDE.md AGENTS.md`
  passa.
- [ ] **Passo 5: commit** — `docs(beswarm): add the merge guide entry point and the AGENTS.md rule`.

### Task 3: guia de merge — área vehicle

**Arquivos:** criar `docs/beswarm/merge-guide/vehicle.md`.

**Interfaces:** consome o formato de entrada e a verificação de cobertura acima (área `vehicle`).

- [ ] **Passo 1: ver falhar** — a verificação de cobertura lista todos os arquivos da área como `MISSING`.
- [ ] **Passo 2: escrever** uma entrada por arquivo, conferindo cada diff no `HEAD`; abrir com um resumo da área (as
  classes centrais e como se ligam ao `Vehicle` e ao `MultiVehicleManager`).
- [ ] **Passo 3: verificar** — a cobertura não imprime nada; toda entrada "modified" tem `Re-apply on conflict`;
  `prek run --files docs/beswarm/merge-guide/vehicle.md` passa.
- [ ] **Passo 4: commit** — `docs(beswarm): document the vehicle files for upstream merges`.

### Task 4: guia de merge — área views

Igual à tarefa 3, com `docs/beswarm/merge-guide/views.md`, a área `views` e o commit
`docs(beswarm): document the view files for upstream merges`. O resumo da área explica onde a tela Fleet, o painel e os
avisos entram no `MainWindow.qml` e no Fly view.

### Task 5: guia de merge — área planning-and-tools

Igual à tarefa 3, com `docs/beswarm/merge-guide/planning-and-tools.md`, a área `planning-and-tools` e o commit
`docs(beswarm): document the planning and tool files for upstream merges`.

### Task 6: guia de merge — área platform-and-build

Igual à tarefa 3, com `docs/beswarm/merge-guide/platform-and-build.md`, a área `platform-and-build` (tudo o que não
casa com as outras três, incluindo `AGENTS.md`, `docs/beswarm/**`, `docs/superpowers/**`, `deploy/**`, `android/**`,
`resources/**`, `cmake/**`, `translations/**`, `tools/tests/**`) e o commit
`docs(beswarm): document the platform and build files for upstream merges`. Os arquivos que as tarefas 7 e 8 ainda vão
criar (`docs/beswarm/guia-do-desenvolvedor.md`) já ganham entrada aqui.

### Task 7: guia do desenvolvedor (pt-BR)

**Arquivos:** criar `docs/beswarm/guia-do-desenvolvedor.md`.

**Interfaces:** consome as imagens da tarefa 1 (pelos slugs da tabela).

- [ ] **Passo 1: ver falhar** — as duas verificações abaixo falham sem o arquivo.

```bash
# imagens: citadas = existentes
diff <(grep -o 'imagens/[^)]*\.png' docs/beswarm/guia-do-desenvolvedor.md | sort -u) \
     <(cd docs/beswarm && ls imagens/*.png | sort)
# termos obrigatórios: cada um aparece pelo menos uma vez
for t in "HOLD ALL" "RTL ALL" "LAND ALL" "TAKEOFF ALL" "START MISSION ALL" "FORCE ARM ALL" "REBOOT ALL" \
         "Mode for ALL" "Cards" "Table" "Flight status" "Messages" "Go / No-Go" "Fleet mission" "Fence & rally" \
         "Parameter profiles" "Flight summary" "Fleet logs" "Operator log" "Restart All" "BeSwarm Fleet" \
         "Wait for a lost link" "MockLink" "dist-windows.ps1" "dist-linux.ps1" "BeSwarmDocsTourUITest"; do
  grep -qF "$t" docs/beswarm/guia-do-desenvolvedor.md || echo "FALTA $t"; done
```

- [ ] **Passo 2: escrever** as três partes do desenho (o que é, uso tela por tela, desenvolvimento), conferindo no
  código cada valor citado (Foco de revisão 1) e apontando para os guias existentes em vez de repeti-los.
- [ ] **Passo 3: verificar** — as duas verificações não imprimem nada; `prek run --files
  docs/beswarm/guia-do-desenvolvedor.md` passa.
- [ ] **Passo 4: commit** — `docs(beswarm): add the developer guide with screenshots`.

### Task 8: índice de arquivos e verificação final

**Arquivos:** modificar `docs/beswarm/MERGE-GUIDE.md` (seção 10).

- [ ] **Passo 1: ver falhar** — a verificação de cobertura com `AREA_FILE=docs/beswarm/MERGE-GUIDE.md` e sem filtro
  lista todos os arquivos.
- [ ] **Passo 2: escrever o índice** — uma tabela com todos os arquivos de `git diff --name-status 6eb58f084 HEAD`:
  caminho, `added`/`modified`, área (com link para o arquivo da área) e commits.
- [ ] **Passo 3: verificar tudo** —
  - a cobertura do índice e a das quatro áreas não imprimem nada;
  - `grep -rnE '[A-Za-z0-9._%+-]+@[A-Za-z0-9.-]+\.[a-z]{2,}' docs/beswarm AGENTS.md | grep -v noreply@anthropic` e a
    busca pelos nomes de autor de `git log --format=%an 6eb58f084..HEAD | sort -u` em `docs/beswarm` não acham nada;
  - `du -ch docs/beswarm/imagens/*.png | tail -1` ≤ 10 MB;
  - `just lint` (ou `prek run --files` em todos os arquivos do branch) passa.
- [ ] **Passo 4: commit** — `docs(beswarm): index every fork file in the merge guide`.
