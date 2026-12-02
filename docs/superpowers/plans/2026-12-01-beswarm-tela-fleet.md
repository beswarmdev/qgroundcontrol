# BeSwarm Vehicle GS — Tela Fleet, HOLD ALL, modo para todos, alerta de proximidade, telemetria, missão da frota e resumo do voo

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Status (2026-12-01): aguardando revisão do usuário. NÃO EXECUTAR** antes de o usuário aprovar o plano. Quem
executar começa por "Como retomar" e depois pela Task 0.

**Goal:** Uma tela "Fleet" que leva a todas as funções da frota, e seis funções novas: HOLD ALL, mudar o modo de todos,
alerta de proximidade (esfera de 2 m), tabela de telemetria em voo, missão da frota com offset X/Y/Z por drone e resumo
do voo da frota.

**Architecture:**

- **Tela Fleet:** pasta nova `src/FleetView/` (módulo QML `QGroundControl.FleetView`, registrado como o
  `AnalyzeView`), aberta por `mainWindow.showFleetView(section)` com `showTool()`. Menu lateral com 12 itens; duas
  páginas próprias (Flight status, Flight summary); os outros itens abrem janelas, diálogos e telas que já existem.
- **Comandos:** `FleetCommandController` ganha `Hold`, `SetMode` e `StartMission`. Passa a ter **uma instância só**,
  criada no `MainWindow` junto com o `FleetConfirmOverlay` e o cálculo do alvo, e entregue ao painel do Fly View e à
  tela Fleet.
- **Proximidade:** `FleetProximityMonitor` (C++, singleton) calcula a distância 3D entre os drones a cada 0,5 s e
  publica pares em alerta e o drone mais perto de cada um. Faixa global no `MainWindow`, círculo no mapa do Fly View,
  aviso falado.
- **Telemetria:** QML puro, lendo os Facts de cada `Vehicle` e o `FleetProximityMonitor`. Tabela completa na página
  Flight status; tabela compacta no painel (chave Cards/Table).
- **Missão da frota:** `FleetMissionController` (C++, em `src/MissionManager/`, no molde do `FleetGeoController`)
  converte a missão do plano, desloca uma cópia por drone, verifica e envia. Painel `FleetMissionPanel.qml` no Plan,
  ao lado do "Fleet fence & rally".
- **Resumo do voo:** `FleetFlightLog` (C++, dados puros, testável) acumula o voo; `FleetFlightRecorder` (C++,
  singleton) liga os veículos a ele e salva um JSON por voo. Página Flight summary com abas Table e Timeline; aviso no
  fim do voo.
- **Paralelismo:** Onda 0 (contrato, coordenador) → Onda 1 (B: C++ e testes C++ ∥ C: QML ∥ D: testes de UI, arquivos
  disjuntos) → Onda 2 (integração) → distribuição e entrega.

**Tech Stack:** Qt 6.12.0 (`msvc2022_64` no Windows, `gcc_64` no Linux), CMake ≥ 3.28 + Ninja, C++20, QML, QtTest +
MockLink, PowerShell 5.1, WSL2 `Ubuntu-26.04` (só para o build Linux), uv 0.13.7 + prek (lint no Windows).

**Spec:** [docs/superpowers/specs/2026-12-01-beswarm-tela-fleet-design.md](../specs/2026-12-01-beswarm-tela-fleet-design.md)
(aprovado em 2026-12-01). Mockups: artifact privado `https://claude.ai/artifact/99oiHW8eMJkbgncC4wCrU2`, páginas 13 a
16. Este plano e o spec são a referência; os mockups só ilustram.

## Global Constraints

- Branch base: `master` com este plano e o spec commitados (assunto
  `docs: design and plan the Fleet view and six fleet features`). Integração: `feat/fleet-view`. Agente B:
  `feat/fleet-view-core`. Agente D: `feat/fleet-view-uitests`.
- **Sem** `git push`, PR ou merge em `master` sem autorização explícita do usuário. Commits locais nos branches dos
  agentes são permitidos, sempre com `git add <arquivos da task>` (nunca `-A`/`.`).
- Conventional Commits terminando com a linha `Co-Authored-By:` do modelo executor. **Um commit por task, com o
  assunto exato da tabela "Commits por task".**
- Identidade interna inalterada (`QGroundControl.exe`, pastas de configuração). Nome exibido: `BeSwarm Vehicle GS`.
- Frota alvo: ArduPilot ≥ 4.7. Testes novos usam o MockLink ArduCopter e fazem
  `QSKIP("ArduPilot firmware not supported")` se `!apmFirmwareSupported()`.
- **Windows primeiro:** edição, git, lint e testes no Windows. O WSL só compila e empacota o Linux, via
  `deploy\beswarm\dist-linux.ps1`.
- Estilo (`CODING_STYLE.md`): 4 espaços, LF, ≤ 120 colunas; C++ com membros `_privados`, chaves sempre, sem
  `Q_ASSERT`; QML sem tamanhos/cores fixos (`ScreenTools`, `QGCPalette`), `qsTr()` em todo texto visível,
  `Connections` com sintaxe de função; testes sem `QTest::qWait(<n>)` nem `QTest::ignoreMessage`.
- Firmware Plugin: nada de `if (px4)`/`if (apm)`. Modos vêm de `vehicle->pauseFlightMode()`,
  `vehicle->missionFlightMode()`, `vehicle->flightModes()` e do modo que o TAKEOFF ALL já usa para armar.
- Segurança: nenhum comando vai para drone fora do alvo ou que a confirmação não listou; START MISSION ALL e HOLD ALL
  sempre com confirmação; o envio da missão da frota fica bloqueado enquanto houver verificação vermelha.
- Categorias de log novas: `FleetProximityMonitorLog` (`"Vehicle.FleetProximityMonitor"`), `FleetFlightRecorderLog`
  (`"Vehicle.FleetFlightRecorder"`, usada também pelo `FleetFlightLog`), `FleetMissionControllerLog`
  (`"MissionManager.FleetMissionController"`).
- Preferências novas só em `BeSwarmFleetSettings` (grupo `QSettings` `"BeSwarmFleet"`). A chave Cards/Table do painel
  usa `QGroundControl.saveBoolGlobalSetting("FleetPanelTableLayout", …)`, como o "expandido" do painel.
- Arquivos que o programa grava: `<savePath do AppSettings>/BeSwarm/FleetFlights/` (um JSON por voo, nome
  `fleet-flight-<yyyyMMdd-HHmmss>.json`).
- Unity build: nomes locais (namespace anônimo/`static`) não podem repetir nomes de outros `.cc`.
- Traduções `.ts` não são tocadas: strings novas em inglês.
- O preset `Windows` (Release) tem `QGC_BUILD_TESTING=OFF`. Testes rodam **só** no build Debug
  `C:\gits\qgroundcontrol\.claude\worktrees\fleet-core\build\Windows-debug` (multi-config: `ctest -C Debug`).
- Depois de mudar um header, rodar o bloco **STALE-OBJ** antes de compilar: esse build tem objetos sem dependências
  registradas, que não recompilam sozinhos e fazem os testes quebrarem com 0xc0000374.
- No Windows, os testes de UI não rodam pelo `ctest`; rodam na tela com o bloco **RUN-UITEST**, que acorda a tela antes
  (a tela desta máquina dorme depois de 2 h sem uso e os testes de UI falham com ela apagada).
- Nesta máquina não há `just`. Todo lint usa o bloco **LINT-ENV**.
- Cada chamada de shell é um processo novo: repetir o bloco **PS-ENV** em toda chamada que compila ou roda teste.
  Comandos que podem passar de 2 minutos rodam em background.
- Ninguém decide desenho durante a execução. Se algo do plano não bater com o código, siga o mais próximo do Contrato
  e anote no relatório. Se a diferença muda o que o usuário vê ou o que é enviado ao veículo, pare e pergunte.

## Decisões adotadas (spec + escolhas do usuário nos mockups)

- Tela própria "Fleet" (mockup 13, opção A). Botão "Fleet" no menu principal logo depois de "Plan", sempre visível;
  "Restart All", "Fleet Logs" e "Operator Log" saem do menu principal e vão para a tela Fleet.
- Alerta de proximidade: esfera de raio ajustável, **2 m** por padrão; alerta quando a distância 3D entre os centros
  < raio; sai quando > raio + 0,5 m; só se pelo menos um dos dois está `underway()`.
- Painel do Fly View: opção B (HOLD ALL, "Mode for ALL", chave Cards/Table).
- Missão da frota: opção A (painel no Plan), offsets X (leste), Y (norte), Z (cima), modos Step e Per vehicle.
- Resumo do voo: as duas opções, em abas "Table" e "Timeline".
- Diferenças em relação aos mockups, já no spec: sem teto da cerca (só "Highest: N m"); "Ended" mostra o modo, não o
  texto do failsafe. **Diferença deste plano:** o quadro "Zoom at waypoint" do mockup vira uma linha por drone, na cor
  do drone, com o trajeto deslocado direto no mapa do Plan (aproximando o mapa, as linhas se separam).

## Review Focus

- Drone que cai de link no meio de um comando de frota (Hold, SetMode, StartMission): Hold e SetMode ficam "May not
  arrive (comm lost)"/"Failed"; StartMission fica Skipped "comm lost"; nunca travar o `busy`.
  Teste: `FleetCommandControllerTest::_testHoldLostVehicle` (Task B1).
- Dois drones parados lado a lado no chão, a 1 m: o alerta **não** pode tocar. Teste:
  `FleetProximityMonitorTest::_testNeedsOneFlying` (Task B2).
- Plano com item de ROI, home e itens sem coordenada (ex. `DO_CHANGE_SPEED`): só os itens de posição se movem. Teste:
  `FleetMissionControllerTest::_testHomeRoiAndCommandsStay` (Task B3).
- Programa fechado no meio de um voo da frota: o JSON é gravado com `"incomplete": true`. Teste:
  `FleetFlightLogTest::_testIncompleteOnShutdown` (Task B4).
- Abrir a tela Fleet com 0 ou 1 veículo: as páginas mostram estado vazio, sem erro de QML. Teste:
  `FleetViewUITest::_testEmptyFleet` (Task D1).

---

## Organização: ondas, agentes e posse de arquivos

```text
Onda 0 (coordenador, ~1 h): Task 0 → Task 1 ─► Onda 1: B1→B2→B3→B4 ∥ C1→C2→C3→C4→C5 ∥ D1→D2→D3 ─► Onda 2: Task 2
Fim: Task 3 (distribuição, Win ∥ Linux) → Task 4 (entrega)
```

| Agente | Onde trabalha | Branch | Build | Tasks |
| --- | --- | --- | --- | --- |
| Coordenador | `C:\gits\qgroundcontrol` | `feat/fleet-view` | `build\Windows` (Release, incremental) | 0, 1, 2, 3, 4 |
| B — C++ | worktree `C:\gits\qgroundcontrol\.claude\worktrees\fleet-core` | `feat/fleet-view-core` | `build\Windows-debug` do worktree (já existe, com testes) | B1–B4 |
| C — QML | `C:\gits\qgroundcontrol` (o coordenador fica ocioso na Onda 1) | `feat/fleet-view` | `build\Windows` | C1–C5 |
| D — Testes de UI | worktree `C:\gits\qgroundcontrol\.claude\worktrees\fleet-extras` | `feat/fleet-view-uitests` | nenhum na Onda 1 (executa na Onda 2) | D1–D3 |

Posse de arquivos (ninguém edita arquivo de outro dono):

| Dono | Arquivos |
| --- | --- |
| Onda 0 | partes públicas de `src/Vehicle/FleetCommandController.h` e `src/Vehicle/BeSwarmFleetSettings.h` (com stubs nos `.cc`); novos `src/Vehicle/FleetProximityMonitor.h`/`.cc`, `src/Vehicle/FleetFlightLog.h`/`.cc`, `src/Vehicle/FleetFlightRecorder.h`/`.cc`, `src/MissionManager/FleetMissionController.h`/`.cc` (stubs); listas de fontes de `src/Vehicle/CMakeLists.txt` e `src/MissionManager/CMakeLists.txt`; novos `src/FleetView/CMakeLists.txt` e `src/FleetView/FleetView.qml` (esqueleto); `src/CMakeLists.txt` (só o `add_subdirectory(FleetView)` e o link do módulo, como o AnalyzeView) |
| B | depois da Onda 0, os `.cc` (e a parte `private:` dos `.h`) da linha acima, `src/Vehicle/BeSwarmFleetSettings.cc`, `src/Vehicle/FleetCommandController.cc`; testes `test/Vehicle/FleetCommandControllerTest.h`/`.cc`, `test/Vehicle/BeSwarmFleetSettingsTest.h`/`.cc`, novos `test/Vehicle/FleetProximityMonitorTest.h`/`.cc`, `test/Vehicle/FleetFlightLogTest.h`/`.cc`, `test/MissionManager/FleetMissionControllerTest.h`/`.cc`, e os `CMakeLists.txt` de `test/Vehicle` e `test/MissionManager` |
| C | `src/FleetView/*.qml` (menos o esqueleto da Onda 0, que C passa a possuir depois da Task 1) e a lista `QML_FILES` de `src/FleetView/CMakeLists.txt`; `src/MainWindow/MainWindow.qml`; `src/Toolbar/SelectViewDropdown.qml`; `src/FlyView/FlyViewFleetPanel.qml`, `src/FlyView/FlyViewWidgetLayer.qml`, `src/FlyView/FleetConfirmOverlay.qml`, novos `src/FlyView/FleetProximityBanner.qml`, `src/FlyView/FleetFlightEndedNotice.qml`, `src/FlyView/FleetTelemetryTable.qml`, `src/FlyView/FlyViewGeoMap.qml` (só o item de proximidade), `src/FlyView/CMakeLists.txt` (só `QML_FILES`); `src/AppSettings/FleetSettingsPage.qml`; `src/PlanView/PlanView.qml`, novos `src/PlanView/FleetMissionPanel.qml`, `src/PlanView/FleetMissionProfileChart.qml`, `src/PlanView/CMakeLists.txt` (só `QML_FILES`) |
| D | `test/QmlUITests/FlyViewFleetPanelUITest.h`/`.cc`, `test/QmlUITests/FleetToolsUITest.h`/`.cc`, novos `test/QmlUITests/FleetViewUITest.h`/`.cc` e `test/QmlUITests/FleetMissionUITest.h`/`.cc`, `test/QmlUITests/CMakeLists.txt` |
| Onda 2 | só correções em commits `fix(...)`/`style: ...` |

Tempo estimado: Onda 0 ≈ 1 h; Onda 1 ≈ 9 h (B domina); Onda 2 ≈ 3 h; distribuição ≈ 1 h.

### Commits por task

| Task | Branch onde nasce | Assunto exato do commit |
| --- | --- | --- |
| (antes da Task 0) | `master` | `docs: design and plan the Fleet view and six fleet features` |
| 1 | `feat/fleet-view` | `feat(fleet): add the Fleet view interfaces` |
| B1 | `feat/fleet-view-core` | `feat(fleet): hold, change the mode of and start the mission of every vehicle` |
| B2 | `feat/fleet-view-core` | `feat(fleet): warn when two vehicles get too close` |
| B3 | `feat/fleet-view-core` | `feat(fleet): send one mission to the fleet with an offset per vehicle` |
| B4 | `feat/fleet-view-core` | `feat(fleet): record a summary of every fleet flight` |
| C1 | `feat/fleet-view` | `feat(fleet): add the Fleet view and move the fleet tools into it` |
| C2 | `feat/fleet-view` | `feat(flyview): add hold, mode for all, start mission and a table layout to the fleet panel` |
| C3 | `feat/fleet-view` | `feat(flyview): show the proximity alert and its settings` |
| C4 | `feat/fleet-view` | `feat(plan): send the fleet mission from Plan` |
| C5 | `feat/fleet-view` | `feat(fleet): show the flight status and the fleet flight summary` |
| D1 | `feat/fleet-view-uitests` | `test(fleet): cover the Fleet view, its pages and the proximity banner` |
| D2 | `feat/fleet-view-uitests` | `test(flyview): cover the new fleet panel commands and layout` |
| D3 | `feat/fleet-view-uitests` | `test(plan): cover the fleet mission panel` |
| 2 | `feat/fleet-view` | os de B e D por cherry-pick (mesmo assunto), mais `fix(...)` e `style: fix lint findings in Fleet view files` se precisar |

## Como retomar (interrupção ou troca de modelo)

1. Ler este arquivo, o spec, `AGENTS.md` e `CODING_STYLE.md`.
2. Rodar o bloco **ESTADO**. Uma task está feita quando o assunto dela aparece no branch indicado; depois da Task 2,
   tudo aparece em `feat/fleet-view`.
3. Alterações não commitadas: ver `git status --short`. Se os arquivos são da próxima task não feita do dono daquele
   lugar, continuar essa task a partir do passo de build/teste. Se não der para saber de qual task são, **parar e
   perguntar ao usuário**. Nunca `git checkout -- <arquivo>`, `git reset --hard`, `git clean` ou `git stash drop`.
4. Build interrompido: rodar o mesmo comando de novo (é incremental).
5. Despachar só os agentes que ainda têm task, com os Briefs do fim deste arquivo. A Onda 2 só começa quando B4, C5 e
   D3 estiverem commitados.

### Bloco ESTADO (PowerShell)

```powershell
$r = 'C:\gits\qgroundcontrol'
"master: " + (git -C $r log -1 --format='%h %s' master)
foreach ($b in 'feat/fleet-view', 'feat/fleet-view-core', 'feat/fleet-view-uitests') {
    "== $b"
    git -C $r log --format='%h %s' "master..$b"
}
foreach ($w in $r, "$r\.claude\worktrees\fleet-core", "$r\.claude\worktrees\fleet-extras") {
    "== $w"
    git -C $w status --short --branch
}
```

### Bloco PS-ENV (Windows, toda chamada que compila ou roda teste)

```powershell
$vs = 'C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools'
Import-Module "$vs\Common7\Tools\Microsoft.VisualStudio.DevShell.dll"
Enter-VsDevShell -VsInstallPath $vs -DevCmdArguments '-arch=x64 -host_arch=x64' -SkipAutomaticLocation | Out-Null
$env:QT_ROOT_DIR      = 'C:\Qt\6.12.0\msvc2022_64'
$env:CPM_SOURCE_CACHE = 'C:\gits\qgroundcontrol\.cache\CPM'
$env:QGC_PYTHON_ENV   = 'C:\gits\qgroundcontrol\tools\.venv'
```

Para **executar** binários de um build `$b`, no mesmo processo:

```powershell
$gst = (Select-String -Path "$b\CMakeCache.txt" -Pattern '^QGC_GST_RESOLVED_ROOT:INTERNAL=(.*)$').Matches[0].Groups[1].Value -replace '/', '\'
$env:Path = "$env:QT_ROOT_DIR\bin;$gst\bin;$env:Path"
```

Testes C++ (`$b = 'C:\gits\qgroundcontrol\.claude\worktrees\fleet-core\build\Windows-debug'`):
`ctest --test-dir $b -C Debug -R <Nome> --output-on-failure`. Para ver qual caso falhou:
`Start-Process -Wait -PassThru -NoNewWindow -FilePath "$b\Debug\QGroundControl.exe" -ArgumentList '--unittest:<Nome>','--unittest-output',"$env:TEMP\<Nome>.xml"`
e ler `testcase/failure/@message` em `$env:TEMP\<Nome>-<Nome>.xml` (JUnit). Código de saída −N = N falhas.

### Bloco STALE-OBJ (Windows, depois de mudar qualquer header, antes do build Debug)

```powershell
$b = 'C:\gits\qgroundcontrol\.claude\worktrees\fleet-core\build\Windows-debug'
$ninja = (Get-Command ninja -ErrorAction SilentlyContinue).Source
if (-not $ninja) { $ninja = (Get-ChildItem "$env:LOCALAPPDATA\Microsoft\WinGet\Packages" -Recurse -Filter ninja.exe | Select-Object -First 1).FullName }
Push-Location $b
$zero = & $ninja -t deps | Select-String -Pattern '^(.+\.obj): #deps 0,' | ForEach-Object { $_.Matches[0].Groups[1].Value } |
    Where-Object { $_ -match '^(test/|CMakeFiles/QGroundControl\.dir/|src/)' }
foreach ($o in $zero) { $p = $o -replace '/', '\'; if (Test-Path $p) { Remove-Item $p -Force } }
Pop-Location
"objetos removidos: $($zero.Count)"
```

### Bloco RUN-UITEST (Windows, teste de UI na tela)

PS-ENV + execução com `$b = 'C:\gits\qgroundcontrol\.claude\worktrees\fleet-core\build\Windows-debug'`, e no mesmo
processo (trocar `<Nome>`):

```powershell
Add-Type -TypeDefinition @'
using System; using System.Runtime.InteropServices;
public static class QgcAwake {
    [StructLayout(LayoutKind.Sequential)] struct MI { public int dx, dy; public uint data, flags, time; public IntPtr extra; }
    [StructLayout(LayoutKind.Sequential)] struct IN { public uint type; public MI mi; }
    [DllImport("user32.dll")] static extern uint SendInput(uint n, IN[] i, int size);
    [DllImport("kernel32.dll")] static extern uint SetThreadExecutionState(uint f);
    public static void On() {
        SetThreadExecutionState(0x80000003);
        var i = new IN { type = 0, mi = new MI { flags = 1 } };
        SendInput(1, new[] { i }, Marshal.SizeOf(typeof(IN)));
    }
}
'@
[QgcAwake]::On()
$env:QSG_RHI_PREFER_SOFTWARE_RENDERER = '1'
$p = Start-Process -Wait -PassThru -NoNewWindow -FilePath "$b\Debug\QGroundControl.exe" -ArgumentList '--unittest:<Nome>','--onscreen','--allow-multiple','--unittest-output',"$env:TEMP\<Nome>.xml"
"exit=$($p.ExitCode)"
```

Esperado: `exit=0`; falhas em `$env:TEMP\<Nome>-<Nome>.xml`. O movimento de mouse de distância zero acorda a tela sem
mexer no cursor. Não mexer no mouse/teclado durante a execução. "Timeout waiting for initial connect" em vários testes
de uma vez = tela apagada: rodar de novo.

### Bloco LINT-ENV (Windows, toda chamada de lint)

```powershell
$env:Path = "C:\Program Files\Git\bin;$env:APPDATA\Python\Python312\Scripts;C:\Qt\6.12.0\msvc2022_64\bin;$env:Path"
$env:UV_PROJECT_ENVIRONMENT = 'C:\gits\qgroundcontrol\tools\.venv'
$env:QT_ROOT_DIR = 'C:\Qt\6.12.0\msvc2022_64'
$env:PRE_COMMIT_FROM_REF = 'master'
```

Conferir: `(Get-Command bash).Source` = `C:\Program Files\Git\bin\bash.exe`. Comando, na raiz do checkout/worktree:
`uv run --frozen --project tools --group dev prek run --files <arquivos>`.

---

## Contrato (criado na Onda 0, usado por todos)

Só as partes públicas. Os corpos são das tasks B. Os stubs da Onda 0 compilam e devolvem vazio/falso.

### C++ — `BeSwarmFleetSettings` (acréscimos em `src/Vehicle/BeSwarmFleetSettings.h`)

```cpp
    Q_PROPERTY(bool proximityAlertEnabled READ proximityAlertEnabled WRITE setProximityAlertEnabled NOTIFY proximityChanged)
    Q_PROPERTY(double proximityRadiusM READ proximityRadiusM WRITE setProximityRadiusM NOTIFY proximityChanged)
    /// "step" or "perVehicle"
    Q_PROPERTY(QString missionOffsetMode READ missionOffsetMode WRITE setMissionOffsetMode NOTIFY missionOffsetsChanged)
    Q_PROPERTY(double missionStepX READ missionStepX WRITE setMissionStepX NOTIFY missionOffsetsChanged)
    Q_PROPERTY(double missionStepY READ missionStepY WRITE setMissionStepY NOTIFY missionOffsetsChanged)
    Q_PROPERTY(double missionStepZ READ missionStepZ WRITE setMissionStepZ NOTIFY missionOffsetsChanged)

    /// [x, y, z] in metres for this MAV_SYSID in "perVehicle" mode; [0, 0, 0] when never set
    Q_INVOKABLE QVariantList missionOffset(int sysId) const;
    Q_INVOKABLE void setMissionOffset(int sysId, double x, double y, double z);

    static constexpr double kDefaultProximityRadiusM = 2.0;
    static constexpr double kMinProximityRadiusM = 0.5;
    static constexpr double kMaxProximityRadiusM = 100.0;
    static constexpr double kDefaultMissionStepZ = 5.0;
    static constexpr double kMaxMissionOffsetM = 1000.0;   ///< each axis is clamped to ±this
```

Padrões: `proximityAlertEnabled = true`, `proximityRadiusM = 2.0` (valores fora de 0,5–100 são limitados),
`missionOffsetMode = "step"`, passo (0, 0, 5). Chaves `QSettings`: `proximityAlertEnabled`, `proximityRadiusM`,
`missionOffsetMode`, `missionStepX/Y/Z`, `missionOffsets/<sysid>` (string `"x,y,z"`).

### C++ — `FleetCommandController` (acréscimos na parte pública)

```cpp
    enum class Command { None, RTL, Land, Takeoff, Reboot, ForceArm, Hold, SetMode, StartMission };
    enum class TakeoffStep { None, Mode, Arm, Climb, Start };   ///< Start: MAV_CMD_MISSION_START sent, waiting for the mission mode

    Q_INVOKABLE void holdAll();
    Q_INVOKABLE void setModeAll(const QString& mode);
    /// Acts only on these ids: the rows the confirmation showed as starting
    Q_INVOKABLE void startMissionAll(const QVariantList& vehicleIds);
    /// Armed or arming for a takeoff or a mission start, not yet underway: HOLD ALL stops it too
    Q_INVOKABLE bool isTakingOff(int vehicleId) const;
    /// Flight modes every connected target vehicle has, in the order of the vehicle with the lowest id
    Q_INVOKABLE QStringList commonFlightModes() const;

    static constexpr int kStartMissionStepTimeoutMs = 5000;
```

### C++ — `FleetProximityMonitor` (novo, `src/Vehicle/FleetProximityMonitor.h`)

```cpp
Q_DECLARE_LOGGING_CATEGORY(FleetProximityMonitorLog)

/// Distance between every pair of vehicles; raises the proximity alert (BeSwarmFleetSettings.proximity*)
class FleetProximityMonitor : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    /// [{ vehicleA, vehicleB, distance }] in alert, closest first (vehicleA < vehicleB)
    Q_PROPERTY(QVariantList alertPairs READ alertPairs NOTIFY alertPairsChanged)
    /// "<id>": { vehicleId: closest other id, distance: metres, inAlert: bool }, only for vehicles with a position
    Q_PROPERTY(QVariantMap nearest READ nearest NOTIFY nearestChanged)

public:
    struct Sample
    {
        int vehicleId = 0;
        QGeoCoordinate coordinate;   ///< horizontal position
        double altitudeAmsl = qQNaN();
        bool underway = false;
        bool commLost = false;
    };

    static FleetProximityMonitor* instance();
    static FleetProximityMonitor* create(QQmlEngine*, QJSEngine*);

    QVariantList alertPairs() const;
    QVariantMap nearest() const;

    static double distance3D(const QGeoCoordinate& a, double amslA, const QGeoCoordinate& b, double amslB);
    /// The core of evaluate(): public so that tests can feed it positions
    void evaluateSamples(const QList<Sample>& samples, qint64 nowMs);
    /// Replaces the speech output in tests
    void setSpeakerForTest(std::function<void(const QString&)> speaker);

    static constexpr int kIntervalMs = 500;
    static constexpr double kHysteresisM = 0.5;
    static constexpr int kSpeakIntervalMs = 5000;

signals:
    void alertPairsChanged();
    void nearestChanged();
    void pairEntered(int vehicleA, int vehicleB, double distance);
    void pairLeft(int vehicleA, int vehicleB, double closestDistance);

private:
    void _evaluate();   ///< timer: builds the samples from MultiVehicleManager and calls evaluateSamples
};
```

### C++ — `FleetMissionController` e `FleetMissionResult` (novos, `src/MissionManager/FleetMissionController.h`)

```cpp
Q_DECLARE_LOGGING_CATEGORY(FleetMissionControllerLog)

class FleetMissionResult : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("")
    Q_PROPERTY(int vehicleId READ vehicleId CONSTANT)
    Q_PROPERTY(State state READ state NOTIFY changed)
    Q_PROPERTY(int itemCount READ itemCount NOTIFY changed)
    Q_PROPERTY(QVariantList offset READ offset CONSTANT)   ///< [x, y, z]
    Q_PROPERTY(QString detail READ detail NOTIFY changed)
public:
    enum class State { Waiting, Sending, Done, Failed, Skipped };
    Q_ENUM(State)
    // getters…
signals:
    void changed();
};

/// Sends the mission of a plan to every target vehicle, each copy moved by the vehicle's X/Y/Z offset
class FleetMissionController : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(PlanMasterController* plan READ plan WRITE setPlan NOTIFY planChanged)
    /// Same meaning as FleetCommandController.targetVehicleIds: empty = every connected vehicle
    Q_PROPERTY(QVariantList targetVehicleIds READ targetVehicleIds WRITE setTargetVehicleIds NOTIFY rowsChanged)
    Q_PROPERTY(bool restrictToTargets READ restrictToTargets WRITE setRestrictToTargets NOTIFY rowsChanged)
    /// [{ vehicleId, x, y, z, minAlt, maxAlt, now, nowItems, lost, flying }]; now = "none" | "replaces" | "lost" | "flying"
    Q_PROPERTY(QVariantList rows READ rows NOTIFY rowsChanged)
    /// [{ level: "block" | "warn" | "info" | "ok", text }]
    Q_PROPERTY(QVariantList checks READ checks NOTIFY rowsChanged)
    Q_PROPERTY(bool canSend READ canSend NOTIFY rowsChanged)
    Q_PROPERTY(int sendCount READ sendCount NOTIFY rowsChanged)   ///< target vehicles with a link
    /// [{ vehicleId, points: [[metres along the path, altitude], …] }] for the profile chart
    Q_PROPERTY(QVariantList profile READ profile NOTIFY rowsChanged)
    /// [{ vehicleId, path: [QGeoCoordinate, …] }] the moved path of each vehicle, for the Plan map
    Q_PROPERTY(QVariantList movedPaths READ movedPaths NOTIFY rowsChanged)
    Q_PROPERTY(QmlObjectListModel* results READ results CONSTANT)   ///< FleetMissionResult
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)

public:
    Q_INVOKABLE void sendToFleet();
    Q_INVOKABLE void retry(int vehicleId);

    /// Offsets of the target vehicles, sorted by id, from BeSwarmFleetSettings (step or per vehicle)
    static QMap<int, QVector3D> offsetsFor(const QList<int>& sortedIds);
    /// Copies the items, moving the position items by east/north metres and adding up to their altitude
    static QList<MissionItem*> movedItems(const QList<MissionItem*>& items, const QVector3D& offset, QObject* parent);
    /// Closest distance between two 3D polylines (local metres)
    static double minPathDistance(const QList<QVector3D>& a, const QList<QVector3D>& b);

signals:
    void planChanged();
    void rowsChanged();
    void busyChanged();
    void finished(int done, int total);
};
```

### C++ — `FleetFlightLog` (novo, `src/Vehicle/FleetFlightLog.h`; dados puros)

```cpp
/// What happened in one fleet flight; fed by FleetFlightRecorder, read back from JSON for the summary
class FleetFlightLog
{
public:
    struct VehicleSample
    {
        QGeoCoordinate coordinate;
        double altitudeRelative = qQNaN();
        double distanceToHome = qQNaN();
        double batteryPct = qQNaN();
        double voltage = qQNaN();
        int missionIndex = -1;
        int missionCount = 0;
        double linkLossPct = 0;
    };
    enum class Level { Info, Warning, Error };

    void vehicleArmed(int vehicleId, qint64 ms);
    void vehicleDisarmed(int vehicleId, qint64 ms, bool landed);
    void vehicleSample(int vehicleId, qint64 ms, const VehicleSample& sample);
    void vehicleMode(int vehicleId, qint64 ms, const QString& mode);
    void vehicleCommLost(int vehicleId, qint64 ms);
    void vehicleCommRegained(int vehicleId, qint64 ms);
    void vehicleWarning(int vehicleId, qint64 ms, int severity, const QString& text);   ///< severity <= 4
    void proximity(int vehicleA, int vehicleB, qint64 ms, double distance);
    void operatorCommand(qint64 ms, const QString& action, const QString& result);

    bool active() const;    ///< some vehicle with a link is armed
    QJsonObject toJson(bool incomplete) const;
    static QString csv(const QJsonObject& flight);
};
```

Formato do JSON (as chaves são o contrato entre B e C):

```json
{ "start": "2026-12-01T14:31:02", "end": "2026-12-01T14:52:10", "durationSec": 1268, "incomplete": false,
  "totals": { "flew": 4, "landed": 3, "lost": 1, "proximityAlerts": 3, "operatorCommands": 4,
              "closest": { "vehicleA": 1, "vehicleB": 2, "distance": 1.6, "time": "14:39:12" } },
  "vehicles": [ { "vehicleId": 1, "flightTimeSec": 1122, "maxAltM": 30.4, "maxHomeDistM": 412, "distanceM": 2900,
                  "batteryStartPct": 96, "batteryEndPct": 31, "minVoltage": 14.9, "waypointsReached": 9,
                  "waypointsTotal": 9, "ended": "RTL, landed", "closestM": 1.6, "closestId": 2, "warnings": 2,
                  "linkLossPct": 0, "lost": false, "lostAt": "",
                  "modes": [ { "mode": "Auto", "start": 30, "end": 492 } ] } ],
  "events": [ { "time": "14:39:12", "sec": 490, "vehicleId": 1, "otherId": 2, "kind": "proximity",
                "text": "Proximity alert: 1.6 m (limit 2 m)", "level": "error" } ] }
```

`start`/`end` dos modos e `sec` dos eventos em segundos desde o início do voo. `kind`: `armed`, `tookOff`, `landed`,
`disarmed`, `commLost`, `commRegained`, `proximity`, `warning`, `operator`. `vehicleId` 0 = operador. Valores
desconhecidos = `null`.

### C++ — `FleetFlightRecorder` (novo, `src/Vehicle/FleetFlightRecorder.h`)

```cpp
Q_DECLARE_LOGGING_CATEGORY(FleetFlightRecorderLog)

class FleetFlightRecorder : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(bool flightActive READ flightActive NOTIFY flightActiveChanged)
    Q_PROPERTY(QStringList savedFlights READ savedFlights NOTIFY savedFlightsChanged)   ///< file names, newest first
public:
    static FleetFlightRecorder* instance();
    static FleetFlightRecorder* create(QQmlEngine*, QJSEngine*);

    Q_INVOKABLE QVariantMap loadFlight(const QString& fileName) const;   ///< the JSON above; {} when unreadable
    Q_INVOKABLE bool exportCsv(const QString& fileName, const QString& path) const;
    QString folder() const;   ///< <savePath>/BeSwarm/FleetFlights
    void saveIncompleteFlight();   ///< called on application shutdown

    static constexpr int kSampleIntervalMs = 1000;

signals:
    void flightActiveChanged();
    void savedFlightsChanged();
    void flightEnded(const QString& fileName, const QVariantMap& totals);
};
```

### QML — `MainWindow.qml` (C1 implementa; todos usam)

- `function showFleetView(section = "flightStatus")`: `showTool(qsTr("Fleet"), "qrc:/qml/QGroundControl/FleetView/FleetView.qml", "/qmlimages/Fleet.svg")`
  e depois `toolDrawerLoader.item.showSection(section)`. O ícone pode reaproveitar um SVG existente se não houver um
  de frota; anotar no relatório.
- `property alias fleetController: fleetCommandController` e `property alias fleetConfirmOverlay: …`: as instâncias
  únicas.
- `readonly property var fleetTargetIds`, `readonly property string fleetTargetWord`,
  `readonly property bool fleetTargetEmpty`, `readonly property bool fleetRestrictToTargets`: o cálculo que hoje está
  em `FlyViewFleetPanel.qml` (`_computeTargetIds`, `_targetWord`, `_targetEmpty` e o valor ligado a
  `restrictToTargets`), movido sem mudar o comportamento.
- `PlanView` ganha `function openFleetPanel(which)` com `which` = `"mission"` ou `"fenceRally"`.

### Regras de comportamento (B implementa, C exibe, D testa)

**CMD — comandos novos** (mesma máquina de RTL/LAND: alvo, tentativas "Send N times, every N s", confirmação pelo
modo, registro no Operator log, `vehicleStatus`):

| Comando | Vai para | Modo alvo | Pulado / não suportado (texto em `vehicleStatus.detail`) |
| --- | --- | --- | --- |
| Hold | alvos com `underway()` | `vehicle->pauseFlightMode()` | no chão: Skipped "not flying"; modo vazio: Unsupported "no hold mode" |
| SetMode(m) | todos os alvos | `m` | já em `m`: Skipped "already in m"; `m` fora de `vehicle->flightModes()`: Unsupported "no m mode" |
| StartMission | alvos com missão (`missionManager()->missionItems().count() >= 2`) | voando: `missionFlightMode()`; no chão: passos Mode (o modo que o TAKEOFF ALL usa) → Arm → Start (`MAV_CMD_MISSION_START`; sucesso quando o ACK vem `MAV_RESULT_ACCEPTED` ou o modo vira `missionFlightMode()`, em até `kStartMissionStepTimeoutMs`) | sem missão: Skipped "no mission" |

Drone sem link: Hold e SetMode reenviam como RTL e LAND; StartMission pula com Skipped "comm lost", conferido
de novo na vez de cada drone escalonado. StartMission respeita `staggerIntervalMs` como o
Takeoff. `commonFlightModes()` ignora drones sem link e devolve `[]` se não houver alvo com link.

**PX — proximidade:**

- Par avaliado: os dois com `coordinate` válida, `altitudeAmsl` não NaN, `commLost == false`, e pelo menos um com
  `underway == true`. Monitor desligado (`proximityAlertEnabled == false`): nenhum par em alerta, `nearest` continua.
- `distance3D` = `sqrt(a.distanceTo(b)² + (amslA − amslB)²)`.
- Entra em alerta: distância < `proximityRadiusM`. Sai: distância > `proximityRadiusM + kHysteresisM`, ou o par deixa
  de ser avaliado.
- Fala, pelo `AudioOutput` (o mudo por veículo **não** cala): ao entrar e a cada `kSpeakIntervalMs` enquanto houver
  par em alerta, só o par mais próximo: `"Vehicle %1 and vehicle %2 too close"`.
- `nearest["<id>"]` = o outro drone mais perto (só entre pares com posição, mesmo se nenhum voa), distância e
  `inAlert`.

**MO — missão da frota:**

- Ordem e offsets: ids do alvo (com e sem link) em ordem crescente; Step: `i * (stepX, stepY, stepZ)` (i = 0 para o
  primeiro); Per vehicle: `missionOffset(id)`.
- Itens movidos (lat/lon por X leste e Y norte em metros, via `QGeoCoordinate::atDistanceAndAzimuth`; `param7 += Z`):
  comandos `MAV_CMD_NAV_WAYPOINT`, `NAV_LOITER_UNLIM`, `NAV_LOITER_TURNS`, `NAV_LOITER_TIME`, `NAV_LAND`,
  `NAV_TAKEOFF`, `NAV_LOITER_TO_ALT`, `NAV_SPLINE_WAYPOINT`, `NAV_VTOL_TAKEOFF`, `NAV_VTOL_LAND`,
  `NAV_PAYLOAD_PLACE`, `DO_LAND_START`, em frame global (qualquer referência de altitude). Lat/lon só se não forem os
  dois 0. Não movidos: o item de sequência 0 (home), `DO_SET_ROI`, `DO_SET_ROI_LOCATION` e todo o resto.
  Os itens de pouso (`NAV_LAND`, `NAV_VTOL_LAND`, `NAV_PAYLOAD_PLACE`) mantêm `param7`: no modelo, o drone vai ao
  ponto movido na altura em que está e desce até o chão.
- `active` (ligado ao `visible` do painel): inativo, só marca os resultados como velhos, sem `rowsChanged`; ao
  ativar, recalcula uma vez.
- Conversão do plano em `MissionItem`s: a mesma do envio normal (`MissionController` → itens visuais →
  `appendMissionItems` + ação de fim de missão). Envio por `vehicle->missionManager()->writeMissionItems()`; resultado
  pelo `sendComplete(bool error)` do `PlanManager`, como faz o `FleetGeoController`.
- Verificações (níveis e textos):
  - `block`: par com `|offset_i − offset_j| < proximityRadiusM` →
    `"Vehicle %1 and Vehicle %2 are only %3 m apart even flying in step: inside the %4 m radius"`.
  - `block`: par cujos pontos de pouso movidos (mesmo índice) ficam a menos de `proximityRadiusM` na horizontal →
    `"Vehicle %1 and Vehicle %2 land only %3 m apart: inside the %4 m radius. Z does not separate landing points: add an X or Y offset"`.
  - `warn`: par cujos trajetos movidos (polilinha 3D em metros locais a partir do primeiro waypoint, começando na
    posição atual do drone, ou no home quando sem posição, e subindo até a altitude do 1º item) chegam a menos que o
    raio, sem ser `block` → `"Vehicle %1 and Vehicle %2 paths come %3 m close: apart only while they fly in step"`.
  - `warn`: waypoint movido fora de polígono/círculo de inclusão da cerca do plano →
    `"Vehicle %1: waypoint %2 is outside the fence"`.
  - `ok` (quando não há `block` nem `warn` de trajeto): `"Paths stay at least %1 m apart, even if a vehicle falls behind"`.
  - `info`: `"Highest: %1 m (Vehicle %2)"`.
  - Alturas comparadas em AMSL: altitude relativa + altitude do home de cada drone quando conhecida; senão, homes na
    mesma altura.
- `canSend` = sem `block`, `sendCount > 0`, plano com missão, `!busy`.
- `now`: `"lost"` sem link (pulado no envio, resultado Skipped "comm lost"); `"flying"` se `underway()` (envia, aviso
  laranja); `"replaces"` com `nowItems` se o drone já tem missão; senão `"none"`.

**FR — voo da frota e resumo:**

- Começa quando algum drone com link arma e nenhum estava armado. Termina quando nenhum drone com link está armado
  e nenhum drone armado perdeu o link há menos de `FleetFlightLog::kCommLostGraceMs` (60000): `over(nowMs)`, com
  um timer até `graceEndMs()`. O fim fica na hora da última perda.
  Drone que perde o link: dados encerrados na hora da perda; se voltar armado no mesmo voo, continua.
- Amostra a cada `kSampleIntervalMs` para drones armados. `distanceM` soma os deslocamentos horizontais entre
  amostras, ignorando saltos > 50 m em 1 s. `waypointsReached` = maior `missionIndex` visto (limitado ao total).
- `ended`: `"<último modo>, landed"` se desarmou pousado; `"Disarmed in the air"` se desarmou com `underway()`;
  `"Comm lost at hh:mm:ss"` se terminou sem link.
- Avisos: STATUSTEXT com severidade ≤ 4 (`textMessageReceived`) contam em `warnings` e viram evento `warning`.
- Comandos do operador: entradas do `FleetOperatorLog` com hora dentro do voo, lidas ao terminar.
- Ao terminar: grava o JSON, emite `flightEnded`. No desligamento do programa com voo ativo:
  `saveIncompleteFlight()` grava com `"incomplete": true`.
- CSV: cabeçalho
  `Vehicle,Flight time,Max alt (m),Max from home (m),Flown (m),Battery start (%),Battery end (%),Min voltage (V),Waypoints,Ended,Closest (m),Closest vehicle,Warnings,Link loss (%)`,
  uma linha por drone, uma linha em branco, `Time,Who,Event` e os eventos.

### QML — textos e `objectName`s (C implementa, D testa)

Menu principal: botão `toolbar_viewFleet` com texto `"Fleet"` logo depois de `toolbar_viewPlan`; somem
`toolbar_restartAll`, `toolbar_fleetLogs` e `toolbar_operatorLog`.

Tela Fleet (`fleetView`), itens do menu lateral `fleetView_nav_<chave>`:

| Grupo | Chave | Texto | Ação |
| --- | --- | --- | --- |
| In flight | `flightStatus` | Flight status | página `fleetView_flightStatusPage` |
| In flight | `messages` | Messages | `mainWindow.showFleetMessages(-1)` |
| Before flight | `goNoGo` | Go / No-Go | `mainWindow.showFleetGoNoGo()` |
| Before flight | `fleetMission` | Fleet mission | `mainWindow.showPlanView(); planView.openFleetPanel("mission")` |
| Before flight | `fenceRally` | Fence & rally | `mainWindow.showPlanView(); planView.openFleetPanel("fenceRally")` |
| Before flight | `parameters` | Parameters | `mainWindow.showVehicleConfigParametersPage()` |
| Before flight | `parameterProfiles` | Parameter profiles | igual a Parameters e, se a tela de parâmetros expuser como abrir o gerenciador de perfis, abre ele |
| After flight | `flightSummary` | Flight summary | página `fleetView_flightSummaryPage` |
| After flight | `fleetLogs` | Fleet logs | `mainWindow.showFleetLogs()` |
| After flight | `operatorLog` | Operator log | `mainWindow.showOperatorLog()` |
| Settings | `restartAll` | Restart All | `mainWindow.showRestartAllDialog()` |
| Settings | `fleetSettings` | Fleet settings | `mainWindow.showSettingsTool("BeSwarm Fleet")` (nome da página como está em `SettingsPages.json`) |

Página Flight status: título `"Flight status"`, `fleetStatus_summary` = `"%1 vehicles · %2 flying · %3 lost"`;
`fleetStatus_target` (mesmo menu de alvo do painel), `fleetStatus_holdAll` (`"HOLD %1"`), `fleetStatus_rtlAll`,
`fleetStatus_landAll`, `fleetStatus_modeAll` (`"Mode for %1…"`, abre um menu com itens `fleetStatus_mode_<modo>`);
tabela `fleetStatus_table` com linhas `fleetStatus_row_<id>` e células `fleetStatus_cell_<id>_<coluna>`, colunas
`mode`, `alt`, `speed`, `battery`, `timeLeft`, `gps`, `waypoint`, `linkLoss`, `home`, `nearest`. Sem veículos:
`fleetStatus_empty` = `"No vehicles connected"`.

Painel do Fly View (os `objectName`s existentes continuam onde o elemento continua):

- Cabeçalho: `fleetPanel_openFleetView` (abre `showFleetView("flightStatus")`), `fleetPanel_layoutCards`,
  `fleetPanel_layoutTable`. No modo tabela: `fleetPanel_table`, linhas `fleetPanel_tableRow_<id>`, colunas Vehicle,
  Mode, Alt, Battery, Nearest, Link.
- Linhas de botões, de cima para baixo: `fleetStopRow` [`fleetHoldAllButton` `"HOLD %1"` | `fleetRtlAllButton` |
  `fleetLandAllButton`]; `fleetModeRow` [`"Mode for %1"` | `fleetModeCombo` | `fleetModeSetButton` `"SET"`];
  `fleetTakeoffMissionRow` [`fleetTakeoffAllButton` | `fleetStartMissionAllButton` `"START MISSION %1"`];
  `fleetForceArmRow` (sem mudança); `fleetResendRow` (sem mudança). `fleetRtlRow` e `fleetTakeoffLandRow` deixam de
  existir.

Confirmações (no `FleetConfirmOverlay`, colunas `"Vehicle"`, `"Now"`, `"Will be"`):

| Comando | Título | Mensagem | Botão | Cor |
| --- | --- | --- | --- | --- |
| Hold | `"HOLD %1 VEHICLES"` | `"Every flying vehicle stops where it is until you send another command."` | `"HOLD %1"` | `qgcPal.colorBlue` |
| SetMode | `"%1 FOR %2 VEHICLES"` (modo em maiúsculas, alvo) | `"%1 vehicles will switch to %2."` | `"%1 %2"` (modo, alvo) | `qgcPal.colorBlue` |
| StartMission | `"START MISSION %1"` (alvo) | `"%1 vehicles will arm, take off and fly their mission."` + `" Takeoff: one at a time, every %1 s."` quando escalonado | `"START MISSION %1"` (número) | `qgcPal.colorGreen` |

Textos de "Will be" por drone: `"%1 (leaves its mission)"` (em missão), `"Skipped (not flying)"`,
`"Skipped (already in %1)"`, `"Skipped (no mission)"`, `"May not arrive (comm lost)"` (sem link, Hold e SetMode),
`"Skipped (comm lost)"` (sem link, StartMission), `"Take off and fly it"`,
`"Take off %1 s later"`, `"Switch to %1"` (StartMission com o drone voando).

Proximidade: faixa `fleetProximityBanner` no topo do `MainWindow`, abaixo da barra, visível em qualquer tela:
`"Vehicle %1 and Vehicle %2 are %3 m apart (limit %4 m)"` + `" · +%1 more"`. Mapa do Fly View: item
`fleetProximityMapItem_<a>_<b>` (círculo vermelho tracejado em volta do par, com a distância). Settings → BeSwarm
Fleet, grupo `"Proximity alert"`: `fleetSettings_proximityEnabled` (`"Warn when two vehicles get too close"`),
`fleetSettings_proximityRadius` (`"Radius"`, m) e os textos de ajuda do mockup 14 (VooAjuste).

Plan: botão `planView_fleetMissionButton` (`"Fleet mission"`) ao lado de `planView_fleetGeoButton`; abrir um fecha o
outro. Painel `fleetMissionPanel`: `fleetMission_modeStep`, `fleetMission_modePerVehicle`, `fleetMission_stepX/Y/Z`,
linhas `fleetMission_row_<id>` com `fleetMission_offset_<id>_<x|y|z>` (editáveis em Per vehicle), lista
`fleetMission_checks`, gráfico `fleetMission_profile`, botão `fleetMission_send` (`"Send mission to %1 vehicles"`).
Linha do trajeto de cada drone no mapa: `planView_fleetMissionPath_<id>`. Resultado: diálogo
`fleetMissionResults` (`"Fleet mission: %1 of %2 vehicles"`, `"Retry Vehicle %1"`, `"Close"`). Textos de "Now":
`"no mission"`, `"replaces %1 items"`, `"lost, skipped"`, `"flying, replaces its mission now"`.

Resumo: página `fleetView_flightSummaryPage` com `fleetSummary_flightCombo`, `fleetSummary_openLogs`
(`"Open fleet logs"`), `fleetSummary_exportCsv` (`"Export CSV"`), totais `fleetSummary_total_<duration|vehicles|closest|proximity|operator>`,
abas `fleetSummary_tabTable` (`"Table"`) e `fleetSummary_tabTimeline` (`"Timeline"`), tabela `fleetSummary_table`
(linhas `fleetSummary_row_<id>`), eventos `fleetSummary_events`, linha do tempo `fleetSummary_timeline`. Sem voo:
`fleetSummary_empty` = `"No fleet flight recorded yet"`. Aviso de fim de voo: `fleetFlightEndedNotice`
(`"Fleet flight ended"`, `"%1 min · %2 landed · %3 lost · %4 proximity alerts"`, botão `fleetFlightEndedNotice_open`
`"Open summary"`, que chama `showFleetView("flightSummary")`).

---

## Onda 0 — coordenador

### Task 0: Branch e worktrees

- [ ] **Step 1:** `git -C C:\gits\qgroundcontrol log -1 --format=%s master` deve ser
  `docs: design and plan the Fleet view and six fleet features`. Se não for, parar e perguntar.
- [ ] **Step 2:** bloco ESTADO; `git status --short` vazio nos três lugares. Worktree com alterações: parar e
  perguntar.
- [ ] **Step 3:** `git -C C:\gits\qgroundcontrol switch -c feat/fleet-view`.
- [ ] **Step 4 (depois da Task 1):**
  `git -C C:\gits\qgroundcontrol\.claude\worktrees\fleet-core switch -c feat/fleet-view-core feat/fleet-view` e
  `git -C C:\gits\qgroundcontrol\.claude\worktrees\fleet-extras switch -c feat/fleet-view-uitests feat/fleet-view`.
  Disparar B, C e D (Briefs) no mesmo turno, em background.

### Task 1: Contrato

**Files:**

- Modify: `src/Vehicle/BeSwarmFleetSettings.h`/`.cc`, `src/Vehicle/FleetCommandController.h`/`.cc`,
  `src/Vehicle/CMakeLists.txt`, `src/MissionManager/CMakeLists.txt`, `src/CMakeLists.txt`
- Create: `src/Vehicle/FleetProximityMonitor.h`/`.cc`, `src/Vehicle/FleetFlightLog.h`/`.cc`,
  `src/Vehicle/FleetFlightRecorder.h`/`.cc`, `src/MissionManager/FleetMissionController.h`/`.cc`,
  `src/FleetView/CMakeLists.txt`, `src/FleetView/FleetView.qml`

- [ ] **Step 1:** headers do Contrato; stubs nos `.cc` (getters devolvem vazio, `Q_INVOKABLE`s não fazem nada,
  `instance()` dos singletons cria o objeto como o `BeSwarmFleetSettings` faz).
- [ ] **Step 2:** módulo `QGroundControl.FleetView` copiando o padrão de `src/AnalyzeView/CMakeLists.txt` e de como
  `src/CMakeLists.txt` liga o AnalyzeView; `FleetView.qml` = `Rectangle` com `objectName: "fleetView"`, cor
  `qgcPal.window` e `function showSection(section) {}`.
- [ ] **Step 3:** fontes novas nas listas de `src/Vehicle/CMakeLists.txt` e `src/MissionManager/CMakeLists.txt`, em
  ordem alfabética.
- [ ] **Step 4:** PS-ENV + `cmake --build C:\gits\qgroundcontrol\build\Windows` (background). Esperado: código 0.
- [ ] **Step 5:** LINT-ENV + prek nos arquivos da task. Esperado: `Passed`/`Skipped`.
- [ ] **Step 6:** `git add` dos arquivos da task; commit `feat(fleet): add the Fleet view interfaces`.
- [ ] **Step 7:** Task 0, Step 4.

---

## Onda 1 — três agentes em paralelo

### Task B1 (agente B): HOLD ALL, modo para todos e START MISSION ALL

**Files:** `src/Vehicle/FleetCommandController.cc` (e `private:` do `.h`), `src/Vehicle/BeSwarmFleetSettings.cc`,
`test/Vehicle/FleetCommandControllerTest.h`/`.cc`, `test/Vehicle/BeSwarmFleetSettingsTest.h`/`.cc`

**Interfaces:** produz `holdAll()`, `setModeAll()`, `startMissionAll(ids)`, `commonFlightModes()` e os ajustes de
proximidade e offsets do `BeSwarmFleetSettings` (regras CMD e Contrato).

- [ ] **Step 1: Testes que falham** em `BeSwarmFleetSettingsTest`: `_testProximityDefaults` (true, 2.0),
  `_testProximityRadiusClamped` (0.1 → 0.5; 500 → 100), `_testMissionOffsets` (padrão "step" (0,0,5);
  `setMissionOffset(3, 1, -2, 4)` → `missionOffset(3) == [1, -2, 4]`; 5000 → 1000; persiste num objeto novo). Em
  `FleetCommandControllerTest` (MockLink ArduCopter, 2 veículos; usar o mesmo jeito de decolar/armar que os testes de
  TAKEOFF ALL já usam):
  - `_testHoldAll`: os dois voando → `holdAll()` → os dois em `pauseFlightMode()`, estado Succeeded.
  - `_testHoldSkipsGround`: um no chão → Skipped "not flying"; o outro Succeeded.
  - `_testHoldLostVehicle`: um sem link (`MockLink` parado) → resultado do jeito dos comandos existentes, `busy` volta
    a `false`.
  - `_testSetModeAll`: `setModeAll("Loiter")` → os dois em Loiter; `_testSetModeSkipsSameMode`.
  - `_testCommonFlightModes`: contém "Loiter" e "Brake"; vazio sem veículos.
  - `_testStartMissionSkipsNoMission`: sem missão → Skipped "no mission".
  - `_testStartMissionFromGround`: missão com decolagem enviada aos dois → `startMissionAll()` → os dois armados e
    Succeeded (ACK aceito ou modo de missão).
  - `_testStartMissionStaggered`: `staggerIntervalMs = 1000` → o segundo começa ≥ 1 s depois do primeiro.
- [ ] **Step 2:** STALE-OBJ + PS-ENV + build Debug + `ctest -R "FleetCommandControllerTest|BeSwarmFleetSettingsTest"` →
  os novos falham.
- [ ] **Step 3:** implementar (regras CMD; reaproveitar `_classify`, `targetMode`, os timers de passo do Takeoff;
  `_commandName` e `_actionText` com "Hold", "Mode <m>", "Start mission" para o Operator log).
- [ ] **Step 4:** testes passam; os casos antigos de `FleetCommandControllerTest` também.
- [ ] **Step 5:** LINT-ENV + prek nos arquivos; commit `feat(fleet): hold, change the mode of and start the mission of every vehicle`.

### Task B2 (agente B): alerta de proximidade

**Files:** `src/Vehicle/FleetProximityMonitor.cc` (e `private:` do `.h`), novos
`test/Vehicle/FleetProximityMonitorTest.h`/`.cc`, `test/Vehicle/CMakeLists.txt`

- [ ] **Step 1: Testes que falham** (todos por `evaluateSamples` e `setSpeakerForTest`, sem veículos reais, exceto o
  último):
  - `_testDistance3D`: mesmo ponto, 3 m de altura → 3,0; 3 m ao norte e 4 m de altura → 5,0 (±0,01).
  - `_testAlertBelowRadius`: 1,6 m com um voando → `alertPairs` = `[{1, 2, 1.6}]`, `pairEntered` emitido uma vez.
  - `_testHysteresis`: 1,6 → 2,3 (continua) → 2,6 (sai, `pairLeft` com 1,6).
  - `_testNeedsOneFlying`: 1,0 m com os dois no chão → sem alerta; `nearest` mostra 1,0.
  - `_testIgnoresLostAndNoFix`: um `commLost` ou sem coordenada → sem alerta.
  - `_testDisabledSetting`: `proximityAlertEnabled = false` → sem alerta.
  - `_testSpeaksEveryFiveSeconds`: em alerta em t = 0, 1000, 4999, 5000, 9999, 10000 → fala em 0, 5000 e 10000;
    texto `"Vehicle 1 and vehicle 2 too close"`.
  - `_testClosestPairFirst`: três drones, dois pares → o mais próximo primeiro.
  - `_testFromVehicles`: MockLink com 2 veículos → depois de `kIntervalMs`, `nearest` tem os dois ids
    (`QTRY_VERIFY_WITH_TIMEOUT`).
- [ ] **Step 2:** STALE-OBJ + build + `ctest -R FleetProximityMonitorTest` → falha.
- [ ] **Step 3:** implementar (regras PX). Timer de `kIntervalMs` iniciado no construtor do singleton. Amostras:
  `vehicle->coordinate()`, `vehicle->vehicleFactGroup()->getFact("altitudeAMSL")->rawValue()`, `vehicle->underway()`,
  `vehicle->vehicleLinkManager()->communicationLost()`. Fala: `AudioOutput::instance()->say(...)`.
- [ ] **Step 4:** passa. **Step 5:** lint; commit `feat(fleet): warn when two vehicles get too close`.

### Task B3 (agente B): missão da frota

**Files:** `src/MissionManager/FleetMissionController.cc` (e `private:` do `.h`), novos
`test/MissionManager/FleetMissionControllerTest.h`/`.cc`, `test/MissionManager/CMakeLists.txt`

- [ ] **Step 1: Testes que falham** (no molde de `FleetGeoControllerTest`):
  - `_testStepOffsets`: ids [4, 1, 2], passo (3, 0, 5) → 1:(0,0,0), 2:(3,0,5), 4:(6,0,10).
  - `_testPerVehicleOffsets`: modo "perVehicle" com `setMissionOffset` → valores lidos.
  - `_testMovedItems`: waypoint em (47.0, 8.0, 20) com offset (10, 20, 5) → 10 m a leste e 20 m ao norte
    (`distanceTo` ±0,05 m, azimute ±0,5°), `param7` 25.
  - `_testHomeRoiAndCommandsStay`: seq 0, `DO_SET_ROI_LOCATION` e `DO_CHANGE_SPEED` iguais aos originais.
  - `_testMinPathDistance`: duas retas paralelas a 3 m → 3,0; que se cruzam → 0,0.
  - `_testBlockInsideRadius`: offsets (0,0,0) e (0,0,1.5), raio 2 → `checks` tem `block`, `canSend == false`.
  - `_testWarnPathsCross`: (0,0,0) e (5,0,0) num plano com um trecho leste–oeste → `warn` "paths come", `canSend`.
  - `_testWarnOutsideFence`: polígono de inclusão pequeno e offset que tira um waypoint de dentro → `warn` "outside".
  - `_testSendToFleet`: MockLink com 2 veículos e um plano de 4 waypoints → `sendToFleet()` → resultados Done; a
    missão do veículo 2 tem os waypoints movidos pelo offset dele.
  - `_testSkipsLostAndRetry`: um veículo sem link → Skipped "comm lost"; `retry(id)` depois de voltar → Done.
- [ ] **Step 2:** STALE-OBJ + build + `ctest -R FleetMissionControllerTest` → falha.
- [ ] **Step 3:** implementar (regras MO). Recalcular `rows`/`checks`/`profile`/`movedPaths` quando mudarem: o plano
  (itens visuais, cerca), os ajustes de offset e de proximidade, os veículos, o alvo. Registrar no Operator log:
  ação `"Fleet mission"`, ids enviados, `"%1 of %2 vehicles"`.
- [ ] **Step 4:** passa; `FleetGeoControllerTest` continua passando. **Step 5:** lint; commit
  `feat(fleet): send one mission to the fleet with an offset per vehicle`.

### Task B4 (agente B): resumo do voo da frota

**Files:** `src/Vehicle/FleetFlightLog.cc`, `src/Vehicle/FleetFlightRecorder.cc` (e `private:` dos `.h`), novos
`test/Vehicle/FleetFlightLogTest.h`/`.cc`, `test/Vehicle/CMakeLists.txt`; o desligamento chama
`FleetFlightRecorder::instance()->saveIncompleteFlight()` no mesmo lugar onde os outros singletons da frota são
encerrados (se não houver, no destrutor do singleton).

- [ ] **Step 1: Testes que falham** (`FleetFlightLog` direto, com horários fictícios):
  - `_testFlightBoundaries`: arma 1 em t0, arma 2, desarma 1, desarma 2 → `active` só entre o primeiro armar e o
    último desarmar; `durationSec` certo.
  - `_testVehicleStats`: amostras → `maxAltM`, `maxHomeDistM`, `distanceM` (com um salto de 80 m em 1 s ignorado),
    bateria início/fim, menor tensão, `waypointsReached` 7 de 9.
  - `_testEnded`: "RTL, landed"; "Disarmed in the air"; "Comm lost at 14:37:40".
  - `_testLostVehicleStops`: amostras depois de `vehicleCommLost` não contam; `lost` true.
  - `_testModeSegments`: Guided → Auto → RTL → segmentos com início/fim em segundos.
  - `_testEventsAndTotals`: proximidade, aviso, comando do operador → eventos em ordem de tempo, totais certos,
    `closest` = menor distância.
  - `_testIncompleteOnShutdown`: `toJson(true)` tem `"incomplete": true`.
  - `_testCsv`: cabeçalho exato das regras FR e uma linha por drone.
  - `_testRecorderSavesFile` (com `FleetFlightRecorder` e MockLink: armar e desarmar um veículo) → arquivo novo em
    `folder()`, `savedFlights` com ele primeiro, `loadFlight` devolve `vehicles` com o id, `flightEnded` emitido.
- [ ] **Step 2:** STALE-OBJ + build + `ctest -R FleetFlightLogTest` → falha.
- [ ] **Step 3:** implementar (regras FR). O `FleetFlightRecorder` liga, para cada veículo do `MultiVehicleManager`:
  `armedChanged`, `underwayChanged`, `flightModeChanged`, `communicationLostChanged`, `textMessageReceived`; e
  `FleetProximityMonitor::pairEntered`. Amostra a 1 Hz a partir dos Facts (`altitudeRelative`, `distanceToHome`,
  bateria 0 de `vehicle->batteries()`: `percentRemaining`, `voltage`), `missionManager()->currentIndex()`,
  `mavlinkLossPercent()`.
- [ ] **Step 4:** passa. **Step 5:** lint; commit `feat(fleet): record a summary of every fleet flight`.

### Task C1 (agente C): tela Fleet, menu principal e comandos compartilhados

**Files:** `src/MainWindow/MainWindow.qml`, `src/Toolbar/SelectViewDropdown.qml`, `src/FleetView/FleetView.qml` (+
novos arquivos da pasta, se precisar), `src/FleetView/CMakeLists.txt` (`QML_FILES`), `src/FlyView/FlyViewFleetPanel.qml`,
`src/FlyView/FlyViewWidgetLayer.qml`, `src/PlanView/PlanView.qml` (só `openFleetPanel`)

- [ ] **Step 1:** mover `FleetCommandController { id: fleetController }`, o `FleetConfirmOverlay` e o cálculo do alvo
  do painel/WidgetLayer para o `MainWindow` (Contrato "QML — MainWindow"); o painel passa a usar
  `mainWindow.fleetController`, `mainWindow.fleetConfirmOverlay` e `mainWindow.fleetTarget*`. Comportamento igual.
- [ ] **Step 2:** `showFleetView(section)`; `PlanView.openFleetPanel(which)` (para `"fenceRally"` abre o painel que
  já existe; `"mission"` fica pronto para a C4).
- [ ] **Step 3:** menu principal: `toolbar_viewFleet` depois de `toolbar_viewPlan`; remover os três botões da frota.
- [ ] **Step 4:** `FleetView.qml`: menu lateral com os 12 itens da tabela (grupos em maiúsculas pequenas, item
  selecionado destacado como no mockup 14), área de página com Loader; `showSection(key)` seleciona o item (itens que
  abrem outra coisa executam a ação). Páginas Flight status e Flight summary entram na C5; até lá, um texto
  temporário com o nome da página.
- [ ] **Step 5:** botão `fleetPanel_openFleetView` no cabeçalho do painel.
- [ ] **Step 6:** build Release; abrir o programa com MockLink (2 ArduCopter) e conferir: menu, abrir a tela, cada item
  faz a sua ação, comandos do painel continuam funcionando, sem avisos de QML no console.
- [ ] **Step 7:** lint; commit `feat(fleet): add the Fleet view and move the fleet tools into it`.

### Task C2 (agente C): painel do Fly View

**Files:** `src/FlyView/FlyViewFleetPanel.qml`, `src/FlyView/FleetConfirmOverlay.qml` (só se a coluna "Will be"
precisar), novo `src/FlyView/FleetTelemetryTable.qml`, `src/FlyView/CMakeLists.txt`

- [ ] **Step 1:** linhas de botões (`fleetStopRow`, `fleetModeRow`, `fleetTakeoffMissionRow`, `fleetForceArmRow`,
  `fleetResendRow`) e confirmações de Hold, SetMode e StartMission (textos da seção "QML — textos"). O combo de modo
  usa `fleetController.commonFlightModes()` ao abrir; vazio = combo desabilitado com dica
  `"The target vehicles share no flight mode"`.
- [ ] **Step 2:** `FleetTelemetryTable.qml` com propriedade `compact` (colunas do painel) e completa (colunas da página
  Flight status, usada na C5): lê `vehicle.flightMode`, `altitudeRelative`, `groundSpeed`, bateria 0
  (`percentRemaining`, `voltage`, `timeRemaining`), `gps.count`, `gps.hdop`, `missionManager`/índice atual,
  `mavlinkLossPercent`, `distanceToHome`, `communicationLost`, e `FleetProximityMonitor.nearest`. Cores das regras do
  spec (vermelho no raio, laranja abaixo de `BeSwarmFleetSettings.batteryWarnPct`, cinza sem link com
  `"lost %1 s"`).
- [ ] **Step 3:** chave Cards/Table no cabeçalho, lembrada em `"FleetPanelTableLayout"`; no modo tabela, largura do
  painel maior (o suficiente para as 6 colunas sem cortar) e a lista de cartões trocada pela tabela compacta.
- [ ] **Step 4:** build; conferir com MockLink: ordem dos botões, HOLD/modo/START com confirmação certa, chave
  Cards/Table, nada fora da tela em 1280×720.
- [ ] **Step 5:** lint; commit `feat(flyview): add hold, mode for all, start mission and a table layout to the fleet panel`.

### Task C3 (agente C): alerta de proximidade na tela

**Files:** novo `src/FlyView/FleetProximityBanner.qml`, `src/MainWindow/MainWindow.qml`, `src/FlyView/FlyViewGeoMap.qml`,
`src/AppSettings/FleetSettingsPage.qml`, `src/FlyView/CMakeLists.txt`

- [ ] **Step 1:** faixa `fleetProximityBanner` no `MainWindow` (z acima das telas e da gaveta de ferramentas, abaixo
  dos diálogos), visível quando `FleetProximityMonitor.alertPairs.length > 0`.
- [ ] **Step 2:** no mapa do Fly View, `MapItemView` sobre `alertPairs`: círculo vermelho tracejado no meio do par,
  raio = metade da distância + 1 m, rótulo com a distância.
- [ ] **Step 3:** grupo "Proximity alert" na página BeSwarm Fleet (campos e textos do mockup VooAjuste).
- [ ] **Step 4:** build; conferir que a página de ajustes grava os valores (fechar e abrir).
- [ ] **Step 5:** lint; commit `feat(flyview): show the proximity alert and its settings`.

### Task C4 (agente C): missão da frota no Plan

**Files:** `src/PlanView/PlanView.qml`, novos `src/PlanView/FleetMissionPanel.qml`,
`src/PlanView/FleetMissionProfileChart.qml`, `src/PlanView/CMakeLists.txt`

- [ ] **Step 1:** botão `planView_fleetMissionButton` ao lado de `planView_fleetGeoButton` (visível nas mesmas
  condições); abrir um fecha o outro; `openFleetPanel("mission")` abre este.
- [ ] **Step 2:** `FleetMissionPanel.qml` com um `FleetMissionController` (`plan` = o `PlanMasterController` da tela,
  `targetVehicleIds`/`restrictToTargets` = os do `MainWindow`): alvo, modos Step/Per vehicle, campos X/Y/Z, tabela,
  gráfico, verificações (vermelho, laranja, verde, cinza), botão de envio e diálogo de resultado.
- [ ] **Step 3:** `FleetMissionProfileChart.qml` (Canvas ou Shapes) desenhando `profile`, uma linha por drone na cor do
  MAV_SYSID, tracejada para drone sem link, com eixos em metros.
- [ ] **Step 4:** no mapa do Plan, `MapPolyline` por drone a partir de `movedPaths`, na cor do drone, só com o painel
  aberto.
- [ ] **Step 5:** build; conferir com MockLink (2 veículos): Step e Per vehicle, bloqueio vermelho, envio e resultado.
- [ ] **Step 6:** lint; commit `feat(plan): send the fleet mission from Plan`.

### Task C5 (agente C): páginas Flight status e Flight summary, aviso de fim de voo

**Files:** novos em `src/FleetView/`: `FleetFlightStatusPage.qml`, `FleetFlightSummaryPage.qml`,
`FleetSummaryTimeline.qml`; `src/FleetView/FleetView.qml`, `src/FleetView/CMakeLists.txt`; novo
`src/FlyView/FleetFlightEndedNotice.qml`, `src/MainWindow/MainWindow.qml`, `src/FlyView/CMakeLists.txt`

- [ ] **Step 1:** Flight status: título e resumo (o alerta de proximidade aparece pela faixa global da C3), linha de
  comandos (usa `mainWindow.fleetController` e as mesmas funções de confirmação do painel; mover essas
  funções para um lugar comum se precisar, sem mudar textos) e `FleetTelemetryTable` completa.
- [ ] **Step 2:** Flight summary: combo dos voos (`FleetFlightRecorder.savedFlights`), totais, botões, abas Table
  (tabela + eventos) e Timeline (faixas de modo coloridas, marcas de proximidade/aviso/perda de link, linhas
  tracejadas dos comandos do operador, legenda, tabela compacta). Valores desconhecidos como `"—"`; drone perdido com
  `"+"` nos números parciais e `"?"` na bateria final. "Export CSV" abre o diálogo de salvar arquivo do QGC e chama
  `exportCsv`.
- [ ] **Step 3:** `FleetFlightEndedNotice` no `MainWindow`, ligado a `FleetFlightRecorder.flightEnded`; some ao
  clicar no X, em "Open summary" ou depois de 60 s.
- [ ] **Step 4:** build; conferir com MockLink: armar e desarmar um veículo gera o aviso e um voo na lista.
- [ ] **Step 5:** lint; commit `feat(fleet): show the flight status and the fleet flight summary`.

### Task D1 (agente D): testes da tela Fleet

**Files:** novos `test/QmlUITests/FleetViewUITest.h`/`.cc`, `test/QmlUITests/FleetToolsUITest.h`/`.cc`,
`test/QmlUITests/CMakeLists.txt`

- [ ] **Step 1:** `FleetViewUITest` (no molde de `FleetToolsUITest`, MockLink ArduCopter):
  - `_testMenuHasFleet`: `toolbar_viewFleet` existe logo depois de `toolbar_viewPlan`; os três botões antigos não
    existem.
  - `_testNavigation`: cada `fleetView_nav_<chave>` faz a ação da tabela (janela visível, diálogo aberto, Plan com o
    painel certo, página de ajustes certa).
  - `_testFlightStatusTable`: 2 veículos → `fleetStatus_row_1` e `_2`; `fleetStatus_cell_1_mode` com o modo.
  - `_testProximityBanner`: `FleetProximityMonitor::instance()->evaluateSamples(...)` com 1,6 m e um voando →
    `fleetProximityBanner` visível com o texto; 3 m → some.
  - `_testFlightSummary`: sem voo → `fleetSummary_empty`; com um JSON de exemplo gravado em
    `FleetFlightRecorder::instance()->folder()` → linhas e as duas abas.
  - `_testEmptyFleet`: sem veículos, abrir as duas páginas → `fleetStatus_empty`, sem avisos de QML.
- [ ] **Step 2:** `FleetToolsUITest`: abrir Restart All, Fleet Logs e Operator Log pela tela Fleet em vez do menu
  principal (mesmas verificações de hoje).
- [ ] **Step 3:** commit `test(fleet): cover the Fleet view, its pages and the proximity banner` (só escrever nesta
  onda; roda na Task 2).

### Task D2 (agente D): testes do painel

**Files:** `test/QmlUITests/FlyViewFleetPanelUITest.h`/`.cc`

- [ ] **Step 1:** atualizar os casos que usam `fleetRtlRow`/`fleetTakeoffLandRow` para as linhas novas.
- [ ] **Step 2:** novos: `_testCommandRows` (ordem e textos), `_testHoldConfirm` (título, colunas, "Skipped (not
  flying)" para veículo no chão), `_testModeRow` (combo com "Loiter"; SET abre a confirmação com o modo),
  `_testStartMissionConfirm` ("Skipped (no mission)" sem missão), `_testTableLayout` (chave Table mostra
  `fleetPanel_tableRow_<id>`, volta para Cards, lembra ao recriar o painel), `_testOpenFleetView`.
- [ ] **Step 3:** commit `test(flyview): cover the new fleet panel commands and layout`.

### Task D3 (agente D): testes da missão da frota

**Files:** novos `test/QmlUITests/FleetMissionUITest.h`/`.cc`, `test/QmlUITests/CMakeLists.txt`

- [ ] **Step 1:** `_testPanelOpens` (botão no Plan e item da tela Fleet; abrir fecha o "Fleet fence & rally"),
  `_testStepRows` (passo Z 5 → `fleetMission_row_<id>` com +0/+5 m), `_testPerVehicleBlock` (offsets a 1,5 m →
  verificação vermelha e `fleetMission_send` desabilitado), `_testSendResults` (2 veículos → diálogo
  `fleetMissionResults` com os dois enviados).
- [ ] **Step 2:** commit `test(plan): cover the fleet mission panel`.

---

## Onda 2 — integração

### Task 2: Integração (coordenador; retoma D no Step 4)

- [ ] **Step 1:** esperar B4, C5 e D3 (bloco ESTADO).
- [ ] **Step 2:** no checkout principal (`feat/fleet-view`):
  `git cherry-pick $(git merge-base feat/fleet-view feat/fleet-view-core)..feat/fleet-view-core` e depois o mesmo com
  `feat/fleet-view-uitests`. Conflito = violação da posse: resolver e anotar.
- [ ] **Step 3:** `git -C C:\gits\qgroundcontrol\.claude\worktrees\fleet-core checkout --detach feat/fleet-view`;
  STALE-OBJ; PS-ENV + `cmake --build C:\gits\qgroundcontrol\.claude\worktrees\fleet-core\build\Windows-debug --parallel 12`
  (background).
- [ ] **Step 4:** testes:
  - `ctest -R "FleetCommandControllerTest|BeSwarmFleetSettingsTest|FleetProximityMonitorTest|FleetMissionControllerTest|FleetFlightLogTest|FleetGeoControllerTest|FleetOperatorLogTest|FleetRtlLayersTest|MissionControllerTest|MissionManagerTest"`
    → PASS.
  - RUN-UITEST, um por vez: `FleetViewUITest`, `FlyViewFleetPanelUITest`, `FleetMissionUITest`, `FleetToolsUITest`,
    `FleetMultiVehicleUITest`, `FleetSbcColorsUITest`, `ToolbarIndicatorUITest`, `FlyViewOccluderUITest`,
    `FlyViewGuidedUnitsUITest`, `CriticalVehicleMessageUITest` → `exit=0`.
  - Falha nos testes de D: retomar D (SendMessage); D corrige no worktree `fleet-core` (destacado no topo da
    integração) e emenda; o coordenador traz com `git reset --keep <sha>`.
  - Falha em código de B ou C: commit `fix(fleet): …`/`fix(flyview): …`/`fix(plan): …` explicando a causa.
- [ ] **Step 5:** LINT-ENV + `$files = git diff --name-only master...HEAD; uv run --frozen --project tools --group dev prek run --files @files`.
  Correções num commit `style: fix lint findings in Fleet view files`.
- [ ] **Step 6:** suíte completa em background:
  `ctest --test-dir $b -C Debug -L "Unit|Integration" -LE "Flaky|Network" -E "UITest$" --output-on-failure -j 4`.
  Falhas que já existem no `master` nesta máquina (não são desta mudança): scripts `CMake.*`, GStreamer, Bluetooth,
  NTRIP, GeoTag, GPSProtocolRuntime, QGCArchive/Compression, LoggingQmlBinding, LinkManager UDP,
  ComponentInformationCache, Platform, `ParameterManagerTest` (1 caso), TopLevelViews e timeouts em JsonResourceAudit e
  MissionCommandTreeEditor. Falha fora da lista: provar que já falhava no `master` ou corrigir.
- [ ] **Step 7:** conferência visual com MockLink (2 ArduCopter): itens do checklist da Task 4.

---

## Fim — distribuição e entrega

### Task 3: Distribuição (coordenador; Windows ∥ Linux)

- [ ] **Step 1 (background):** `powershell -ExecutionPolicy Bypass -File C:\gits\qgroundcontrol\deploy\beswarm\dist-windows.ps1`.
  Esperado: código 0; ZIP e `.sha256` novos em `C:\gits\qgc-dist`.
- [ ] **Step 2 (background, em paralelo):**
  `powershell -ExecutionPolicy Bypass -File C:\gits\qgroundcontrol\deploy\beswarm\dist-linux.ps1 -Ref feat/fleet-view -Jobs 6`.
  Esperado: código 0; AppImage e `.sha256` novos.
- [ ] **Step 3:** `(Get-FileHash <arquivo>).Hash.ToLower()` igual ao 1º campo de cada `.sha256`.

### Task 4: Entrega para revisão (sem push)

- [ ] **Step 1:** `git log --oneline master..feat/fleet-view` (Task 1, B1–B4, C1–C5, D1–D3 e os `fix`/`style`) e
  `git status --short` limpo.
- [ ] **Step 2:** relatar artefatos, hashes, testes executados (e os não executados) e o checklist:
  1. Menu principal: "Fleet" depois de "Plan"; não há mais Restart All, Fleet Logs e Operator Log ali.
  2. Tela Fleet: os 12 itens fazem a sua ação; o ícone de frota no painel abre a tela.
  3. Flight status com 2+ drones voando no MockLink: tabela atualiza; HOLD ALL com confirmação → todos em BRAKE;
     "Mode for all…" lista só modos comuns e troca todos; RTL/LAND como antes.
  4. Painel: [HOLD | RTL | LAND], "Mode for ALL", [TAKEOFF | START MISSION], [FORCE ARM | REBOOT]; chave Cards/Table
     lembrada ao reabrir o programa.
  5. Proximidade: com dois drones do MockLink voando (TAKEOFF ALL) e o raio aumentado até cobrir a distância entre
     eles (máximo 100 m; se não alcançar, vale o `FleetViewUITest::_testProximityBanner`), faixa vermelha em qualquer tela, aviso falado a cada 5 s, círculo no mapa, linhas
     vermelhas nas tabelas; afastando (ou voltando o raio), some. Settings → BeSwarm Fleet → Proximity alert grava.
  6. Plan com 4 waypoints → "Fleet mission": Step Z 5 → linhas por drone no mapa, perfil com faixas; Per vehicle com
     dois offsets a 1,5 m → vermelho e envio bloqueado; envio → resultado por drone; START MISSION ALL decola e voa.
  7. Armar e desarmar a frota → aviso "Fleet flight ended" → "Open summary" abre o voo; abas Table e Timeline; Export
     CSV grava o arquivo.
  8. AppImage abre no WSL com a tela Fleet.
- [ ] **Step 3:** perguntar se pode fazer merge de `feat/fleet-view` no `master` e `git push`. Os branches
  `feat/fleet-view-core` e `feat/fleet-view-uitests` podem ser apagados depois, só com o OK do usuário.

---

## Briefs para disparar os agentes

Cada agente recebe: este arquivo, o spec, `AGENTS.md`, `CODING_STYLE.md` e a instrução de ler o Contrato, as Global
Constraints, "Como retomar" e **só as suas tasks**; não editar arquivo fora da sua linha na tabela de posse; um commit
por task com o assunto exato; sem push; não decidir desenho; ao terminar, responder com SHA(s), comandos de
verificação executados e resultado. Não usar `isolation: "worktree"`: os worktrees já existem.

- **B — C++:** "Execute as Tasks B1, B2, B3 e B4 do plano `docs/superpowers/plans/2026-12-01-beswarm-tela-fleet.md`,
  nessa ordem, no worktree `C:\gits\qgroundcontrol\.claude\worktrees\fleet-core` (branch `feat/fleet-view-core`), em
  TDD. Rode o bloco STALE-OBJ depois de mudar headers. Se o branch já tiver commits de tasks suas, continue da
  primeira que falta."
- **C — QML:** "Execute as Tasks C1, C2, C3, C4 e C5, nessa ordem, no checkout `C:\gits\qgroundcontrol` (branch
  `feat/fleet-view`). As classes C++ novas ainda são stubs: valide build, lint, ausência de avisos de QML e o visual
  com MockLink até onde os stubs deixam. Se o branch já tiver commits de tasks suas, continue da primeira que falta."
- **D — Testes de UI:** "Execute as Tasks D1, D2 e D3 no worktree `C:\gits\qgroundcontrol\.claude\worktrees\fleet-extras`
  (branch `feat/fleet-view-uitests`). Nesta onda só escreva e commite; você será retomado na Task 2, Step 4, para
  compilar, rodar na tela e corrigir."
