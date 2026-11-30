# BeSwarm Vehicle GS — Frota multiveículo: fala por veículo, painel maior, prontidão, FORCE ARM ALL, parâmetros e mensagens da frota, reinício geral

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Status (2026-11-30): aguardando revisão do usuário. NÃO EXECUTAR** antes de o usuário aprovar o plano e trocar de
agente. Quem executar começa pela seção "Como retomar" e depois pela Task 0.

**Goal:** Deixar o BeSwarm Vehicle GS prático com vários veículos: silenciar a fala de veículos escolhidos; painel de
frota 50% maior; bolinha de prontidão para armar por veículo; FORCE ARM ALL; escolher o veículo na tela de parâmetros e
aplicar um parâmetro em vários veículos, respeitando versões de firmware e nomes renomeados; janela própria com as
mensagens de todos os veículos (arrastável para outro monitor), com filtro por veículo e limpeza geral; e "Restart All",
que reinicia links e veículos sem fechar o programa.

**Architecture:**

- **Fala por veículo (item 2).** Toda fala que nasce num veículo passa por `Vehicle::_say()`, inclusive as cinco de
  `VehicleLinkManager.cc`, que hoje chamam o `AudioOutput` direto. `_say()` não fala se o veículo está mudo. O
  `MultiVehicleManager` guarda os ids mudos (só na sessão), então o mudo continua se o mesmo id reconectar.
  `Vehicle::audioMuted` expõe isso ao QML.
- **Painel de frota (itens 1, 3, 6, 7 e 8).** `FlyViewFleetPanel.qml` ganha `contentScale: 1.5`, aplicado a largura,
  fontes, botões, campos, bolinhas e ícones. Cada linha mostra a bolinha de link (já existe), a bolinha nova de
  prontidão (`VehicleReadiness`), o botão de mudo e o rótulo de firmware (`Vehicle::firmwareLabel`, ex. "ArduPilot
  4.7.0"). O cabeçalho mostra quantos estão armados, o mudo geral, o botão de mensagens e o aviso "Mixed firmware". O
  FORCE ARM ALL novo usa o mesmo aviso central de 2 etapas do REBOOT ALL.
- **FORCE ARM ALL (item 8) e firmware (item 6).** O `FleetCommandController` ganha o comando `ForceArm`: um único
  `Vehicle::forceArm()` por veículo desarmado, nunca reenviado; sucesso = armado em até 5 s. O número mágico passa a vir
  do plugin de firmware (`FirmwarePlugin::forceArmMagicValue()`: 21196 no padrão MAVLink/PX4, 2989 no ArduPilot). Hoje o
  QGC manda 2989 para todos, e o PX4 não força o arm com esse valor.
- **Mensagens da frota (itens 5 e 9).** O `FleetMessageModel`, criado pelo `MultiVehicleManager` na partida, junta
  toda mensagem que a lista de cada veículo guarda (STATUSTEXT e eventos), com a mais nova primeiro e filtro por
  veículo. A janela `FleetMessagesWindow.qml` é uma janela do sistema, arrastável para outro monitor, que lembra posição
  e tamanho. "Clear all vehicles" limpa a janela e a lista de cada veículo.
- **Parâmetros (itens 4 e 6).** Na tela de parâmetros, um combo escolhe o veículo: ele troca o veículo ativo e a tela
  continua em Parameters. No diálogo de edição, a seção "Also apply to other vehicles" lista os outros veículos via
  `FleetParameterController`. O parâmetro é procurado pelo nome e pelos nomes antigos/novos das tabelas de renomeação do
  plugin. Só recebe o valor um veículo com mesmo autopiloto, mesma classe de veículo, parâmetros carregados, mesma
  unidade bruta e valor válido nos limites dele. Nada vai para veículo não marcado. O resultado sai numa mensagem do app.
- **Restart All (item 10).** `FleetRestartController` (singleton QML): suspende novas conexões, desconecta todos os
  links, espera os veículos saírem (até 10 s), limpa mensagens e mudos e reconecta os links não dinâmicos que estavam
  conectados. Os dinâmicos (UDP e serial automáticos) voltam sozinhos pelo timer do `LinkManager`. A entrada é "Restart
  All" no menu principal (ícone do app, ao lado de "Close"), com confirmação que avisa dos veículos armados.
- **Paralelismo:** Onda 0 (contrato, coordenador) → Onda 1 (B: C++ e testes ∥ C: QML ∥ D: testes de UI, arquivos
  disjuntos) → Onda 2 (integração, testes, lint, distribuição Windows ∥ Linux).

**Tech Stack:** Qt 6.12.0 (`msvc2022_64` no Windows, `gcc_64` no Linux), CMake ≥ 3.28 + Ninja, C++20, QML, QtTest +
MockLink, PowerShell 5.1, WSL2 `Ubuntu-26.04` (só para o build Linux), uv 0.13.7 + prek (lint no Windows).

**Spec:** pedido do usuário em 2026-11-30:

1. Tornar o programa mais amigável a diversos veículos.
2. Deixar mutar mensagens sonoras só de um ou de vários veículos.
3. Aumentar em 50% o tamanho do menu que tem os botões de takeoff, land, rtl e reboot.
4. Tornar a gestão de parâmetros mais fácil para múltiplos veículos: deixar escolher que veículo editar ou editar um
   mesmo parâmetro em vários.
5. Fazer o mesmo para a tela de mensagens do(s) veículo(s); criar uma opção que mostre isso num popup destacado, para
   arrastar para outro monitor.
6. Cuidados com versões diferentes de firmware nos veículos e com nomes de parâmetros.
7. Duplicar o sinal ao lado do nome do veículo que hoje mostra o status da comunicação, para que uma nova bolinha
   indique se o veículo está "armable" ou não.
8. Criar um "force arm" para todos os veículos.
9. Criar opção de limpar todas as mensagens dos veículos.
10. Criar a opção de reiniciar tudo, sem ter que fechar e reabrir o programa.

Requisitos do plano: paralelizar com vários agentes; poder ser interrompido e retomado; permitir que outro modelo
assuma; ser detalhado o bastante para que um modelo menos sofisticado não precise planejar nem ponderar; ser criado
agora e não rodar até o usuário trocar de agente.

Contexto: `docs/superpowers/plans/2026-11-23-beswarm-acoes-da-frota.md` (painel de frota, aviso central de confirmação,
`FleetCommandController` com RTL/Land/Takeoff/Reboot; já executado, no `master` em `d8afb7ba7`).

## Global Constraints

- Branch base: `master` com este plano commitado (assunto `docs: add the BeSwarm fleet multi-vehicle plan`, pai
  `d8afb7ba7`). Integração: `feat/fleet-multivehicle`. Agente B: `feat/fleet-multivehicle-core`. Agente D:
  `feat/fleet-multivehicle-uitests`.
- **Sem** `git push`, PR ou merge em `master` sem autorização explícita do usuário. Commits locais nos branches dos
  agentes são permitidos (a integração depende deles), sempre com `git add <arquivos da task>` (nunca `-A`/`.`).
- Conventional Commits, terminando com a linha `Co-Authored-By:` do modelo executor. **Um commit por task, com o
  assunto exato da tabela "Commits por task"**: é por ele que se descobre o que já foi feito ao retomar.
- Identidade interna inalterada: executável `QGroundControl` / `QGroundControl.exe`, `QGC_APP_NAME`, pastas de
  configuração. Nome exibido: `BeSwarm Vehicle GS`.
- **Windows primeiro:** edição, git, lint, testes, cópia e hashes no Windows. O WSL só compila e empacota o Linux, e
  quem o chama é o `deploy\beswarm\dist-linux.ps1`.
- Estilo (`CODING_STYLE.md`): 4 espaços, LF, ≤ 120 colunas; C++ com membros `_privados`, chaves sempre, sem
  `Q_ASSERT`, `[[nodiscard]]` onde o retorno importa; QML sem tamanhos/cores fixos (`ScreenTools`, `QGCPalette`),
  `qsTr()` em todo texto visível, `Connections` com sintaxe de função, ordem de arquivo do `CODING_STYLE.md`; testes
  sem `QTest::qWait(<n>)` nem `QTest::ignoreMessage` (usar `QTRY_*_WITH_TIMEOUT`, `QTest::qWaitFor`,
  `QSignalSpy::wait`, `expectLogMessage`/`ignoreLogMessage`/`expectAppMessage` + `verifyExpectedLogMessage()`).
- Categorias de log novas: `FleetMessageModelLog` (`"Vehicle.FleetMessageModel"`), `FleetRestartControllerLog`
  (`"Vehicle.FleetRestartController"`), `FleetParameterControllerLog` (`"QmlControls.FleetParameterController"`). As
  existentes continuam (`FleetCommandControllerLog`, `VehicleLog`, `MultiVehicleManagerLog`). Mensagem ao usuário:
  `QGC::showAppMessage(...)` (`#include "AppMessages.h"`).
- Firmware Plugin: nada de `if (px4)`/`if (apm)`. O número do force arm vem de `FirmwarePlugin::forceArmMagicValue()`;
  os nomes renomeados vêm de `FirmwarePlugin::paramNameRemapMajorVersionMap()`.
- Segurança: force arm **nunca** é reenviado; parâmetro **nunca** vai para veículo não marcado; FORCE ARM ALL e REBOOT
  ALL sempre com 2 confirmações no centro da tela; "Restart All" sempre com confirmação.
- Unity build: nomes locais de arquivo (namespace anônimo/`static`) não podem repetir nomes de outros `.cc`.
- Traduções `.ts` não são tocadas: strings novas em inglês, com `qsTr()`/`tr()`.
- Sem configurações (Facts) novas neste plano.
- O preset `Windows` (Release) tem `QGC_BUILD_TESTING=OFF`. Testes rodam **só** no build Debug existente
  `C:\gits\qgroundcontrol\.claude\worktrees\fleet-core\build\Windows-debug` (incremental, `QGC_BUILD_TESTING=ON`,
  multi-config: `ctest -C Debug`). Não configurar outro build Debug.
- No Windows, os testes de UI (`test/QmlUITests`) **não** rodam pelo `ctest` (crash 0xc0000409 com backend Quick
  offscreen). Rodam na tela com o executável Debug: bloco **RUN-UITEST**.
- Nesta máquina não há `just`; o `uv` 0.13.7 está em `%APPDATA%\Python\Python312\Scripts`, fora do `PATH`, e o `bash`
  do `PATH` é o lançador do WSL. Todo lint usa o bloco **LINT-ENV**.
- Cada chamada de shell do executor é um processo novo: repita o bloco **PS-ENV** em toda chamada que compila ou roda
  teste. Comandos que podem passar de 2 minutos (build, ctest completo, distribuição) rodam em background.
- Ninguém decide desenho durante a execução. Se algo do plano não bater com o código (nome, linha, assinatura), siga o
  mais próximo do Contrato e anote no relatório. Se a diferença muda o que o usuário vê ou o que é enviado ao veículo,
  pare e pergunte.

## Decisões adotadas (padrões; se o usuário pedir outra coisa na revisão, ajustar a task indicada)

1. **Item 1** = os itens 2–10 e, no painel, a contagem de armados no cabeçalho, o rótulo de firmware por veículo e o
   aviso "Mixed firmware". Nada mais é redesenhado. (C1)
2. **Mudo** vale para toda fala que nasce no veículo: modo de voo, armado/desarmado, bateria, cerca, STATUSTEXT falado,
   perda e retorno de link. Não é salvo entre execuções do app (assim ninguém esquece um veículo mudo); continua se o
   mesmo id reconectar; "Restart All" limpa. "Mute all" afeta só os veículos conectados naquele momento. O mudo global
   do app (Settings) continua valendo para todos. (B1, C1)
3. **+50%** = fator fixo 1,5 em todo o painel de frota: largura 36 → 54 caracteres, fontes, altura dos botões, campos,
   bolinhas e ícones. Não vira configuração. O aviso central de confirmação não muda. (C1)
4. **Parâmetros**: o combo troca o veículo ativo (toda a tela Configure passa a mostrar o veículo escolhido). Aplicar
   em outros veículos é opt-in (nenhum marcado ao abrir o diálogo), copia o **valor bruto** e só vale para alvos
   compatíveis (regras P1–P10). "Reset To Default" continua valendo só para o veículo da tela. O resultado sai numa
   mensagem do app. (B4, C4)
5. **Janela de mensagens**: janela do sistema, uma instância só. Guarda posição e tamanho (`FleetMessagesWindowGeometry`)
   e reabre centralizada na janela principal se a posição salva estiver fora de todas as telas. Guarda até 2000
   mensagens (as mais antigas saem). Mensagens de veículo desconectado ficam até "Clear all vehicles" ou "Restart All".
   Abre pelo botão de mensagens do painel de frota e pelo botão "All vehicles…" da aba Vehicle Messages. Links
   `param://` na janela não abrem editor. (B2, C2)
6. **Bolinha de prontidão**: verde = armado ou `readiness.canArm`; vermelha = não pode armar e o status é conhecido;
   cinza = status `Unknown`/`Syncing` ou veículo sem `readiness`. Dica (tooltip) ao passar o mouse, com o `prearmError`
   quando houver. (C1)
7. **FORCE ARM ALL**: só veículos desarmados (os armados ficam "skipped"); não decola; 5 s para confirmar o arm. Botão
   vermelho numa linha própria, acima de TAKEOFF ALL/REBOOT ALL (longe de RTL ALL/LAND ALL). (B3, C1)
8. **Limpar mensagens**: sem confirmação, como o "Clear" atual. (C2)
9. **Restart All** = reinício "leve", dentro do processo: cancela o comando da frota, desconecta e reconecta os links,
   limpa veículos, mensagens e mudos. Não relança o executável e não mexe em configurações, planos, mapas nem vídeo.
   Links que o usuário desconectou à mão antes do reinício continuam desconectados. Se o usuário preferir relançar o
   executável, refazer a Task B5. (B5, C3)
10. **Distribuição**: gerar de novo os pacotes Windows e Linux no fim, como nos planos anteriores (Task 3). Se o usuário
    disser que não quer, pular a Task 3.

## Review Focus

1. **Veículo desconecta com um parâmetro ainda sendo aplicado nele** → o alvo vira `Failed` com "Vehicle
   disconnected", sem crash, e o resumo sai mesmo assim. → B4 `_testTargetRemovedWhileSending`.
2. **"Restart All" com comando da frota em curso e aviso central aberto** → o comando é cancelado, o aviso fecha sem
   executar e nada é enviado depois. → D2 `_testRestartAllFromMenu`.
3. **O monitor onde a janela de mensagens estava foi desconectado** (posição salva fora de todas as telas) → a janela
   reabre visível sobre a janela principal. → D2 `_testMessagesWindowIgnoresOffscreenGeometry`.
4. **Mensagem do veículo com `<`, `>` ou `&`** → aparece literal, sem virar HTML. → B2 `_testHtmlIsEscaped`.
5. **Veículo mudo que reconecta; veículo novo depois de "Mute all"** → o mudo é por id e continua; o veículo novo fala.
   → B1 `_testMuteKeptForIdAndNotForNewVehicles`.

Também cobertos (fora dos 5): parâmetro renomeado entre 4.6 e 4.7 → B4 `_testResolvesRenamedParameter`; número do
force arm por firmware → B3 `_testForceArmUsesFirmwareMagic`; LAND ALL durante o force arm → B3
`_testLandReachesVehicleBeingForceArmed`.

---

## Organização: ondas, agentes e posse de arquivos

```text
Onda 0 (coordenador, ~1 h): Task 0 → Task 1 ─► Onda 1: B1→B2→B3→B4→B5 ∥ C1→C2→C3→C4 ∥ D1→D2 ─► Onda 2: Task 2 → Task 3 (Win ∥ Linux) → Task 4
```

| Agente | Onde trabalha | Branch | Build | Tasks |
| --- | --- | --- | --- | --- |
| Coordenador | `C:\gits\qgroundcontrol` | `feat/fleet-multivehicle` | `build\Windows` (Release, incremental) | 0, 1, 2, 3, 4 |
| B — C++ | worktree `C:\gits\qgroundcontrol\.claude\worktrees\fleet-core` | `feat/fleet-multivehicle-core` | `build\Windows-debug` do próprio worktree (já existe, com testes) | B1, B2, B3, B4, B5 |
| C — QML | `C:\gits\qgroundcontrol` (o coordenador fica ocioso na Onda 1) | `feat/fleet-multivehicle` | `build\Windows` (Release, incremental) | C1, C2, C3, C4 |
| D — Testes de UI | worktree `C:\gits\qgroundcontrol\.claude\worktrees\fleet-extras` | `feat/fleet-multivehicle-uitests` | nenhum na Onda 1 (executa na Onda 2) | D1, D2 |

Só existe um build Debug com testes, por isso há um único agente C++ (B), que faz as suas tasks em sequência. B é o
caminho crítico.

Posse de arquivos (ninguém edita arquivo de outro dono; a integração não pode ter conflito):

| Dono | Arquivos |
| --- | --- |
| Onda 0 | `src/Vehicle/Vehicle.h`, `src/Vehicle/Vehicle.cc` (só o que o Contrato manda), `src/Vehicle/MultiVehicleManager.h` e `.cc`, parte pública de `src/Vehicle/FleetCommandController.h`, stub em `src/Vehicle/FleetCommandController.cc`, novos `src/Vehicle/FleetMessageModel.h`/`.cc`, `src/Vehicle/FleetRestartController.h`/`.cc`, `src/QmlControls/FleetParameterController.h`/`.cc`, `src/Vehicle/CMakeLists.txt`, `src/QmlControls/CMakeLists.txt` |
| B | depois da Onda 0, todos os arquivos C++ da linha acima, mais `src/Vehicle/VehicleLinkManager.cc`, `src/FirmwarePlugin/FirmwarePlugin.h`, `src/FirmwarePlugin/APM/APMFirmwarePlugin.h`, `src/Comms/MockLink/MockLink.h` e `.cc`, `test/Vehicle/FleetCommandControllerTest.h` e `.cc`, `test/Vehicle/CMakeLists.txt` e os novos `test/Vehicle/FleetTestBase.h`/`.cc`, `VehicleAudioMuteTest.h`/`.cc`, `FleetMessageModelTest.h`/`.cc`, `FleetParameterControllerTest.h`/`.cc`, `FleetRestartControllerTest.h`/`.cc` (todos em `test/Vehicle/`) |
| C | `src/FlyView/FlyViewFleetPanel.qml`, `src/FlyView/FleetMessagesWindow.qml` (novo), `src/FlyView/CMakeLists.txt`, `src/MainWindow/MainWindow.qml`, `src/Toolbar/MainStatusIndicator.qml`, `src/Toolbar/SelectViewDropdown.qml`, `src/QmlControls/ParameterEditor.qml`, `src/QmlControls/ParameterEditorDialog.qml`, `src/Vehicle/VehicleSetup/VehicleConfigView.qml` |
| D | `test/QmlUITests/FlyViewFleetPanelUITest.h` e `.cc`, `test/QmlUITests/FleetMultiVehicleUITest.h` e `.cc` (novos), `test/QmlUITests/CMakeLists.txt` |
| Onda 2 | só correções em commits `fix(...)`/`style: ...` (Task 2), mais `src/FlyView/FlyViewWidgetLayer.qml` se o teste de layout exigir (Task 2, Step 4) |

Tempo estimado: Onda 0 ≈ 1 h; Onda 1 ≈ 5 h (B domina; C ≈ 3 h; D ≈ 2 h 30); Onda 2 ≈ 2 h + distribuição ≈ 1 h.

### Commits por task

| Task | Branch onde nasce | Assunto exato do commit |
| --- | --- | --- |
| (antes da Task 0) | `master` | `docs: add the BeSwarm fleet multi-vehicle plan` |
| 1 | `feat/fleet-multivehicle` | `feat(fleet): add the multi-vehicle fleet interfaces` |
| B1 | `feat/fleet-multivehicle-core` | `feat(fleet): mute the speech of chosen vehicles` |
| B2 | `feat/fleet-multivehicle-core` | `feat(fleet): collect the messages of every vehicle in one list` |
| B3 | `feat/fleet-multivehicle-core` | `feat(fleet): force arm every disarmed vehicle with the firmware's own magic value` |
| B4 | `feat/fleet-multivehicle-core` | `feat(fleet): apply a parameter to several vehicles across firmware renames` |
| B5 | `feat/fleet-multivehicle-core` | `feat(fleet): restart every link and vehicle without closing the app` |
| C1 | `feat/fleet-multivehicle` | `feat(flyview): scale the fleet panel and show arming readiness, speech mute, firmware and force arm` |
| C2 | `feat/fleet-multivehicle` | `feat(flyview): show the messages of every vehicle in a window of their own` |
| C3 | `feat/fleet-multivehicle` | `feat(toolbar): restart all links and vehicles from the main menu` |
| C4 | `feat/fleet-multivehicle` | `feat(params): choose the vehicle and apply a parameter to other vehicles` |
| D1 | `feat/fleet-multivehicle-uitests` | `test(flyview): cover the scaled fleet panel, readiness dot, speech mute and force arm` |
| D2 | `feat/fleet-multivehicle-uitests` | `test(fleet): cover the fleet messages window, restart all and multi-vehicle parameters` |
| 2 | `feat/fleet-multivehicle` | os de B e D trazidos por cherry-pick (mesmo assunto), mais `fix(...)` e `style: fix lint findings in fleet multi-vehicle files` se precisar |

## Como retomar (interrupção ou troca de modelo)

Quem assume (outro modelo, outro coordenador ou o mesmo depois de uma pausa) faz isto, nesta ordem:

1. Ler este arquivo inteiro, `AGENTS.md` e `CODING_STYLE.md`.
2. Rodar o bloco **ESTADO**. Uma task está feita quando o assunto dela (tabela acima) aparece no branch indicado. Depois
   da Task 2, tudo aparece em `feat/fleet-multivehicle`.
3. Alterações não commitadas num checkout/worktree: ver `git status --short`. Se os arquivos são da próxima task não
   feita do dono daquele lugar (tabela de posse), continuar essa task a partir do passo de build/teste; o código já
   escrito fica e os testes dizem o que falta. Se não der para saber de qual task são, **parar e perguntar ao
   usuário**. Nunca `git checkout -- <arquivo>`, `git reset --hard`, `git clean` ou `git stash drop`.
4. Build interrompido: rodar o mesmo comando de novo (é incremental).
5. Despachar só os agentes que ainda têm task por fazer, com os Briefs do fim deste arquivo, dizendo de qual task cada
   um começa. A Onda 2 só começa quando B5, C4 e D2 estiverem commitados.
6. Agente que só tem commits até a metade da sua lista (ex.: B parou depois de B3): continuar na task seguinte, no
   mesmo branch e worktree. Não refazer task commitada.

### Bloco ESTADO (PowerShell)

```powershell
$r = 'C:\gits\qgroundcontrol'
"master: " + (git -C $r log -1 --format='%h %s' master)
foreach ($b in 'feat/fleet-multivehicle', 'feat/fleet-multivehicle-core', 'feat/fleet-multivehicle-uitests') {
    "== $b"
    git -C $r log --format='%h %s' "master..$b"
}
foreach ($w in $r, "$r\.claude\worktrees\fleet-core", "$r\.claude\worktrees\fleet-extras") {
    "== $w"
    git -C $w status --short --branch
}
```

"unknown revision" num branch = ele ainda não existe (Task 0 ou Task 0 Step 4 não feitos).

### Bloco PS-ENV (Windows, toda chamada que compila ou roda teste)

```powershell
$vs = 'C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools'
Import-Module "$vs\Common7\Tools\Microsoft.VisualStudio.DevShell.dll"
Enter-VsDevShell -VsInstallPath $vs -DevCmdArguments '-arch=x64 -host_arch=x64' -SkipAutomaticLocation | Out-Null
$env:QT_ROOT_DIR      = 'C:\Qt\6.12.0\msvc2022_64'
$env:CPM_SOURCE_CACHE = 'C:\gits\qgroundcontrol\.cache\CPM'   # cache compartilhado pelos worktrees
$env:QGC_PYTHON_ENV   = 'C:\gits\qgroundcontrol\tools\.venv'  # worktrees não têm tools\.venv próprio
```

Para **executar** binários/testes de um diretório de build `$b` (o build não copia as DLLs do Qt e do GStreamer),
acrescentar no mesmo processo:

```powershell
$gst = (Select-String -Path "$b\CMakeCache.txt" -Pattern '^QGC_GST_RESOLVED_ROOT:INTERNAL=(.*)$').Matches[0].Groups[1].Value -replace '/', '\'
$env:Path = "$env:QT_ROOT_DIR\bin;$gst\bin;$env:Path"
```

Testes C++ (`$b = 'C:\gits\qgroundcontrol\.claude\worktrees\fleet-core\build\Windows-debug'`):
`ctest --test-dir $b -C Debug -R <Nome> --output-on-failure`. O `ctest` não mostra qual caso falhou; para ver, rodar
`Start-Process -Wait -PassThru -FilePath "$b\Debug\QGroundControl.exe" -ArgumentList '--unittest:<Nome>','--unittest-output',"$env:TEMP\<Nome>.xml"`
e ler `testcase/failure/@message` no XML (JUnit). Usar `Start-Process`, não `&`: o PowerShell 5.1 trata a linha "QML
debugging is enabled" do stderr como erro.

### Bloco RUN-UITEST (Windows, teste de UI na tela)

PS-ENV + bloco de execução acima com `$b = 'C:\gits\qgroundcontrol\.claude\worktrees\fleet-core\build\Windows-debug'`,
e então (trocar `<Nome>`):

```powershell
& "$b\Debug\QGroundControl.exe" --unittest:<Nome> --onscreen --allow-multiple 2>&1 | Out-String
"exit=$LASTEXITCODE"
```

Esperado: `Totals: <n> passed, 0 failed` e `exit=0`. O `2>&1` é obrigatório (executável de subsistema GUI). Não mexer
no mouse/teclado durante a execução.

### Bloco LINT-ENV (Windows, toda chamada de lint)

```powershell
$env:Path = "C:\Program Files\Git\bin;$env:APPDATA\Python\Python312\Scripts;C:\Qt\6.12.0\msvc2022_64\bin;$env:Path"  # bash = Git Bash; uv 0.13.7; qmllint
$env:UV_PROJECT_ENVIRONMENT = 'C:\gits\qgroundcontrol\tools\.venv'  # worktrees reaproveitam o venv do checkout principal
$env:QT_ROOT_DIR = 'C:\Qt\6.12.0\msvc2022_64'
$env:PRE_COMMIT_FROM_REF = 'master'  # sem isto o clang-format checa os arquivos inteiros
```

Conferir uma vez por processo: `(Get-Command bash).Source` = `C:\Program Files\Git\bin\bash.exe`. Comando, na raiz do
checkout/worktree: `uv run --frozen --project tools --group dev prek run --files <arquivos>`.

---

## Contrato (criado na Onda 0, usado por todos)

### C++ — `Vehicle` (`src/Vehicle/Vehicle.h`)

Inserções, no estilo de alinhamento das linhas vizinhas:

1. Depois de `Q_PROPERTY(bool readyToFly ...)`:

   ```cpp
   Q_PROPERTY(bool    audioMuted    READ audioMuted    WRITE setAudioMuted NOTIFY audioMutedChanged)
   Q_PROPERTY(QString firmwareLabel READ firmwareLabel                     NOTIFY firmwareLabelChanged)
   ```

2. Na seção pública, logo depois de `bool readyToFly() const ...`:

   ```cpp
   /// Speech from this vehicle is muted for the session (MultiVehicleManager keeps it per vehicle id)
   bool    audioMuted   () const;
   void    setAudioMuted(bool muted);
   /// Autopilot and version, e.g. "ArduPilot 4.7.0"; only the autopilot while the version is unknown
   QString firmwareLabel() const;
   #ifdef QGC_UNITTEST_BUILD
   /// Lowercase texts that _say() handed to AudioOutput, oldest first
   QStringList spokenTextsForTest() const { return _spokenTextsForTest; }
   #endif
   ```

3. Em `signals:`, logo depois de `void readyToFlyChanged(...)`:

   ```cpp
   void audioMutedChanged   (bool audioMuted);
   void firmwareLabelChanged();
   /// Every message the vehicle message list stores, events included, HTML escaped like that list
   void statusTextLogged    (int componentId, int severity, const QString& htmlText);
   ```

4. Membro privado, logo depois de `bool _readyToFly = false;`:

   ```cpp
   #ifdef QGC_UNITTEST_BUILD
   QStringList _spokenTextsForTest;
   #endif
   ```

Corpos da Onda 0, em `Vehicle.cc`, logo depois de `Vehicle::forceArm()`: `audioMuted()` retorna
`MultiVehicleManager::instance()->vehicleAudioMuted(id())`; `setAudioMuted(muted)` chama
`MultiVehicleManager::instance()->setVehicleAudioMuted(id(), muted)` (esses dois já são os finais);
`firmwareLabel()` retorna `firmwareTypeString()` (stub; B3 completa).

### C++ — `MultiVehicleManager` (`src/Vehicle/MultiVehicleManager.h`)

- Forward declaration `class FleetMessageModel;` junto de `class Vehicle;`; `Q_MOC_INCLUDE("FleetMessageModel.h")` junto
  dos outros; `#include <QtCore/QSet>`.
- Depois de `Q_PROPERTY(Vehicle *offlineEditingVehicle ...)`:
  `Q_PROPERTY(FleetMessageModel *fleetMessages READ fleetMessages CONSTANT)`.
- Públicos, depois de `offlineEditingVehicle()`:

  ```cpp
  FleetMessageModel *fleetMessages() const { return _fleetMessages; }

  /// Speech of this vehicle id stays muted for the rest of the session, also after the vehicle reconnects
  Q_INVOKABLE bool vehicleAudioMuted(quint32 vehicleId) const;
  Q_INVOKABLE void setVehicleAudioMuted(quint32 vehicleId, bool muted);
  /// Mutes or unmutes the vehicles connected now; vehicles that connect later start unmuted
  Q_INVOKABLE void setAllVehiclesAudioMuted(bool muted);
  void clearVehicleAudioMutes();
  ```

- Sinal: `void vehicleAudioMutedChanged(quint32 vehicleId, bool muted);`
- Privados: `FleetMessageModel *_fleetMessages = nullptr;` declarado logo depois de `_selectedVehicles`, e
  `QSet<quint32> _audioMutedVehicleIds;`.
- Construtor: `, _fleetMessages(new FleetMessageModel(this))` logo depois de `, _selectedVehicles(...)` (ordem de
  declaração). Isso já é final na Onda 0.
- Stubs da Onda 0: `vehicleAudioMuted` retorna `false`; os outros três só fazem
  `qCDebug(MultiVehicleManagerLog) << "not implemented";`.

### C++ — `FleetMessageModel` (novo, `src/Vehicle/FleetMessageModel.h`)

```cpp
#pragma once

#include <QtCore/QAbstractListModel>
#include <QtCore/QList>
#include <QtCore/QLoggingCategory>
#include <QtCore/QSet>
#include <QtCore/QTime>
#include <QtQmlIntegration/QtQmlIntegration>

class MultiVehicleManager;
class Vehicle;

Q_DECLARE_LOGGING_CATEGORY(FleetMessageModelLog)

/// Messages of every vehicle, newest first, limited to the vehicles the user chose to see
class FleetMessageModel : public QAbstractListModel
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Owned by MultiVehicleManager")
    Q_PROPERTY(int count READ count NOTIFY countChanged)
    Q_PROPERTY(QList<int> hiddenVehicleIds READ hiddenVehicleIds NOTIFY hiddenVehicleIdsChanged)

public:
    explicit FleetMessageModel(MultiVehicleManager* manager);

    enum Roles
    {
        VehicleIdRole = Qt::UserRole + 1,
        ComponentIdRole,
        SeverityRole,
        TextRole,
        TimeRole
    };

    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    int count() const { return rowCount(); }
    /// Hidden vehicle ids in ascending order
    QList<int> hiddenVehicleIds() const;

    Q_INVOKABLE bool vehicleShown(int vehicleId) const;
    Q_INVOKABLE void setVehicleShown(int vehicleId, bool shown);
    Q_INVOKABLE void showOnlyVehicle(int vehicleId);
    Q_INVOKABLE void showAllVehicles();
    /// Empties this list and the message list of every connected vehicle
    Q_INVOKABLE void clearAll();
    /// Empties this list and shows every vehicle again, without touching the vehicles
    void reset();

#ifdef QGC_UNITTEST_BUILD
    void appendForTest(quint32 vehicleId, int severity, const QString& htmlText) { _append(vehicleId, 0, severity, htmlText); }
#endif

    static constexpr int kMaxMessages = 2000;

signals:
    void countChanged();
    void hiddenVehicleIdsChanged();

private:
    struct Entry
    {
        quint32 vehicleId = 0;
        int componentId = 0;
        int severity = 0;
        QString text;
        QTime time;
    };

    void _vehicleAdded(Vehicle* vehicle);
    void _append(quint32 vehicleId, int componentId, int severity, const QString& htmlText);
    void _rebuildVisibleRows();

    QList<Entry> _entries;      ///< Newest first
    QList<int> _visibleRows;    ///< Indexes into _entries that pass the filter, in the same order
    QSet<quint32> _hiddenVehicleIds;
};
```

Nomes das roles (QML): `vehicleId`, `componentId`, `severity`, `text`, `time` (`QString` `"hh:mm:ss"`). Na Onda 0 o
`.cc` define a categoria (`QGC_LOGGING_CATEGORY(FleetMessageModelLog, "Vehicle.FleetMessageModel")`), o construtor
(sem conexões), `rowCount` = `_visibleRows.size()`, `data` = `QVariant()`, `roleNames` completo, `hiddenVehicleIds` vazio,
`vehicleShown` = `true` e o resto como stubs com `qCDebug(FleetMessageModelLog) << "not implemented";` (`_append` e
`_rebuildVisibleRows` vazios).

### C++ — `FleetCommandController` (parte pública)

- `enum class Command { None, RTL, Land, Takeoff, Reboot, ForceArm };` (`ForceArm` no fim; um enumerador por linha, como
  o clang-format deixa).
- `Q_INVOKABLE void forceArmAll();` logo depois de `rebootAll()`.
- `static constexpr int kForceArmTimeoutMs = 5000;` logo depois de `kRebootTimeoutMs`.
- Comentário da classe: `/// Sends RTL, Land, Takeoff, Reboot or Force Arm to every connected vehicle and tracks the result per vehicle.`
- Stub da Onda 0: `forceArmAll()` só com `qCDebug(FleetCommandControllerLog) << "not implemented";`.

### C++ — `FleetParameterController` (novo, `src/QmlControls/FleetParameterController.h`)

```cpp
#pragma once

#include <QtCore/QLoggingCategory>
#include <QtCore/QObject>
#include <QtCore/QPointer>
#include <QtCore/QStringList>
#include <QtCore/QVariant>
#include <QtQmlIntegration/QtQmlIntegration>

#include "FirmwarePlugin.h"
#include "QmlObjectListModel.h"

class Fact;
class QTimer;
class Vehicle;

Q_DECLARE_LOGGING_CATEGORY(FleetParameterControllerLog)

/// One other vehicle that may receive the parameter value being edited
class FleetParameterTarget : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Created by FleetParameterController")
    Q_PROPERTY(int vehicleId READ vehicleId CONSTANT)
    Q_PROPERTY(QString vehicleLabel READ vehicleLabel CONSTANT)
    Q_PROPERTY(QString parameterName READ parameterName CONSTANT)
    Q_PROPERTY(QString valueText READ valueText NOTIFY stateChanged)
    Q_PROPERTY(bool applicable READ applicable CONSTANT)
    Q_PROPERTY(QString reason READ reason NOTIFY stateChanged)
    Q_PROPERTY(bool selected READ selected WRITE setSelected NOTIFY selectedChanged)
    Q_PROPERTY(ApplyState state READ state NOTIFY stateChanged)

public:
    enum class ApplyState
    {
        Idle,
        Sending,
        Succeeded,
        Failed
    };
    Q_ENUM(ApplyState)

    FleetParameterTarget(Vehicle* vehicle, Fact* fact, const QString& reason, QObject* parent);

    int vehicleId() const;
    QString vehicleLabel() const;
    /// Name on this vehicle, which differs from the edited one when the firmware renamed it; empty when missing
    QString parameterName() const;
    QString valueText() const;
    bool applicable() const { return _reason.isEmpty(); }
    QString reason() const { return _reason; }
    bool selected() const { return _selected; }
    void setSelected(bool selected);
    ApplyState state() const { return _state; }

signals:
    void selectedChanged();
    void stateChanged();

private:
    friend class FleetParameterController;

    QPointer<Vehicle> _vehicle;
    QPointer<Fact> _fact;
    int _vehicleId = 0;
    QString _vehicleLabel;
    QString _reason;
    bool _selected = false;
    ApplyState _state = ApplyState::Idle;
    QTimer* _timer = nullptr;
    QList<QMetaObject::Connection> _connections;
};

/// Lists the other vehicles for a parameter being edited and copies its raw value to the ones the user selected
class FleetParameterController : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    Q_MOC_INCLUDE("Fact.h")
    Q_MOC_INCLUDE("Vehicle.h")
    Q_PROPERTY(QmlObjectListModel* targets READ targets CONSTANT)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)

public:
    explicit FleetParameterController(QObject* parent = nullptr);
    ~FleetParameterController() override;

    /// One target per connected vehicle other than sourceVehicle; none is selected
    Q_INVOKABLE void prepare(Vehicle* sourceVehicle, Fact* sourceFact);
    Q_INVOKABLE void selectAllApplicable();
    /// Sends rawValue to every selected, applicable target and reports the outcome with an app message
    Q_INVOKABLE void applyRawValue(const QVariant& rawValue);

    QmlObjectListModel* targets() { return _targets; }
    bool busy() const;

    /// Every name the firmware gave this parameter across the renames of majorVersion, name first
    static QStringList parameterNameAliases(const FirmwarePlugin::remapParamNameMajorVersionMap_t& remapMap,
                                            int majorVersion, const QString& name);
    /// Name of the parameter on vehicle, following firmware renames; empty when the vehicle has none of them
    static QString resolveParameterName(Vehicle* vehicle, int componentId, const QString& name);
    /// Empty when both raw units match, otherwise the user visible reason
    static QString unitsMismatchReason(const QString& sourceRawUnits, const QString& targetRawUnits);

    static constexpr int kApplyTimeoutMs = 5000;

signals:
    void busyChanged();
    void finished(int succeeded, int failed);

private:
    QmlObjectListModel* _targets = nullptr;
    QPointer<Vehicle> _sourceVehicle;
    QString _sourceName;
};
```

B pode acrescentar membros/métodos **privados**. Na Onda 0 o `.cc` define a categoria
(`"QmlControls.FleetParameterController"`), cria `_targets = new QmlObjectListModel(this)`, implementa os getters
simples do alvo e deixa `prepare` só com `_targets->clearAndDeleteContents();`, `busy` = `false`, os três estáticos
retornando `{name}` / `QString()` / `QString()` e o resto com `qCDebug(...) << "not implemented";`. Conferir o nome exato
do método que esvazia e apaga o conteúdo do `QmlObjectListModel` (`clearAndDeleteContents`) no header dele.

### C++ — `FleetRestartController` (novo, `src/Vehicle/FleetRestartController.h`)

```cpp
#pragma once

#include <QtCore/QElapsedTimer>
#include <QtCore/QList>
#include <QtCore/QLoggingCategory>
#include <QtCore/QObject>
#include <QtQmlIntegration/QtQmlIntegration>

#include "LinkConfiguration.h"

class QTimer;

Q_DECLARE_LOGGING_CATEGORY(FleetRestartControllerLog)

/// Disconnects every link and vehicle and connects the links again, without closing the application
class FleetRestartController : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(bool restarting READ restarting NOTIFY restartingChanged)

public:
    explicit FleetRestartController(QObject* parent = nullptr);

    Q_INVOKABLE void restartAll();
    bool restarting() const { return _restarting; }

    static constexpr int kVehicleRemovalTimeoutMs = 10000;
    static constexpr int kPollIntervalMs = 100;

signals:
    void restartingChanged();
    void restartStarted();
    void restartFinished(int reconnectedLinks);

private:
    void _pollVehicles();
    void _finish();

    bool _restarting = false;
    QList<SharedLinkConfigurationPtr> _reconnectConfigs;
    QTimer* _pollTimer = nullptr;
    QElapsedTimer _waitClock;
};
```

Conferir em `LinkConfiguration.h` que `SharedLinkConfigurationPtr` está declarado ali; se não, incluir o header que o
declara. Na Onda 0 o `.cc` cria `_pollTimer` (filho, `kPollIntervalMs`) e deixa `restartAll()` com
`qCDebug(FleetRestartControllerLog) << "not implemented";`.

### Regras de comportamento (B implementa, C exibe, D testa a UI)

Fala (B1):

- **A1** `Vehicle::_say(text)`: se `audioMuted()`, faz
  `qCDebug(VehicleLog) << "speech muted, vehicle:" << id() << "text:" << text;` e retorna. Senão, em build de teste,
  acrescenta `text.toLower()` em `_spokenTextsForTest`, e chama `AudioOutput::instance()->say(text.toLower())`.
- **A2** Em `VehicleLinkManager.cc`, as 5 chamadas `AudioOutput::instance()->say(<msg>.toLower())` viram
  `_vehicle->_say(<msg>)` (o `_say` já põe em minúsculas). Tirar `#include "AudioOutput.h"` se ficar sem uso.
- **A3** `setVehicleAudioMuted(id, muted)` insere/remove o id de `_audioMutedVehicleIds` e emite
  `vehicleAudioMutedChanged(id, muted)` **só se mudou**. `vehicleAudioMuted(id)` = está no conjunto.
  `setAllVehiclesAudioMuted(m)` chama `setVehicleAudioMuted(v->id(), m)` para cada veículo de `_vehicles`.
  `clearVehicleAudioMutes()` emite `vehicleAudioMutedChanged(id, false)` para cada id e esvazia o conjunto.
- **A4** No construtor principal do `Vehicle` (o que recebe `LinkInterface*`), logo depois de
  `connect(this, &Vehicle::armedChanged, this, &Vehicle::_announceArmedChanged);`: conectar
  `MultiVehicleManager::vehicleAudioMutedChanged` e emitir `audioMutedChanged(muted)` quando o id for o deste veículo.
- **A5** O mudo por veículo não mexe no `AudioOutput` nem no mudo global.

Mensagens (B2):

- **M1** `Vehicle::statusTextLogged` é emitido em `Vehicle::_textMessageReceived` logo antes de
  `m_statusTextHandler->handleHTMLEscapedTextMessage(...)`, com `text.toHtmlEscaped()`, e em
  `Vehicle::_onStatusTextFromEvent` logo antes da chamada ao handler, com o `text` recebido (já vem escapado). O que
  hoje não entra na lista do veículo (calibração PX4 `[cal]`, pré-arm descartado) também não entra aqui.
- **M2** O construtor de `FleetMessageModel` conecta `MultiVehicleManager::vehicleAdded`; para cada veículo novo,
  conecta `Vehicle::statusTextLogged` com `this` como contexto (o Qt desfaz a conexão quando o veículo é destruído).
- **M3** Mensagem nova entra no topo (linha 0) com `QTime::currentTime()`. Com mais de `kMaxMessages` entradas, a mais
  antiga sai. Inserção e remoção visíveis usam `beginInsertRows/beginRemoveRows`; toda mudança de tamanho emite
  `countChanged()`.
- **M4** Linhas visíveis = entradas cujo `vehicleId` não está em `_hiddenVehicleIds`, na mesma ordem.
  `setVehicleShown(id, false)` põe o id no conjunto; `true` tira. `showOnlyVehicle(id)` esconde todo id conhecido
  (veículos conectados + ids presentes nas entradas), menos `id`. `showAllVehicles()` esvazia o conjunto. Toda mudança
  do filtro faz `beginResetModel/endResetModel` e emite `hiddenVehicleIdsChanged()` e `countChanged()`.
- **M5** `clearAll()`: `vehicle->clearMessages()` em todo veículo conectado e esvazia as entradas (o filtro fica).
- **M6** `reset()`: esvazia entradas e filtro, sem tocar nos veículos.
- **M7** Veículo removido: as entradas dele ficam.

Force arm (B3):

- **F1** `forceArmAll()` inicia `Command::ForceArm`. As regras G1–G6 do plano de 2026-11-23 continuam valendo (comando
  novo substitui o anterior sem `finished`, fotografia dos veículos, `busy`, `cancel()`, `vehicleStatus`, remoção).
- **F2** Classificação: `vehicle->armed()` → `Skipped` (`attempt = 0`); senão `Pending` com `attempt = 1`,
  `maxAttempts = 1`.
- **F3** Início por veículo: conectar `armedChanged` (armado → `Succeeded`), chamar `vehicle->forceArm()` **uma vez** e
  iniciar o timer de passo com `kForceArmTimeoutMs`.
- **F4** Tempo esgotado → `Failed` e
  `qCWarning(FleetCommandControllerLog) << "vehicle:" << id << "command:" << _activeCommand << "failed: not armed after" << kForceArmTimeoutMs << "ms"`.
- **F5** Um comando novo que substitui um ForceArm trata as entradas ForceArm `Pending` ou `Cancelled` como "arm já
  enviado" (mesma regra das entradas Takeoff nos passos Arm/Climb): LAND ALL/RTL ALL apertados durante o force arm
  alcançam esses veículos.
- **F6** `Vehicle::forceArm()` manda `MAV_CMD_COMPONENT_ARM_DISARM` com param1 = 1 e param2 =
  `_firmwarePlugin->forceArmMagicValue()`. `FirmwarePlugin`: `virtual float forceArmMagicValue() const { return 21196.0f; }`
  (padrão MAVLink, PX4). `APMFirmwarePlugin`: `float forceArmMagicValue() const override { return 2989.0f; }`.
- **F7** `Vehicle::firmwareLabel()`: `firmwareMajorVersion() == versionNotSetValue` → `firmwareTypeString()`; senão
  `QStringLiteral("%1 %2.%3.%4").arg(firmwareTypeString()).arg(major).arg(minor).arg(patch)`. No construtor principal,
  `firmwareTypeChanged` e `firmwareVersionChanged` são ligados a `firmwareLabelChanged` (sinal para sinal).

Parâmetros (B4):

- **P1** `prepare(sourceVehicle, sourceFact)`: cancela envios pendentes, apaga os alvos anteriores e cria um
  `FleetParameterTarget` por veículo conectado diferente de `sourceVehicle`, na ordem de
  `MultiVehicleManager::vehicles()`. Todos com `selected = false`. Argumento nulo → lista vazia.
- **P2** Componente: `compId = (sourceFact->componentId() == sourceVehicle->defaultComponentId()) ?
  ParameterManager::defaultComponentId : sourceFact->componentId()`.
- **P3** Não aplicável, nesta ordem, com o `reason` exato:
  - `target->firmwareType() != sourceVehicle->firmwareType()` → `tr("Different autopilot")`
  - `target->vehicleClass() != sourceVehicle->vehicleClass()` → `tr("Different vehicle type")`
  - `!target->parameterManager()->parametersReady()` → `tr("Parameters not loaded")`
  - `resolveParameterName(...)` vazio → `tr("Not on this vehicle")`
  - fato do alvo com `readOnly()` → `tr("Read-only on this vehicle")`
  - `unitsMismatchReason(sourceFact->rawUnits(), targetFact->rawUnits())` não vazio → esse texto
- **P4** `resolveParameterName(vehicle, compId, name)`: para cada alias de
  `parameterNameAliases(vehicle->firmwarePlugin()->paramNameRemapMajorVersionMap(), vehicle->firmwareMajorVersion(), name)`
  (o próprio nome primeiro), o primeiro com `parameterExists(compId, "noremap." + alias)`; nenhum → `QString()`.
  Versão maior desconhecida (`Vehicle::versionNotSetValue`) → testar só o próprio nome. O fato do alvo é
  `getParameter(compId, "noremap." + alias)`.
- **P5** `parameterNameAliases(map, major, name)`: fecho transitivo sobre as tabelas `map[major][minor]` (chave = nome
  novo, valor = nome antigo). Começa com `{name}`; repete passadas até nenhuma acrescentar nome. Em cada passada percorre
  os `minor` em ordem crescente e, dentro de cada tabela, os pares em ordem de chave (ordem do `QMap`); se um nome do
  par está na lista e o outro não, acrescenta o outro no fim. `major` ausente → `{name}`.
- **P6** `unitsMismatchReason(source, target)`: textos iguais → `QString()`; senão
  `tr("Different units: %1 here, %2 on the edited vehicle").arg(texto(target), texto(source))`, onde texto vazio vira
  `tr("none")`.
- **P7** `vehicleLabel` = `tr("Vehicle %1 · %2").arg(id).arg(vehicle->firmwareLabel())`. `valueText` =
  `fact->cookedValueString()` + (`" " + fact->cookedUnits()` quando não vazio); vazio sem fato.
- **P8** `applyRawValue(rawValue)`, para cada alvo `selected && applicable`:
  `fact->metaData()->convertAndValidateRaw(rawValue, false, typed, error)`; falhou → `Failed`, `reason = error`. Se
  `fact->rawValue() == typed` → `Succeeded` sem enviar. Senão `Sending`: conectar `_paramSetSuccess` e
  `_paramSetFailure` do `ParameterManager` do alvo (filtrando `componentId == fact->componentId()` e
  `paramName == fact->name()`), conectar `MultiVehicleManager::vehicleRemoved` (o veículo do alvo), iniciar o timer
  `kApplyTimeoutMs` e chamar `fact->setRawValue(typed)`. Desfechos: sucesso → `Succeeded`; `_paramSetFailure` →
  `Failed` com `tr("The vehicle did not confirm the value")`; tempo → `Failed` com `tr("No answer from the vehicle")`;
  veículo removido → `Failed` com `tr("Vehicle disconnected")`. Todo desfecho desfaz as conexões e o timer do alvo.
- **P9** Quando nenhum alvo fica `Sending` e ao menos um alvo foi processado nesta chamada: `finished(succeeded, failed)`
  e `QGC::showAppMessage(texto)`, com `texto = tr("%1 set on %2 of %3 vehicles.").arg(nome editado).arg(succeeded).arg(succeeded + failed)`
  e, para cada falha, `"\n" + tr("Vehicle %1: %2").arg(vehicleId).arg(reason)`. `busy` = existe alvo `Sending`
  (`busyChanged` quando muda). Nenhum alvo selecionado e aplicável → não faz nada, nem mensagem.
- **P10** `selectAllApplicable()`: `selected = applicable` em todos.

Restart All (B5):

- **R1** `restartAll()` com `restarting` verdadeiro → `qCDebug(FleetRestartControllerLog) << "restart already running";`
  e retorna. Senão `_restarting = true`, `restartingChanged()`, `restartStarted()`.
- **R2** Guardar em `_reconnectConfigs` o `linkConfiguration()` de cada link de `LinkManager::instance()->links()` que
  não seja nulo nem dinâmico (`isDynamic()`).
- **R3** `LinkManager::instance()->setConnectionsSuspended(tr("Restarting"))` e `LinkManager::instance()->disconnectAll()`.
- **R4** `_waitClock.start()` e `_pollTimer` a cada `kPollIntervalMs` até
  `MultiVehicleManager::instance()->vehicles()->count() == 0` ou `kVehicleRemovalTimeoutMs`. No tempo esgotado:
  `qCWarning(FleetRestartControllerLog) << "vehicles still connected after" << kVehicleRemovalTimeoutMs << "ms";` e
  segue.
- **R5** `MultiVehicleManager::instance()->clearVehicleAudioMutes()` e `fleetMessages()->reset()`.
- **R6** `setConnectionsAllowed()`; para cada configuração guardada sem link (`!config->link()`),
  `LinkManager::instance()->createConnectedLink(config)`; contar os `true`. Esvaziar `_reconnectConfigs`.
- **R7** `_restarting = false`, `restartingChanged()`, `restartFinished(n)` e
  `QGC::showAppMessage(tr("Restart complete: %1 links reconnected.").arg(n))`.
- **R8** Nunca bloquear o loop de eventos (nada de `processEvents` nem laço de espera).

### QML — painel de frota (`FlyViewFleetPanel.qml`; C1 implementa, D1 testa)

Propriedades novas da raiz: `readonly property real contentScale: 1.5` e
`readonly property real baseFontPointSize: ScreenTools.defaultFontPointSize`. Privadas:
`_fontPointSize: baseFontPointSize * contentScale` e `_smallFontPointSize: ScreenTools.smallFontPointSize * contentScale`.

Escala: `width: ScreenTools.defaultFontPixelWidth * 36 * contentScale`; `_margin`, `_dotSize`, `_fieldWidth` e a altura
máxima da lista (`ScreenTools.defaultFontPixelHeight * 12`) multiplicados por `contentScale`; todo `QGCLabel` do painel
com `font.pointSize: root._fontPointSize` (os que hoje usam `smallFontPointSize` passam a `root._smallFontPointSize`);
todo `QGCButton` com `pointSize: root._fontPointSize` e `heightFactor: 0.3 * root.contentScale`; os dois
`FactTextField` com `font.pointSize: root._fontPointSize`; ícones do cabeçalho com
`ScreenTools.defaultFontPixelHeight * contentScale` de lado.

`objectName`s (os atuais continuam):

| objectName | Onde | O que é |
| --- | --- | --- |
| `fleetArmedCountLabel` | cabeçalho, depois de "Fleet (N)" | `qsTr("%1 armed").arg(n)`, visível com n > 0 |
| `fleetMuteAllButton` | cabeçalho, antes do botão de mensagens | `QGCColoredImage` + `QGCMouseArea`; `property bool allMuted`; ícone `"/InstrumentValueIcons/volume-off.svg"` se `allMuted`, senão `"/InstrumentValueIcons/volume-up.svg"`; clique → `QGroundControl.multiVehicleManager.setAllVehiclesAudioMuted(!allMuted)` |
| `fleetMessagesButton` | cabeçalho, antes de `fleetPanelToggle` | `QGCColoredImage` `"/InstrumentValueIcons/chat-bubble-dots.svg"` + `QGCMouseArea`; clique → `mainWindow.showFleetMessages(-1)` |
| `fleetMixedFirmwareLabel` | logo abaixo do cabeçalho | `qsTr("Mixed firmware: check each vehicle before changing parameters")`, cor `qgcPal.warningText`, `wrapMode: Text.WordWrap`; visível com painel expandido e mais de um `firmwareLabel` distinto entre os veículos |
| `fleetArmableDot_<id>` | linha do veículo, logo depois de `fleetLinkDot_<id>` | `Rectangle` redondo do mesmo tamanho; `property string armableStatus` (regra abaixo); dica ao passar o mouse |
| `fleetMuteButton_<id>` | linha do veículo, logo depois do rótulo "Vehicle N" | `QGCColoredImage` + `QGCMouseArea` (acima da área de clique da linha); `property bool muted: vehicle.audioMuted`; mesmos ícones do mudo geral; cor `qgcPal.colorOrange` quando mudo, `qgcPal.textSecondary` senão; clique → `vehicle.audioMuted = !vehicle.audioMuted` |
| `fleetFirmwareText_<id>` | mesma linha de `fleetLinkText_<id>`, à direita (as duas num `RowLayout`) | texto `vehicle.firmwareLabel`, fonte pequena, `qgcPal.textSecondary` |
| `fleetForceArmRow` / `fleetForceArmAllButton` | nova linha logo acima da linha TAKEOFF ALL/REBOOT ALL, visível com o painel expandido | `qsTr("FORCE ARM ALL")`, `backgroundColor: qgcPal.colorRed`, `textColor: qgcPal.mapWidgetBorderLight`, `Layout.fillWidth`; clique → aviso de 2 etapas → `fleetController.forceArmAll()` |

Regra da bolinha de prontidão (função do painel):

```js
function _armableStatus(vehicle) {
    if (!vehicle) {
        return "unknown"
    }
    if (vehicle.armed) {
        return "armed"
    }
    const readiness = vehicle.readiness
    if (!readiness) {
        return "unknown"
    }
    if (readiness.canArm) {
        return "ready"
    }
    if (readiness.status === VehicleReadiness.Status.Unknown || readiness.status === VehicleReadiness.Status.Syncing) {
        return "unknown"
    }
    return "notReady"
}
```

Cor: `armed`/`ready` → `qgcPal.colorGreen`; `notReady` → `qgcPal.colorRed`; `unknown` → `qgcPal.colorGrey`. Dica
(`HoverHandler` + `ToolTip`): `armed` → `qsTr("Armed")`; `ready` → `qsTr("Ready to arm")`; `notReady` →
`qsTr("Not ready to arm")` e, se `vehicle.prearmError !== ""`, `+ ": " + vehicle.prearmError`; `unknown` →
`qsTr("Arming readiness unknown")`.

Aviso do FORCE ARM ALL (`%1` calculado no clique; `disarmed` = veículos desarmados; `notReady` = desarmados com
`_armableStatus === "notReady"`):

| Etapa | `title` | `message` | `confirmText` | `accentColor` |
| --- | --- | --- | --- | --- |
| 1 | `qsTr("FORCE ARM ALL VEHICLES")` | `qsTr("%1 disarmed vehicles will be armed WITHOUT their pre-arm safety checks. Their motors may start.").arg(disarmed)` e, se `notReady > 0`, uma 2ª linha `qsTr("%1 of them report NOT READY to arm.").arg(notReady)` | `qsTr("FORCE ARM")` | `qgcPal.colorRed` |
| 2 | `qsTr("CONFIRM FORCE ARM")` | `qsTr("Second confirmation: force arm %1 vehicles now?").arg(disarmed)` | `qsTr("YES, FORCE ARM NOW")` | `qgcPal.colorRed` |

Status por veículo do ForceArm (`fleetCommandStatus_<id>`): `Pending` → `qsTr("Force arm: sent")`; `Succeeded` →
`qsTr("Force arm: armed")`; `Failed` → `qsTr("Force arm: failed")`; `Skipped` → `qsTr("Force arm: skipped (armed)")`;
`Cancelled` → `qsTr("Force arm: stopped")`. `_commandName()` devolve `qsTr("Force arm")` para `ForceArm` (resumo
`fleetSummary`).

Restart All: `Connections { target: FleetRestartController; function onRestartStarted() { ... } }` chama
`fleetController.cancel()` e, se houver, `root.confirmOverlay.cancel()`.

### QML — janela de mensagens (C2 implementa, D2 testa)

- Arquivo `src/FlyView/FleetMessagesWindow.qml`, raiz `Window` com `objectName: "fleetMessagesWindow"`, `visible:
  false`, `title: qsTr("Vehicle Messages - %1").arg(QGroundControl.appName)`, `color: qgcPal.window`, largura inicial
  `ScreenTools.defaultFontPixelWidth * 90`, altura `ScreenTools.defaultFontPixelHeight * 30`, mínimos de metade disso.
- `property var hostWindow` (a janela principal; usada para centralizar). `function showForVehicle(vehicleId)`:
  `vehicleId >= 0` → `_messages.showOnlyVehicle(vehicleId)`; restaura a geometria (regra abaixo); `show()`, `raise()`,
  `requestActivate()`.
- `readonly property var _messages: QGroundControl.multiVehicleManager.fleetMessages`.
- Linha de filtros (`fleetMessagesFilterRow`): `QGCLabel` `qsTr("Show:")`; `Repeater` sobre
  `QGroundControl.multiVehicleManager.vehicles` com um `QGCCheckBox` `fleetMessagesFilter_<id>` por veículo, texto
  `qsTr("Vehicle %1").arg(id)`, `checked: _messages.hiddenVehicleIds.indexOf(id) < 0`,
  `onClicked: _messages.setVehicleShown(id, checked)`; `QGCButton` `fleetMessagesShowAllButton` `qsTr("Show all")` →
  `showAllVehicles()`; espaço; `QGCButton` `fleetMessagesClearAllButton` `qsTr("Clear all vehicles")` → `clearAll()`.
- Lista `ListView` `fleetMessagesList` (`model: _messages`, `clip: true`, rolagem). Delegate: `RowLayout` com `time`
  (`qgcPal.textSecondary`), `qsTr("V%1").arg(vehicleId)` em negrito e `text` com `textFormat: Text.StyledText`,
  `wrapMode: Text.WordWrap`, `Layout.fillWidth`. Cor do texto pela `severity`: ≤ 3 (ERROR ou pior) →
  `qgcPal.errorText`; 4 e 5 (WARNING, NOTICE) → `qgcPal.warningText`; senão `qgcPal.textPrimary`.
  `onLinkActivated: (link) => { if (!link.startsWith("param://")) Qt.openUrlExternally(link) }`.
- `QGCLabel` `fleetMessagesEmptyLabel` `qsTr("No messages")`, visível com `_messages.count === 0`.
- Geometria: chave global `FleetMessagesWindowGeometry`, texto `"x,y,width,height"` (inteiros). Salvar em `onClosing`
  e quando `visible` vira `false`. Restaurar:

  ```js
  function _restoreGeometry() {
      const parts = QGroundControl.loadGlobalSetting(_geometryKey, "").split(",").map(Number)
      const valid = parts.length === 4 && parts.every(value => !isNaN(value))
      const onScreen = valid && Qt.application.screens.some(screen =>
          parts[0] >= screen.virtualX && parts[0] < screen.virtualX + screen.width &&
          parts[1] >= screen.virtualY && parts[1] < screen.virtualY + screen.height)
      if (onScreen) {
          x = parts[0]
          y = parts[1]
          width = Math.max(parts[2], minimumWidth)
          height = Math.max(parts[3], minimumHeight)
      } else if (hostWindow) {
          x = hostWindow.x + (hostWindow.width - width) / 2
          y = hostWindow.y + (hostWindow.height - height) / 2
      }
  }
  ```

- Instância única em `MainWindow.qml`: `FleetMessagesWindow { id: fleetMessagesWindow; hostWindow: mainWindow }` e
  `function showFleetMessages(vehicleId) { fleetMessagesWindow.showForVehicle(vehicleId) }`, ao lado das outras
  funções `show...` da janela principal.
- Aba Vehicle Messages (`MainStatusIndicator.qml`): a `RowLayout` dos botões fica sempre visível; "Mark as Read"
  (`vehicleMessagesMarkReadButton`) e "Clear" (`vehicleMessagesClearButton`) ganham `!vehicleMessageList.noMessages &&`
  na visibilidade (assim continuam aparecendo exatamente quando aparecem hoje). Botões novos, `small: true`:
  `vehicleMessagesAllVehiclesButton` `qsTr("All vehicles…")` → `mainWindow.closeIndicatorDrawer();
  mainWindow.showFleetMessages(-1)`; `vehicleMessagesClearAllVehiclesButton` `qsTr("Clear all vehicles")`, visível com
  `QGroundControl.multiVehicleManager.vehicles.count > 1` → `QGroundControl.multiVehicleManager.fleetMessages.clearAll();
  mainWindow.closeIndicatorDrawer()`.

### QML — Restart All (C3 implementa, D2 testa)

`SelectViewDropdown.qml`, novo `SubMenuButton` logo depois de `closeButton`: `objectName: "toolbar_restartAll"`, texto
`qsTr("Restart All")`, `imageResource: "/InstrumentValueIcons/reload.svg"`, `enabled: !FleetRestartController.restarting`.
Clique: `mainWindow.closeIndicatorDrawer()` e
`QGroundControl.showMessageDialog(mainWindow, qsTr("Restart All"), mensagem, Dialog.Cancel | Dialog.Ok, function() { FleetRestartController.restartAll() })`.
`mensagem` = `qsTr("Disconnect every vehicle and link, clear the vehicle messages and speech mutes, then reconnect the links that were connected. Settings and plans are kept.")`;
com veículos conectados, `+ "\n\n" + qsTr("%1 vehicles are connected.").arg(n)`; com armados,
`+ "\n" + qsTr("WARNING: %1 of them are ARMED and lose this ground station until the links come back, which can trigger their GCS failsafe.").arg(armados)`.
Importar `QtQuick.Dialogs` se o arquivo ainda não importar.

### QML — parâmetros (C4 implementa, D2 testa)

- `ParameterEditor.qml`: raiz com `objectName: "parameterEditor"` e `readonly property int vehicleId: controller.vehicle
  ? controller.vehicle.id : -1`. Instância `FleetParameterController { id: fleetParameterController }`.
- Cabeçalho, antes do campo de busca: `QGCLabel` `qsTr("Vehicle")` e `QGCComboBox` `parameterEditor_vehicleCombo`,
  visíveis com `QGroundControl.multiVehicleManager.vehicles.count > 1`; modelo = lista JS
  `qsTr("Vehicle %1 · %2").arg(v.id).arg(v.firmwareLabel)` na ordem de `vehicles`, refeita quando `vehicles.count` muda;
  `currentIndex` = índice do veículo de `controller.vehicle`; `onActivated: (index) =>
  QGroundControl.multiVehicleManager.activeVehicle = QGroundControl.multiVehicleManager.vehicles.get(index)`.
- `function _openEditor(paramFact)`: `_editorDialogFact = paramFact`,
  `fleetParameterController.prepare(controller.vehicle, paramFact)`, `editorDialogFactory.open()`. O clique na linha da
  tabela passa a chamar `_openEditor(fact)`. `function editParameter(paramName)`: `const paramFact =
  controller.getParameterFact(-1, paramName, false)`; nulo → `return false`; senão `_openEditor(paramFact)` e `return
  true`.
- `editorDialogComponent` passa `fleetParameterController: fleetParameterController` ao `ParameterEditorDialog`.
- `ParameterEditorDialog.qml`: `property var fleetParameterController: null`;
  `readonly property bool _showFleet: fleetParameterController !== null && _editingParameter && !_readOnlyDisplay &&
  fleetParameterController.targets.count > 0`; `valueField` com `objectName: "parameterEditor_valueField"`.
  Seção `ColumnLayout` `parameterEditor_fleetSection` (visível com `_showFleet`), logo antes do aviso "Warning:
  Modifying values while vehicle is in flight…": `QGCLabel` em negrito `qsTr("Also apply to other vehicles")`;
  `QGCButton` `small` `parameterEditor_fleetSelectAll` `qsTr("Select all")` → `selectAllApplicable()`; `Repeater` sobre
  `fleetParameterController.targets`, cada item um `RowLayout` com `QGCCheckBox` `parameterEditor_fleetTarget_<vehicleId>`
  (texto `object.vehicleLabel`, `enabled: object.applicable`, `checked: object.selected`,
  `onClicked: object.selected = checked`) e `QGCLabel` `parameterEditor_fleetTargetInfo_<vehicleId>`: aplicável →
  `qsTr("now %1").arg(object.valueText)`, ou `qsTr("now %1 (as %2)").arg(object.valueText).arg(object.parameterName)`
  quando o nome difere de `fact.name`; não aplicável → `object.reason` em `qgcPal.warningText`.
- `onAccepted`: guardar se o valor do fato foi aceito (os três ramos atuais; o ramo do texto só quando `errorString ===
  ""`) e, nesse caso, com `_showFleet`, chamar `fleetParameterController.applyRawValue(fact.rawValue)` depois de
  atualizar o fato. Com erro de validação, nada vai para os outros veículos.
- `VehicleConfigView.qml`: `property bool _parametersPanelPending: false`. Em `onParameterReadyVehicleAvailableChanged`:
  se `!parametersReady && _selectedSpecial === "parameters"` → `_parametersPanelPending = true` e segue para o
  `_showSummaryPanel()` de hoje; se `parametersReady && _parametersPanelPending` → `_parametersPanelPending = false`,
  `showParametersPanel()` e `return` (sem cair no `_showSummaryPanel()`). `showPanel`, `showSummaryPanel` (a pública) e
  `_navigateToComponent` zeram `_parametersPanelPending`.

---

## Onda 0 — coordenador

### Task 0: Branch e worktrees

- [ ] **Step 1: Conferir o plano no master** — `git -C C:\gits\qgroundcontrol log -1 --format=%s master` deve ser
  `docs: add the BeSwarm fleet multi-vehicle plan`. Se não for, parar e perguntar ao usuário.
- [ ] **Step 2: Conferir estado** — bloco ESTADO; `git status --short` vazio nos três lugares e checkout principal em
  `master`. Worktree com alterações: parar e perguntar (não descartar nada).
- [ ] **Step 3: Branch de integração** — `git -C C:\gits\qgroundcontrol switch -c feat/fleet-multivehicle`.
- [ ] **Step 4 (depois da Task 1): worktrees dos agentes** —
  `git -C C:\gits\qgroundcontrol\.claude\worktrees\fleet-core switch -c feat/fleet-multivehicle-core feat/fleet-multivehicle`
  e
  `git -C C:\gits\qgroundcontrol\.claude\worktrees\fleet-extras switch -c feat/fleet-multivehicle-uitests feat/fleet-multivehicle`.
  Disparar B, C e D (seção Briefs) no mesmo turno, em background.

### Task 1: Contrato — APIs públicas, stubs e classes novas

**Files:**

- Modify: `src/Vehicle/Vehicle.h`, `src/Vehicle/Vehicle.cc`, `src/Vehicle/MultiVehicleManager.h`,
  `src/Vehicle/MultiVehicleManager.cc`, `src/Vehicle/FleetCommandController.h`, `src/Vehicle/FleetCommandController.cc`,
  `src/Vehicle/CMakeLists.txt`, `src/QmlControls/CMakeLists.txt`
- Create: `src/Vehicle/FleetMessageModel.h`, `src/Vehicle/FleetMessageModel.cc`, `src/Vehicle/FleetRestartController.h`,
  `src/Vehicle/FleetRestartController.cc`, `src/QmlControls/FleetParameterController.h`,
  `src/QmlControls/FleetParameterController.cc`

**Interfaces:**

- Produces: tudo da seção "Contrato — C++". Em QML: `vehicle.audioMuted`, `vehicle.firmwareLabel`,
  `QGroundControl.multiVehicleManager.{fleetMessages, vehicleAudioMuted(), setVehicleAudioMuted(),
  setAllVehiclesAudioMuted()}`, `FleetCommandController.Command.ForceArm`, `forceArmAll()`, `FleetMessageModel`,
  `FleetParameterController`, `FleetParameterTarget.ApplyState`, singleton `FleetRestartController`.

- [ ] **Step 1: Vehicle** — aplicar "Contrato — `Vehicle`" (header e os três corpos).
- [ ] **Step 2: MultiVehicleManager** — aplicar "Contrato — `MultiVehicleManager`" (criação de `_fleetMessages` no
  construtor + stubs).
- [ ] **Step 3: FleetCommandController** — aplicar "Contrato — `FleetCommandController`" (sem mexer na seção `private:`).
- [ ] **Step 4: Classes novas** — criar os seis arquivos com os headers do Contrato e os `.cc` de stub descritos lá.
- [ ] **Step 5: CMake** — em `src/Vehicle/CMakeLists.txt`, `FleetMessageModel.cc`/`.h` e `FleetRestartController.cc`/`.h`
  logo depois de `FleetCommandController.h`; em `src/QmlControls/CMakeLists.txt`, `FleetParameterController.cc`/`.h` na
  lista do `target_sources`, em ordem alfabética.
- [ ] **Step 6: Build** — PS-ENV + `cmake --build C:\gits\qgroundcontrol\build\Windows` (background). Esperado: código
  0.
- [ ] **Step 7: Lint** — LINT-ENV + prek nos 14 arquivos da task. Esperado: `Passed`/`Skipped`.
- [ ] **Step 8: Commit** — `git add` dos 14 arquivos; mensagem `feat(fleet): add the multi-vehicle fleet interfaces`.
- [ ] **Step 9:** executar Task 0, Step 4.

---

## Onda 1 — três agentes em paralelo

### Task B1 (agente B): fala por veículo

**Files:**

- Modify: `src/Vehicle/Vehicle.cc` (`_say`, construtor), `src/Vehicle/VehicleLinkManager.cc`,
  `src/Vehicle/MultiVehicleManager.cc`, `test/Vehicle/CMakeLists.txt`
- Create: `test/Vehicle/FleetTestBase.h`, `test/Vehicle/FleetTestBase.cc`, `test/Vehicle/VehicleAudioMuteTest.h`,
  `test/Vehicle/VehicleAudioMuteTest.cc`

**Interfaces:**

- Consumes: Contrato (`Vehicle`, `MultiVehicleManager`).
- Produces: regras A1–A5; base de teste `FleetTestBase`, usada por B2–B5:

  ```cpp
  /// UnitTest base for the fleet tests: connects MockLink vehicles and disconnects all of them in cleanup()
  class FleetTestBase : public UnitTest
  {
      Q_OBJECT

  protected slots:
      void init() override;
      void cleanup() override;

  protected:
      /// PX4 → startPX4MockLink; ArduPilot + MAV_TYPE_QUADROTOR → startAPMArduCopterMockLink;
      /// ArduPilot + MAV_TYPE_FIXED_WING → startAPMArduPlaneMockLink; anything else → nullptr
      Vehicle* _connectVehicle(MAV_AUTOPILOT autopilot, bool arm = false, MAV_TYPE vehicleType = MAV_TYPE_QUADROTOR);
      MockLink* _link(const Vehicle* vehicle) const;
      void _setCommLost(const Vehicle* vehicle, bool lost);
      void _disconnectLinks();
  };
  ```

  `_connectVehicle`, `_setCommLost` e `_disconnectLinks` copiam o que `FleetCommandControllerTest` faz hoje
  (`_connectVehicle`, `_setCommLost`, `_disconnectLinks`, inclusive o `expectAppMessage("Connected to Vehicle [0-9]+")`
  para o 2º veículo em diante e a lista de `SharedLinkInterfacePtr`). `init()`: `UnitTest::init()`, o
  `ignoreLogMessage` do `GIMBAL_MANAGER_INFORMATION` que `FleetCommandControllerTest::init()` usa,
  `MultiVehicleManager::instance()->init()`, `clearVehicleAudioMutes()` e `fleetMessages()->reset()`. `cleanup()`:
  `dumpFailureContextIfTestFailed(...)`, `_disconnectLinks()`, `clearVehicleAudioMutes()`, `fleetMessages()->reset()`,
  `UnitTest::cleanup()`. `FleetCommandControllerTest` **não** é refeito sobre essa base.

- [ ] **Step 1: Escrever os testes** (`VehicleAudioMuteTest : public FleetTestBase`)

  ```cpp
  void _testMuteIsPerVehicle();
  //   PX4 v1 e PX4 v2; QSignalSpy spy(v1, &Vehicle::audioMutedChanged)
  //   v1->setAudioMuted(true): v1->audioMuted(); !v2->audioMuted(); spy.count() == 1
  //   MultiVehicleManager::instance()->vehicleAudioMuted(v1->id())
  //   v1->setAudioMuted(true) de novo: spy.count() continua 1
  void _testMutedVehicleIsSilent();
  //   PX4 v1 (mudo) e PX4 v2; n1 = v1->spokenTextsForTest().size()
  //   v1->setFlightMode(v1->rtlFlightMode()); v2->setFlightMode(v2->rtlFlightMode())
  //   QTRY algum texto de v2->spokenTextsForTest() contém "flight mode" (TestTimeout::longMs())
  //   QTRY v1->flightMode() == v1->rtlFlightMode(); v1->spokenTextsForTest().size() == n1
  void _testMutedVehicleLinkLossIsSilent();
  //   PX4 v1 (mudo) e PX4 v2; _setCommLost(v1, true); _setCommLost(v2, true)
  //   QTRY v1->vehicleLinkManager()->communicationLost() && v2->vehicleLinkManager()->communicationLost() (longMs)
  //   algum texto de v2 contém "communication lost"; nenhum texto de v1 contém "communication lost"
  void _testMuteAllAndClear();
  //   PX4 v1 e v2; setAllVehiclesAudioMuted(true) → os dois mudos; setAllVehiclesAudioMuted(false) → nenhum
  //   v1->setAudioMuted(true); QSignalSpy spy(v1, ...); clearVehicleAudioMutes() → !v1->audioMuted(),
  //   spy.count() == 1 com argumento false
  void _testMuteKeptForIdAndNotForNewVehicles();   // Review Focus 5
  //   sem veículo: setVehicleAudioMuted(250, true) → vehicleAudioMuted(250) (o mudo é por id, com ou sem veículo)
  //   PX4 v1; setAllVehiclesAudioMuted(true); PX4 v2 conectado depois → !v2->audioMuted()
  ```

  Registrar: `UT_REGISTER_TEST(VehicleAudioMuteTest, TestLabel::Integration, TestLabel::Vehicle)` no `.cc`; em
  `test/Vehicle/CMakeLists.txt`, os quatro arquivos novos no `target_sources` (ordem alfabética) e
  `add_qgc_test(VehicleAudioMuteTest LABELS Integration Vehicle)` junto dos outros `add_qgc_test`.

- [ ] **Step 2: Build e ver falhar** — PS-ENV +
  `cmake --build C:\gits\qgroundcontrol\.claude\worktrees\fleet-core\build\Windows-debug --parallel 8` (background);
  depois bloco de execução com `$b` = esse build + `ctest --test-dir $b -C Debug -R VehicleAudioMuteTest --output-on-failure`.
  Esperado: compila; falham os testes de mudo (stubs).
- [ ] **Step 3: Implementar A1–A5** — `MultiVehicleManager.cc` (conjunto e sinal), `Vehicle.cc` (`_say`, conexão do
  construtor), `VehicleLinkManager.cc` (as 5 chamadas).
- [ ] **Step 4: Ver passar** — mesmo comando. Esperado: PASS. Regressão:
  `ctest --test-dir $b -C Debug -R "VehicleLinkManagerTest|MultiVehicleManagerTest" --output-on-failure` → PASS.
- [ ] **Step 5: Lint e commit** — LINT-ENV + prek nos arquivos da task; `git add` dos arquivos da task; mensagem
  `feat(fleet): mute the speech of chosen vehicles`.

### Task B2 (agente B): mensagens de todos os veículos

**Files:**

- Modify: `src/Vehicle/FleetMessageModel.cc` (e privados do `.h`, se precisar), `src/Vehicle/Vehicle.cc` (dois
  `emit statusTextLogged`), `test/Vehicle/CMakeLists.txt`
- Create: `test/Vehicle/FleetMessageModelTest.h`, `test/Vehicle/FleetMessageModelTest.cc`

**Interfaces:**

- Consumes: `FleetTestBase`; `MockLink::sendStatusTextMessage(uint8_t severity, const QString& text)`;
  `Vehicle::formattedMessages()`.
- Produces: regras M1–M7.

Em todo teste: conectar os veículos, depois `model->reset()` (as contagens valem a partir daí);
`model = MultiVehicleManager::instance()->fleetMessages()`. Ler linhas com
`model->data(model->index(row, 0), FleetMessageModel::TextRole)` etc.

- [ ] **Step 1: Escrever os testes** (`FleetMessageModelTest : public FleetTestBase`)

  ```cpp
  void _testCollectsNewestFirst();
  //   PX4 v1 e v2; _link(v1)->sendStatusTextMessage(MAV_SEVERITY_WARNING, "fleet one"); QTRY count == 1
  //   _link(v2)->sendStatusTextMessage(MAV_SEVERITY_ERROR, "fleet two"); QTRY count == 2
  //   linha 0: vehicleId == v2->id(), severity == MAV_SEVERITY_ERROR, text == "fleet two"; linha 1: v1, "fleet one"
  //   time da linha 0 casa com QRegularExpression("^\\d{2}:\\d{2}:\\d{2}$")
  void _testFilterByVehicle();
  //   as 2 mensagens acima; setVehicleShown(v1->id(), false): count 1, linha 0 é de v2,
  //   hiddenVehicleIds() == QList<int>{int(v1->id())}; QSignalSpy de hiddenVehicleIdsChanged recebeu 1
  //   showOnlyVehicle(v1->id()): count 1, linha 0 é de v1; showAllVehicles(): count 2, hiddenVehicleIds() vazio
  void _testClearAllClearsVehicles();
  //   as 2 mensagens; QVERIFY(!v1->formattedMessages().isEmpty()); clearAll(): count 0;
  //   v1->formattedMessages() e v2->formattedMessages() vazios
  void _testResetKeepsVehicleLists();
  //   1 mensagem de v1; setVehicleShown(v2->id(), false); reset(): count 0, hiddenVehicleIds() vazio,
  //   v1->formattedMessages() não vazio
  void _testHtmlIsEscaped();   // Review Focus 4
  //   _link(v1)->sendStatusTextMessage(MAV_SEVERITY_WARNING, "<b>x</b> & y"); QTRY count == 1
  //   text da linha 0 == "&lt;b&gt;x&lt;/b&gt; &amp; y"
  void _testKeepsMessagesOfRemovedVehicle();
  //   PX4 v1 e v2; 1 mensagem de v1; _link(v1)->disconnect(); QTRY vehicles()->count() == 1; count continua 1
  void _testCapsAtMaxMessages();
  //   sem veículos: appendForTest(7, MAV_SEVERITY_INFO, "m1") ... "m2001" (2001 chamadas, em ordem)
  //   count == kMaxMessages; text da linha 0 == "m2001"; text da última linha == "m2"
  ```

  Registrar como em B1 (`add_qgc_test(FleetMessageModelTest LABELS Integration Vehicle)`).

- [ ] **Step 2: Build e ver falhar** — comandos do B1, Step 2, com `-R FleetMessageModelTest`. Esperado: falham.
- [ ] **Step 3: Implementar M1–M7** — os dois `emit` em `Vehicle.cc` e o modelo inteiro.
- [ ] **Step 4: Ver passar** — Esperado: PASS. Regressão: `-R "FleetMessageModelTest|VehicleAudioMuteTest|StatusText"`
  → PASS.
- [ ] **Step 5: Lint e commit** — mensagem `feat(fleet): collect the messages of every vehicle in one list`.

### Task B3 (agente B): FORCE ARM ALL e número mágico por firmware

**Files:**

- Modify: `src/FirmwarePlugin/FirmwarePlugin.h`, `src/FirmwarePlugin/APM/APMFirmwarePlugin.h`, `src/Vehicle/Vehicle.cc`
  (`forceArm`, `firmwareLabel`, construtor), `src/Vehicle/FleetCommandController.h` (privado) e `.cc`,
  `src/Comms/MockLink/MockLink.h` e `.cc`, `test/Vehicle/FleetCommandControllerTest.h` e `.cc`

**Interfaces:**

- Consumes: Contrato; `Vehicle::forceArm()`, `Vehicle::armedChanged`.
- Produces: regras F1–F7; `virtual float FirmwarePlugin::forceArmMagicValue() const` (público, perto dos outros
  virtuais de comando); `QList<float> MockLink::lastReceivedMavCommandParams(MAV_CMD command) const` (os 7 parâmetros do
  último `COMMAND_LONG` ou `COMMAND_INT` com esse comando; no `COMMAND_INT`, `x` e `y` convertidos para `float`; lista
  vazia se não chegou nenhum). Gravar em `_updateIncomingMessageCounts` nos dois ramos e limpar em
  `clearReceivedMavCommandCounts()`.

Nos testes com link mudo, o force arm não é respondido: chamar `_ignoreUnansweredCommandNoise()` e também
`ignoreLogMessage("Vehicle.MavCommandQueue", QtWarningMsg, QRegularExpression("Giving up sending command after max retries: MAV_CMD_COMPONENT_ARM_DISARM"))`
e `ignoreLogMessage("API.QGCApplication.AppMessage", QtDebugMsg, QRegularExpression("Vehicle did not respond to command"))`.
Se aparecer outra mensagem não prevista, tratar com o texto exato e anotar no relatório.

- [ ] **Step 1: Escrever os testes** (em `FleetCommandControllerTest`, com os helpers dele)

  ```cpp
  void _testForceArmUsesFirmwareMagic_data();
  //   colunas MAV_AUTOPILOT autopilot, float magic; linhas "PX4" (MAV_AUTOPILOT_PX4, 21196.0f) e
  //   "ArduCopter" (MAV_AUTOPILOT_ARDUPILOTMEGA, 2989.0f)
  void _testForceArmUsesFirmwareMagic();
  //   QSKIP na linha ArduCopter se !apmFirmwareSupported(); veículo desarmado; link->clearReceivedMavCommandCounts()
  //   QCOMPARE(vehicle->firmwarePlugin()->forceArmMagicValue(), magic); vehicle->forceArm(); QTRY vehicle->armed()
  //   p = link->lastReceivedMavCommandParams(MAV_CMD_COMPONENT_ARM_DISARM); p.size() == 7; p[0] == 1.0f; p[1] == magic
  void _testForceArmAll();
  //   PX4 armado + PX4 desarmado; clearReceivedMavCommandCounts() nos dois; QSignalSpy finished; forceArmAll()
  //   activeCommand == ForceArm; armado: Skipped, attempt 0
  //   desarmado: QTRY Succeeded (kForceArmTimeoutMs + TestTimeout::shortMs()), armed()
  //   COMPONENT_ARM_DISARM: 1 no link do desarmado, 0 no do armado; !busy(); finished 1x com Command::ForceArm
  void _testForceArmFailsWhenNotArmed();
  //   PX4 desarmado; ruídos acima; expectLogMessage("Vehicle.FleetCommandController", QtWarningMsg,
  //   QRegularExpression("vehicle: <id> command: .*ForceArm failed: not armed after 5000 ms"))
  //   _setCommLost(link, true); forceArmAll(); QTRY Failed (kForceArmTimeoutMs + shortMs); verifyExpectedLogMessage()
  //   !vehicle->armed()
  void _testLandReachesVehicleBeingForceArmed();   // F5
  //   _setAttempts(3); PX4 desarmado; ruídos acima; _setCommLost(link, true); forceArmAll(); _state == Pending
  //   landAll(); _state == Pending (não Skipped); _setCommLost(link, false)
  //   QTRY Land Succeeded (4 * _intervalMs() + TestTimeout::longMs()); flightMode() == landFlightMode()
  void _testFirmwareLabel();
  //   ArduCopter desarmado (QSKIP se !apmFirmwareSupported()): firmwareLabel() == firmwareTypeString() + " 4.7.0"
  //   PX4: firmwareLabel() == firmwareTypeString() + " 1.17.0"
  ```

  Declarar os 6 em `private slots:` do `.h`, depois de `_testRebootFailsWithoutAck`.

- [ ] **Step 2: Build e ver falhar** — `-R FleetCommandControllerTest`. Esperado: compila; os novos falham.
- [ ] **Step 3: Implementar F1–F7** — plugin (F6), `MockLink`, `Vehicle.cc` (F6, F7) e o controlador (F1–F5; pode
  renomear o membro privado `takeoffConnections` para `connections`, já que passa a servir ao ForceArm também).
- [ ] **Step 4: Ver passar** — Esperado: todos PASS (os antigos inclusive). Regressão:
  `-R "FirmwarePluginTest|VehicleReadiness|MultiVehicleManagerTest"` → PASS.
- [ ] **Step 5: Lint e commit** — mensagem
  `feat(fleet): force arm every disarmed vehicle with the firmware's own magic value`.

### Task B4 (agente B): parâmetro em vários veículos

**Files:**

- Modify: `src/QmlControls/FleetParameterController.h` (privado) e `.cc`, `test/Vehicle/CMakeLists.txt`
- Create: `test/Vehicle/FleetParameterControllerTest.h`, `test/Vehicle/FleetParameterControllerTest.cc`

**Interfaces:**

- Consumes: `FleetTestBase`; `ParameterManager::{parameterExists, getParameter, parametersReady, _paramSetSuccess,
  _paramSetFailure}`; `FactMetaData::convertAndValidateRaw`; `Vehicle::{firmwareType, vehicleClass, firmwareLabel,
  firmwareMajorVersion, firmwarePlugin, defaultComponentId}`.
- Produces: regras P1–P10.

Parâmetros do ArduCopter do MockLink (4.7.0, arquivo `Copter.OfflineEditing.params`): `WP_SPD` (float, 10.0),
`PSC_NE_VEL_P` (antes `PSC_VELXY_P`), `WP_ACC` (antes `WPNAV_ACCEL`). Ler valores com
`vehicle->parameterManager()->getParameter(ParameterManager::defaultComponentId, "WP_SPD")->rawValue().toDouble()`.
Testes com ArduPilot: `QSKIP` se `!apmFirmwareSupported()`. Mensagens do app:
`expectAppMessage(QRegularExpression(...))` antes e `verifyExpectedLogMessage()` depois. Nos comentários abaixo,
`aliases(...)` = `FleetParameterController::parameterNameAliases(...)`, `resolve(...)` =
`FleetParameterController::resolveParameterName(...)` e "fato WP_SPD de a" =
`a->parameterManager()->getParameter(ParameterManager::defaultComponentId, "WP_SPD")`.

- [ ] **Step 1: Escrever os testes** (`FleetParameterControllerTest : public FleetTestBase`)

  ```cpp
  void _testParameterNameAliases();
  //   FirmwarePlugin::remapParamNameMajorVersionMap_t map; map[4][5]["NEW_A"] = "OLD_A";
  //   map[4][7]["NEWER_A"] = "NEW_A"; map[4][7]["X_NEW"] = "X_OLD"
  //   aliases(map, 4, "OLD_A") == {"OLD_A", "NEW_A", "NEWER_A"}
  //   aliases(map, 4, "NEWER_A") == {"NEWER_A", "NEW_A", "OLD_A"}
  //   aliases(map, 4, "X_OLD") == {"X_OLD", "X_NEW"}; aliases(map, 3, "OLD_A") == {"OLD_A"};
  //   aliases(map, 4, "NONE") == {"NONE"}
  void _testUnitsMismatchReason();
  //   ("m", "m") → ""; ("cm/s/s", "m/s/s") → "Different units: m/s/s here, cm/s/s on the edited vehicle";
  //   ("", "s") → "Different units: s here, none on the edited vehicle"
  void _testResolvesRenamedParameter();
  //   ArduCopter v: resolve(v, -1, "WP_SPD") == "WP_SPD"; resolve(v, -1, "PSC_VELXY_P") == "PSC_NE_VEL_P";
  //   resolve(v, -1, "WPNAV_ACCEL") == "WP_ACC"; resolve(v, -1, "NO_SUCH_PARAM") == ""
  void _testPrepareListsOtherVehicles();
  //   ArduCopter a, ArduCopter b, PX4 c, ArduPlane d (_connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA, false, MAV_TYPE_FIXED_WING))
  //   prepare(a, fato WP_SPD de a): targets()->count() == 3, na ordem de vehicles(); nenhum selected
  //   b: applicable, parameterName "WP_SPD", reason "", valueText começa com "10"; c: reason "Different autopilot";
  //   d: reason "Different vehicle type"
  void _testApplyToSelectedOnly();
  //   ArduCopter a, b, c; prepare(a, WP_SPD de a); só b selected; QSignalSpy finished
  //   expectAppMessage("^WP_SPD set on 1 of 1 vehicles\\.$"); applyRawValue(12.5)
  //   QTRY b Succeeded; WP_SPD de b == 12.5; WP_SPD de c == 10.0; finished 1x com (1, 0); verifyExpectedLogMessage()
  void _testInvalidValueFails();
  //   a, b; prepare; b selected; expectAppMessage("^WP_SPD set on 0 of 1 vehicles\\.\\nVehicle \\d+: .+$")
  //   applyRawValue(QStringLiteral("not a number")): b Failed, reason não vazio; WP_SPD de b == 10.0
  void _testSameValueSucceedsWithoutSending();
  //   a, b; expectAppMessage("^WP_SPD set on 1 of 1 vehicles\\.$"); applyRawValue(10.0): b Succeeded na hora
  //   (sem esperar), finished (1, 0)
  void _testNoAnswerFails();
  //   a, b; _setCommLost(b, true); prepare; b selected; applyRawValue(13.5); b Sending; busy()
  //   QTRY b Failed (kApplyTimeoutMs + TestTimeout::longMs()); reason == "The vehicle did not confirm the value"
  //   ou "No answer from the vehicle"; !busy()
  void _testTargetRemovedWhileSending();   // Review Focus 1
  //   a, b; _setCommLost(b, true); prepare; b selected; applyRawValue(14.5); b Sending
  //   _link(b)->disconnect(); QTRY b Failed com reason "Vehicle disconnected"; finished (0, 1); sem crash
  ```

  Em `_testNoAnswerFails` e `_testTargetRemovedWhileSending`, ignorar as mensagens de falha de escrita do
  `ParameterManager` e o resumo do app com `ignoreLogMessage`, usando o texto exato que aparecer na 1ª execução (anotar
  no relatório). Registrar com `add_qgc_test(FleetParameterControllerTest LABELS Integration Vehicle TIMEOUT 240)`.

- [ ] **Step 2: Build e ver falhar** — `-R FleetParameterControllerTest`.
- [ ] **Step 3: Implementar P1–P10.**
- [ ] **Step 4: Ver passar** — Esperado: PASS. Regressão: `-R "ParameterEditorControllerTest|ParameterManagerTest"` →
  sem falha nova (`ParameterManagerTest` tem um caso que já falha no `master` nesta máquina; comparar).
- [ ] **Step 5: Lint e commit** — mensagem `feat(fleet): apply a parameter to several vehicles across firmware renames`.

### Task B5 (agente B): Restart All

**Files:**

- Modify: `src/Vehicle/FleetRestartController.h` (privado) e `.cc`, `test/Vehicle/CMakeLists.txt`
- Create: `test/Vehicle/FleetRestartControllerTest.h`, `test/Vehicle/FleetRestartControllerTest.cc`

**Interfaces:**

- Consumes: `LinkManager::{links, setConnectionsSuspended, setConnectionsAllowed, connectionsSuspended, disconnectAll,
  createConnectedLink, addConfiguration, removeConfiguration}`, `MultiVehicleManager::{vehicles, clearVehicleAudioMutes,
  fleetMessages}`, `FleetMessageModel::reset()`.
- Produces: regras R1–R8.

- [ ] **Step 1: Escrever os testes** (`FleetRestartControllerTest : public FleetTestBase`)

  ```cpp
  void _testRestartClearsEverything();
  //   PX4 v1 e v2 (MockLink dinâmicos); v1->setAudioMuted(true); fleetMessages()->appendForTest(v1->id(), 6, "x")
  //   FleetRestartController c; QSignalSpy started, finished
  //   expectAppMessage("^Restart complete: 0 links reconnected\\.$"); c.restartAll()
  //   c.restarting(); started.count() == 1
  //   QTRY !c.restarting() (kVehicleRemovalTimeoutMs + TestTimeout::longMs()); finished 1x com 0
  //   vehicles()->count() == 0; !vehicleAudioMuted(id de v1); fleetMessages()->count() == 0;
  //   !LinkManager::instance()->connectionsSuspended(); verifyExpectedLogMessage()
  void _testRestartReconnectsStaticLink();
  //   auto* mock = new MockConfiguration(QStringLiteral("Fleet restart test")); setFirmwareType(MAV_AUTOPILOT_PX4);
  //   setVehicleType(MAV_TYPE_QUADROTOR); SharedLinkConfigurationPtr cfg = LinkManager::instance()->addConfiguration(mock)
  //   qScopeGuard de limpeza: desconectar o link de cfg (se houver), QTest::qWaitFor 0 veículos,
  //   LinkManager::instance()->removeConfiguration(cfg.get())
  //   QVERIFY(LinkManager::instance()->createConnectedLink(cfg)); QTRY 1 veículo com initial connect completo
  //   QSignalSpy added(MultiVehicleManager::instance(), &MultiVehicleManager::vehicleAdded)
  //   expectAppMessage("^Restart complete: 1 links reconnected\\.$"); c.restartAll()
  //   QTRY finished 1x com 1; QTRY added.count() == 1; QTRY vehicles()->count() == 1; verifyExpectedLogMessage()
  void _testSecondCallIgnoredWhileRestarting();
  //   PX4 v1; expectAppMessage("^Restart complete: 0 links reconnected\\.$"); restartAll(); restartAll()
  //   started.count() == 1; QTRY finished 1x
  ```

  Registrar com `add_qgc_test(FleetRestartControllerTest LABELS Integration Vehicle TIMEOUT 240)`.

- [ ] **Step 2: Build e ver falhar** — `-R FleetRestartControllerTest`.
- [ ] **Step 3: Implementar R1–R8.**
- [ ] **Step 4: Ver passar** — Esperado: PASS. Regressão de tudo que B tocou:
  `-R "VehicleAudioMuteTest|FleetMessageModelTest|FleetCommandControllerTest|FleetParameterControllerTest|FleetRestartControllerTest|MultiVehicleManagerTest|VehicleLinkManagerTest|FirmwarePluginTest"`
  → PASS.
- [ ] **Step 5: Lint e commit** — mensagem `feat(fleet): restart every link and vehicle without closing the app`.

### Task C1 (agente C): painel de frota

**Files:**

- Modify: `src/FlyView/FlyViewFleetPanel.qml`

**Interfaces:**

- Consumes: Contrato (C++ e "QML — painel de frota"). As regras de C++ ainda são stubs nesta onda: validar build, lint
  e ausência de avisos de QML no log do build.

- [ ] **Step 1: Escala** — `contentScale`, `baseFontPointSize` e todos os tamanhos da seção "Escala".
- [ ] **Step 2: Cabeçalho** — `fleetArmedCountLabel`, `fleetMuteAllButton` (com `allMuted` calculado sobre todos os
  veículos), `fleetMessagesButton`, `fleetMixedFirmwareLabel`.
- [ ] **Step 3: Linha do veículo** — `fleetArmableDot_<id>` com `_armableStatus()`, cores e dica; `fleetMuteButton_<id>`;
  `fleetFirmwareText_<id>` ao lado de `fleetLinkText_<id>`. O clique no botão de mudo não pode trocar o veículo ativo.
- [ ] **Step 4: FORCE ARM ALL** — linha `fleetForceArmRow`, `_confirmForceArm()` com as 2 etapas da tabela, status por
  veículo e `_commandName()`. Atualizar o comentário `///` do topo do arquivo com o que o painel passa a ter.
- [ ] **Step 5: Restart** — `Connections` com `FleetRestartController` (cancela comando e aviso).
- [ ] **Step 6: Build** — PS-ENV + `cmake --build C:\gits\qgroundcontrol\build\Windows` (background). Esperado: código
  0, sem aviso de QML novo no log.
- [ ] **Step 7: Lint e commit** — LINT-ENV + prek no arquivo; mensagem
  `feat(flyview): scale the fleet panel and show arming readiness, speech mute, firmware and force arm`.

### Task C2 (agente C): janela de mensagens

**Files:**

- Create: `src/FlyView/FleetMessagesWindow.qml`
- Modify: `src/FlyView/CMakeLists.txt` (lista `QML_FILES`, logo depois de `FleetConfirmOverlay.qml`),
  `src/MainWindow/MainWindow.qml`, `src/Toolbar/MainStatusIndicator.qml`

**Interfaces:**

- Consumes: `FleetMessageModel` (stub), Contrato "QML — janela de mensagens".
- Produces: `mainWindow.showFleetMessages(vehicleId)` (`-1` = todos), usado por C1 e D2.

- [ ] **Step 1: Janela** — `FleetMessagesWindow.qml` conforme o Contrato (estrutura do `CODING_STYLE.md`; `QGCPalette
  { id: qgcPal }` dentro da janela; `_geometryKey: "FleetMessagesWindowGeometry"`).
- [ ] **Step 2: Instância e função** em `MainWindow.qml`.
- [ ] **Step 3: Aba Vehicle Messages** em `MainStatusIndicator.qml` (visibilidade dos botões atuais preservada).
- [ ] **Step 4: Build e lint** — como no C1, nos 4 arquivos. Esperado: código 0 e `Passed`/`Skipped`.
- [ ] **Step 5: Commit** — mensagem `feat(flyview): show the messages of every vehicle in a window of their own`.

### Task C3 (agente C): Restart All no menu principal

**Files:**

- Modify: `src/Toolbar/SelectViewDropdown.qml`

- [ ] **Step 1: Botão e confirmação** — conforme "QML — Restart All".
- [ ] **Step 2: Build e lint** — como no C1. Esperado: código 0 e `Passed`/`Skipped`.
- [ ] **Step 3: Commit** — mensagem `feat(toolbar): restart all links and vehicles from the main menu`.

### Task C4 (agente C): parâmetros por veículo e em vários veículos

**Files:**

- Modify: `src/QmlControls/ParameterEditor.qml`, `src/QmlControls/ParameterEditorDialog.qml`,
  `src/Vehicle/VehicleSetup/VehicleConfigView.qml`

**Interfaces:**

- Consumes: `FleetParameterController`/`FleetParameterTarget` (stubs), `vehicle.firmwareLabel`, Contrato "QML —
  parâmetros".
- Produces: `parameterEditor.editParameter(paramName)` e `parameterEditor.vehicleId`, usados por D2.

- [ ] **Step 1: ParameterEditor** — `objectName`, `vehicleId`, combo de veículo, `FleetParameterController`,
  `_openEditor`, `editParameter`, passagem ao diálogo.
- [ ] **Step 2: ParameterEditorDialog** — propriedade, seção "Also apply to other vehicles", `objectName` do
  `valueField`, chamada a `applyRawValue` em `onAccepted`.
- [ ] **Step 3: VehicleConfigView** — `_parametersPanelPending`.
- [ ] **Step 4: Build e lint** — como no C1, nos 3 arquivos.
- [ ] **Step 5: Commit** — mensagem `feat(params): choose the vehicle and apply a parameter to other vehicles`.

### Task D1 (agente D): testes de UI do painel

**Files:**

- Modify: `test/QmlUITests/FlyViewFleetPanelUITest.h`, `test/QmlUITests/FlyViewFleetPanelUITest.cc`,
  `test/QmlUITests/CMakeLists.txt` (só `TIMEOUT 300`, se precisar)

**Interfaces:**

- Consumes: `objectName`s, textos e propriedades da seção "QML — painel de frota"; `MockLink::setPrearmCheck(bool
  enabled, bool passed)` (ArduCopter: sem libevents, a prontidão vem do bit de pre-arm do `SYS_STATUS`).

Segundo veículo: como em `_testFleetPanelLayoutWithMultiVehiclePanel` (`expectAppMessage("Connected to Vehicle ...")`,
`MockLink::startPX4MockLink()`, `qScopeGuard` que desconecta e espera voltar a 1 veículo). Atualizar o comentário `///`
da classe.

- [ ] **Step 1: Ajustar os existentes**

  ```cpp
  // _testActionButtonsStayPutWhileRetrying: medir também fleetForceArmAllButton antes/depois
  // _testPanelListsVehiclesAndCollapses: fleetForceArmAllButton some com o painel recolhido e volta ao expandir
  ```

- [ ] **Step 2: Escrever os novos**

  ```cpp
  void _testPanelIsScaledUp();
  //   PX4; painel = findVisibleItem("flyViewFleetPanel"); contentScale == 1.5
  //   qFuzzyCompare(fleetRtlAllButton.pointSize, baseFontPointSize * 1.5)
  void _testArmableDotFollowsReadiness();
  //   ArduCopter (QSKIP sem APM); dot = fleetArmableDot_<id>
  //   setPrearmCheck(true, false): QTRY armableStatus == "notReady"
  //   setPrearmCheck(true, true): QTRY armableStatus == "ready"
  //   vehicle->setArmed(true, false): QTRY armableStatus == "armed"
  void _testMuteButtonsMuteChosenVehicles();
  //   PX4 v1 + PX4 v2; clicar fleetMuteButton_<v1>: v1->audioMuted(), !v2->audioMuted(), botão muted == true
  //   clicar fleetMuteAllButton: os dois mudos, allMuted == true; clicar de novo: nenhum mudo
  //   clicar no botão de mudo não muda activeVehicle()
  void _testFirmwareLabelsAndMixedWarning();
  //   PX4 v1: texto de fleetFirmwareText_<v1> == v1->firmwareLabel(); fleetMixedFirmwareLabel não visível
  //   + ArduCopter v2 (QSKIP sem APM): fleetMixedFirmwareLabel visível; fleetFirmwareText_<v2> == v2->firmwareLabel()
  void _testForceArmAllNeedsTwoConfirmations();
  //   ArduCopter (QSKIP sem APM); setPrearmCheck(true, false); QTRY !vehicle->readiness()->canArm()
  //   clicar fleetForceArmAllButton; título "FORCE ARM ALL VEHICLES"; fleetConfirmStep == "Step 1 of 2";
  //   mensagem contém "1 of them report NOT READY to arm."
  //   aceitar → título "CONFIRM FORCE ARM", aceitar desabilitado; QTRY aceitar habilitado (1500 + shortMs); aceitar
  //   QTRY vehicle->armed(); QTRY fleetCommandStatus_<id> == "Force arm: armed"
  ```

- [ ] **Step 3: Commit (sem build nesta onda)** — `git add` dos arquivos; mensagem
  `test(flyview): cover the scaled fleet panel, readiness dot, speech mute and force arm`.

### Task D2 (agente D): janela de mensagens, Restart All e parâmetros

**Files:**

- Create: `test/QmlUITests/FleetMultiVehicleUITest.h`, `test/QmlUITests/FleetMultiVehicleUITest.cc`
- Modify: `test/QmlUITests/CMakeLists.txt` (fontes novas junto das outras e
  `add_qgc_test(FleetMultiVehicleUITest LABELS Integration NoSanitizer TIMEOUT 300)`)

**Interfaces:**

- Consumes: Contrato das seções QML; `VehicleConfigUITestBase::{navigateToConfigureView, clickSidebarButton}`;
  `QmlUITestBase::{connectMockLinkAndWaitReady, clickToolSelectDropdownButton, waitForDialog, acceptDialog,
  findVisibleItem}`.

`FleetMultiVehicleUITest : public VehicleConfigUITestBase`, `UT_REGISTER_TEST(FleetMultiVehicleUITest,
TestLabel::Integration)`. A janela de mensagens é outra janela: achá-la em `QGuiApplication::topLevelWindows()` pelo
`objectName` `"fleetMessagesWindow"` e procurar os itens em `qobject_cast<QQuickWindow*>(w)->contentItem()`. Botões
dessa janela: `QMetaObject::invokeMethod(item, "clicked")`; checkbox: `setProperty("checked", false)` e depois
`invokeMethod(item, "clicked")`. A chave `FleetMessagesWindowGeometry` fica no mesmo grupo `QSettings` que
`FlyViewFleetPanelUITest` usa para o painel (`"QGCQml"`); salvar o valor antes e restaurar no fim de cada teste.

- [ ] **Step 1: Escrever os testes**

  ```cpp
  void _testMessagesWindowFiltersAndClears();
  //   PX4 v1 + v2; clickButton("fleetMessagesButton"); QTRY janela visível
  //   lista = fleetMessagesList; c0 = count; link1->sendStatusTextMessage(MAV_SEVERITY_WARNING, "fleet ui one");
  //   link2->sendStatusTextMessage(MAV_SEVERITY_WARNING, "fleet ui two"); QTRY count == c0 + 2
  //   desmarcar fleetMessagesFilter_<v1>: QTRY count diminui em 1 (só some a de v1)
  //   fleetMessagesShowAllButton: volta a c0 + 2
  //   fleetMessagesClearAllButton: QTRY count == 0; fleetMessagesEmptyLabel visível; v1->formattedMessages() vazio
  void _testMessagesWindowIgnoresOffscreenGeometry();   // Review Focus 3
  //   salvar "-30000,-30000,800,600" na chave; PX4 v1; clicar fleetMessagesButton
  //   QTRY janela visível; algum QScreen de QGuiApplication::screens() tem geometry().contains(window->position())
  void _testVehicleMessagesTabOpensFleetWindow();
  //   PX4 v1; clicar toolbar_mainStatusIndicator (como ToolbarIndicatorUITest); clickButton("mainStatusMessagesTab");
  //   clickButton("vehicleMessagesAllVehiclesButton"); QTRY janela visível
  void _testRestartAllFromMenu();   // Review Focus 2
  //   PX4 v1 via connectMockLinkAndWaitReady; armar (setArmed + QTRY armed); link->setCommLost(true)
  //   controlador do painel: findVisibleItem("flyViewFleetPanel")->property("controller"); rtlAll(); busy()
  //   clicar fleetLandAllButton → fleetConfirmOverlay visível
  //   expectAppMessage("^Restart complete: 0 links reconnected\\.$")
  //   clickToolSelectDropdownButton("toolbar_restartAll"); waitForDialog("Restart All"); acceptDialog()
  //   QTRY vehicles()->count() == 0; !controller->busy(); overlay currentStep == 0; verifyExpectedLogMessage()
  void _testParameterEditorSwitchesVehicle();
  //   ArduCopter a + ArduCopter b (QSKIP sem APM); navigateToConfigureView();
  //   clickSidebarButton("vehicleConfig_parametersButton"); combo parameterEditor_vehicleCombo visível, count == 2
  //   índice de b em vehicles(); QMetaObject::invokeMethod(combo, "activated", Q_ARG(int, índice))
  //   QTRY activeVehicle() == b; QTRY findVisibleItem("parameterEditor")->property("vehicleId") == b->id()
  void _testParameterAppliedToChosenVehicles();
  //   ArduCopter a (ativo) + ArduCopter b + PX4 c (QSKIP sem APM); ir a Parameters
  //   invokeMethod(parameterEditor, "editParameter", Q_RETURN_ARG(QVariant, ok), Q_ARG(QVariant, "WP_SPD")); ok
  //   parameterEditor_fleetSection visível; fleetTarget_<b> habilitado e desmarcado; fleetTarget_<c> desabilitado;
  //   fleetTargetInfo_<c> == "Different autopilot"
  //   marcar fleetTarget_<b>; parameterEditor_valueField text = "11.5"
  //   expectAppMessage("^WP_SPD set on 1 of 1 vehicles\\.$"); acceptDialog()
  //   QTRY WP_SPD de a == 11.5 e de b == 11.5; verifyExpectedLogMessage()
  ```

- [ ] **Step 2: Commit (sem build nesta onda)** — mensagem
  `test(fleet): cover the fleet messages window, restart all and multi-vehicle parameters`. D é retomado na Task 2,
  Step 4.

---

## Onda 2 — integração, testes e distribuição

### Task 2: Integração (coordenador; retoma D no Step 4)

- [ ] **Step 1: Esperar** os commits de B1–B5, C1–C4 e D1–D2 (bloco ESTADO).
- [ ] **Step 2: Histórico linear** — no checkout principal (`feat/fleet-multivehicle`, que já tem Onda 0 + C):
  `git cherry-pick $(git merge-base feat/fleet-multivehicle feat/fleet-multivehicle-core)..feat/fleet-multivehicle-core`
  e depois
  `git cherry-pick $(git merge-base feat/fleet-multivehicle feat/fleet-multivehicle-uitests)..feat/fleet-multivehicle-uitests`
  (D por último, para poder ser emendado). Esperado: sem conflitos; conflito = violação da tabela de posse: resolver e
  anotar no relatório.
- [ ] **Step 3: Build Debug integrado** —
  `git -C C:\gits\qgroundcontrol\.claude\worktrees\fleet-core checkout --detach feat/fleet-multivehicle`; PS-ENV +
  `cmake --build C:\gits\qgroundcontrol\.claude\worktrees\fleet-core\build\Windows-debug --parallel 12` (background).
- [ ] **Step 4: Testes direcionados** —
  - PS-ENV + execução +
    `ctest --test-dir $b -C Debug -R "VehicleAudioMuteTest|FleetMessageModelTest|FleetCommandControllerTest|FleetParameterControllerTest|FleetRestartControllerTest|MultiVehicleManagerTest|VehicleLinkManagerTest|VehicleReadiness|FirmwarePluginTest|ParameterEditorControllerTest" --output-on-failure`
    → PASS.
  - RUN-UITEST para `FlyViewFleetPanelUITest` e `FleetMultiVehicleUITest` → `0 failed`. Regressão, um por vez:
    `ToolbarIndicatorUITest`, `CriticalVehicleMessageUITest`, `ParameterDiffDialogUITest`, `APMVehicleConfigUITest`,
    `PX4VehicleConfigUITest`, `FlyViewGuidedUnitsUITest`, `FlyViewOccluderUITest`.
  - Falha nos testes de D: retomar D (SendMessage). D corrige **no worktree `fleet-core`** (destacado no topo da
    integração, cujo último commit é o D2; se a correção for no D1, `git commit --fixup` + `git rebase --autosquash`
    só nos commits de D), recompila, roda de novo e emenda; o coordenador traz com `git reset --keep <sha>` no checkout
    principal.
  - Teste de layout (`_testFleetPanelLayoutWithMultiVehiclePanel`, `_testFleetPanelStaysBelowCameraControls`) falhando
    por sobreposição real com o painel 1,5×: a lista de veículos encolhe primeiro (já é assim); se não bastar, trocar
    `parent.height * 0.45` por `parent.height * 0.6` no `maximumHeight` do painel em `FlyViewWidgetLayer.qml`, num
    commit `fix(flyview): give the scaled fleet panel room for its buttons`. Não afrouxar o teste.
  - Falha em teste de B ou C: correção em commit próprio (`fix(fleet): …`/`fix(flyview): …`/`fix(params): …`)
    explicando a causa.
- [ ] **Step 5: Lint** — no checkout principal, LINT-ENV +
  `$files = git diff --name-only master...HEAD; uv run --frozen --project tools --group dev prek run --files @files`.
  Esperado: `Passed`/`Skipped`. Correções num único commit `style: fix lint findings in fleet multi-vehicle files`.
- [ ] **Step 6: Suíte completa (background)** —
  `ctest --test-dir $b -C Debug -L "Unit|Integration" -LE "Flaky|Network" -E "UITest$" --output-on-failure -j 4`.
  Falhas que já existem no `master` nesta máquina (não são desta mudança): scripts `CMake.*`, GStreamer, Bluetooth,
  NTRIP, GeoTag, GPSProtocolRuntime, QGCArchive/Compression, LoggingQmlBinding, LinkManager UDP,
  ComponentInformationCache, Platform, `ParameterManagerTest` (1 caso), TopLevelViews e timeouts em JsonResourceAudit e
  MissionCommandTreeEditor. Falha fora dessa lista: rodar o mesmo teste num build do `master` para mostrar que já
  falhava, ou corrigir se for causada por esta mudança.
- [ ] **Step 7: Conferência visual com MockLink** — `$b\Debug\QGroundControl.exe --allow-multiple` (com o bloco de
  execução); Application Settings → Mock Link → 2 veículos ArduCopter e 1 PX4; verificar os itens do checklist da
  Task 4.

### Task 3: Distribuição (coordenador; Windows ∥ Linux, ambos do PowerShell)

- [ ] **Step 1 (Windows, background):**
  `powershell -ExecutionPolicy Bypass -File C:\gits\qgroundcontrol\deploy\beswarm\dist-windows.ps1`. Esperado: código 0;
  `C:\gits\qgc-dist\BeSwarmVehicleGS\` substituída; ZIP e `.sha256` novos.
- [ ] **Step 2 (Linux, background, em paralelo):**
  `powershell -ExecutionPolicy Bypass -File C:\gits\qgroundcontrol\deploy\beswarm\dist-linux.ps1 -Ref feat/fleet-multivehicle -Jobs 6`.
  Esperado: código 0; AppImage e `.sha256` novos.
- [ ] **Step 3: Conferir** — para o ZIP e a AppImage, `(Get-FileHash <arquivo>).Hash.ToLower()` igual ao 1º campo do
  `.sha256`; `Get-ChildItem C:\gits\qgc-dist` mostra os 4 artefatos BeSwarm com a data de hoje.

### Task 4: Entrega para revisão do usuário (sem push)

- [ ] **Step 1:** `git log --oneline master..feat/fleet-multivehicle` (esperado: Onda 0, B1–B5, C1–C4, D1–D2 e os
  `fix`/`style`, se houver) e `git status --short` limpo.
- [ ] **Step 2:** relatar artefatos, hashes, testes executados (e o que não foi executado) e o checklist manual:
  1. Painel de frota visivelmente maior (fontes e botões 1,5×). De cima para baixo, com o painel expandido: cabeçalho
     ("Fleet (3)", "N armed", mudo geral, mensagens, recolher), aviso "Mixed firmware…" (há PX4 e ArduPilot), lista,
     linha FORCE ARM ALL, linha TAKEOFF ALL | REBOOT ALL, linha "Send [3] times, every [2 s]", linha RTL ALL | LAND ALL.
  2. Cada linha de veículo: bolinha de link, bolinha de prontidão (verde/vermelha/cinza; dica ao passar o mouse),
     "Vehicle N", ícone de som, modo · armado; embaixo o link à esquerda e o firmware ("ArduPilot 4.7.0") à direita.
  3. Ícone de som de um veículo: só ele para de falar (trocar o modo dele e de outro para ouvir a diferença). Mudo geral
     cala todos; clicar de novo devolve a fala.
  4. FORCE ARM ALL: aviso vermelho em 2 etapas, a 2ª com "Wait" por 1,5 s; ao confirmar, os desarmados armam e a linha
     mostra "Force arm: armed"; os já armados, "skipped (armed)". Num PX4 o arm forçado funciona (antes não funcionava).
  5. Botão de mensagens do painel: abre a janela "Vehicle Messages - BeSwarm Vehicle GS"; arrastar para o outro
     monitor, fechar e abrir de novo: volta no mesmo lugar. Filtros por veículo funcionam; "Clear all vehicles" limpa a
     janela e a aba Vehicle Messages de cada veículo. Na aba Vehicle Messages, "All vehicles…" abre a mesma janela.
  6. Configure → Parameters com 2+ veículos: o combo "Vehicle" troca o veículo e a tela continua em Parameters. Editar
     `WP_SPD`: a seção "Also apply to other vehicles" lista os outros; o PX4 aparece desabilitado com "Different
     autopilot"; marcando um ArduCopter e salvando, sai a mensagem "WP_SPD set on 1 of 1 vehicles." e o valor muda nos
     dois.
  7. Menu principal (ícone do app) → "Restart All": a confirmação avisa dos armados; ao confirmar, todos os veículos
     somem, a janela de mensagens fica vazia, os mudos somem, e os links voltam (UDP automático volta sozinho; MockLink
     não volta, por ser dinâmico). Sai "Restart complete: N links reconnected."
  8. AppImage: `wsl.exe -d Ubuntu-26.04 -- /mnt/c/gits/qgc-dist/BeSwarmVehicleGS-linux-x86_64.AppImage --appimage-extract-and-run`
     abre a janela "BeSwarm Vehicle GS" com o painel novo.
- [ ] **Step 3:** perguntar se pode fazer merge de `feat/fleet-multivehicle` no `master` e `git push`. Os branches
  `feat/fleet-multivehicle-core` e `feat/fleet-multivehicle-uitests` podem ser apagados depois, só com o OK do usuário.

---

## Briefs para disparar os agentes (copiar no prompt de cada um)

Cada agente recebe: este arquivo, `AGENTS.md`, `CODING_STYLE.md` e a instrução de ler o Contrato, as Global
Constraints, "Como retomar" e **só as suas tasks**; não editar arquivo fora da sua linha na tabela de posse; commitar
no próprio branch, um commit por task com o assunto exato da tabela; não fazer push; não decidir desenho (diferença com
o código → seguir o Contrato e anotar; mudança visível → parar e perguntar); ao terminar, responder com SHA(s),
comandos de verificação executados e resultado. Não usar a opção `isolation: "worktree"` do disparo de agentes: os
worktrees já existem (Task 0).

- **B — C++:** "Execute as Tasks B1, B2, B3, B4 e B5 do plano
  `docs/superpowers/plans/2026-11-30-beswarm-frota-multiveiculo.md`, nessa ordem, no worktree
  `C:\gits\qgroundcontrol\.claude\worktrees\fleet-core` (branch `feat/fleet-multivehicle-core`), em TDD: testes
  primeiro, ver falhar, implementar, ver passar, um commit por task. Use o build Debug que já existe no worktree. Se o
  branch já tiver commits de tasks suas, continue da primeira task que falta."
- **C — QML:** "Execute as Tasks C1, C2, C3 e C4, nessa ordem, no checkout `C:\gits\qgroundcontrol` (branch
  `feat/fleet-multivehicle`). As classes C++ novas ainda são stubs: valide build, lint e ausência de avisos de QML. Se
  o branch já tiver commits de tasks suas, continue da primeira que falta."
- **D — Testes de UI:** "Execute as Tasks D1 e D2 no worktree `C:\gits\qgroundcontrol\.claude\worktrees\fleet-extras`
  (branch `feat/fleet-multivehicle-uitests`). Nesta onda só escreva e commite; você será retomado na Task 2, Step 4,
  para compilar, rodar na tela e corrigir."
