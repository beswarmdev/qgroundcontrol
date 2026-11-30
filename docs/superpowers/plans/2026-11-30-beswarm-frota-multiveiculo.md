# BeSwarm Vehicle GS — Frota multiveículo ArduPilot 4.7+: fala por veículo, painel maior, motivo de não armar, FORCE ARM escolhido, parâmetros e mensagens da frota, Restart All, SBC, cores, Go/No-Go, perfis, opções de segurança, cerca/rally e pós-voo

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Status (2026-11-30): aguardando revisão do usuário. NÃO EXECUTAR** antes de o usuário aprovar o plano e trocar de
agente. Quem executar começa pela seção "Como retomar" e depois pela Task 0. As telas foram escolhidas pelo usuário em
mockups (artifact privado `https://claude.ai/artifact/99oiHW8eMJkbgncC4wCrU2`, páginas 1 a 5, quadros sob os títulos
"escolhida"/"aprovada"). Este texto é a referência; os mockups só ilustram.

**Goal:** Deixar o BeSwarm Vehicle GS prático com uma frota ArduPilot 4.7+: silenciar a fala de veículos escolhidos;
painel de frota 50% maior e reorganizado; prontidão para armar por veículo, com o motivo num balão; FORCE ARM com escolha
dos veículos; comparar e mudar parâmetros em vários veículos, respeitando nomes renomeados e unidades; janela própria com
as mensagens de todos os veículos (arrastável para outro monitor), em lista ou em colunas; e "Restart All", que faz o
programa esquecer todos os veículos sem fechar. Na fase 2: estado do SBC (o Raspberry Pi de bordo) de cada drone;
cor de cada drone pelo MAV_SYSID e aviso de MAV_SYSID repetido; quadro Go/No-Go; perfis de parâmetros da frota; alvo,
decolagem escalonada e camadas de altitude de RTL como opções; cerca para todos e um rally point por drone, a 2 m um do
outro; logs de todos os drones e registro das ações do operador.

**Architecture:**

- **Frota alvo (itens 1 e 6).** ArduPilot 4.7 ou mais novo. `FirmwarePlugin::fleetFirmwareSupported(vehicle)` diz se o
  veículo está na frota alvo (padrão `false`; `APMFirmwarePlugin`: versão ≥ 4.7, ou versão ainda desconhecida). Fora
  disso o painel só avisa "Not compatible: needs ArduPilot 4.7 or newer"; nada é bloqueado. O rótulo de firmware é o
  nome do firmware do veículo e a versão, ex. "ArduCopter 4.7.0" (`FirmwarePlugin::fleetFirmwareName`).
- **Fala por veículo (item 2).** Toda fala que nasce num veículo passa por `Vehicle::_say()`, inclusive as cinco de
  `VehicleLinkManager.cc`, que hoje chamam o `AudioOutput` direto. `_say()` não fala se o veículo está mudo. O
  `MultiVehicleManager` guarda os ids mudos (só na sessão), então o mudo continua se o mesmo id reconectar.
  `Vehicle::audioMuted` expõe isso ao QML.
- **Painel de frota (itens 1, 3, 7 e 8).** `FlyViewFleetPanel.qml` ganha `contentScale: 1.5`. Cada veículo ocupa até
  quatro linhas: nome e modo; etiqueta de link, etiqueta de prontidão (clicável) e botão "Sound"/"Muted"; link e firmware;
  aviso de firmware fora da frota alvo. Botões, de cima para baixo: RTL ALL na largura toda; TAKEOFF ALL | LAND ALL;
  FORCE ARM ALL | REBOOT ALL; e a linha "Send N times, every X s" por último.
- **Motivo de não armar (item 7).** `Vehicle::prearmReasons` guarda os avisos "PreArm: …" que o ArduPilot manda (cada um
  some 35 s depois do último recebimento; todos somem ao armar). Clicar na etiqueta de prontidão abre um balão
  (`FleetArmReasonPopup.qml`) à esquerda do painel, com os motivos, há quanto tempo chegaram, "Check again"
  (`Vehicle::runPrearmChecks()`, `MAV_CMD_RUN_PREARM_CHECKS`) e "Messages" (janela de mensagens filtrada no veículo).
- **FORCE ARM (item 8).** `FleetCommandController::forceArmVehicles(ids)` (comando `ForceArm`): um único
  `Vehicle::forceArm()` por veículo escolhido e desarmado, nunca reenviado; sucesso = armado em até 5 s. A 1ª etapa do
  aviso central de 2 etapas lista os veículos com caixa de marcar (todos os desarmados vêm marcados), o estado de agora
  e o que o FORCE ARM fará com cada um. O número mágico continua o de hoje (2989, o do ArduPilot).
- **Mensagens da frota (itens 5 e 9).** `FleetMessageModel` (do `MultiVehicleManager`) junta toda mensagem que a lista de
  cada veículo guarda, a mais nova primeiro, com resumo por veículo (total, avisos, erros). `FleetMessageFilterModel`
  (proxy) filtra por veículo, gravidade e texto. A janela `FleetMessagesWindow.qml` é uma janela do sistema com duas
  abas: "All messages" (veículos à esquerda, lista junta à direita) e "By vehicle" (uma coluna por veículo, com "Clear"
  próprio). Filtro de gravidade, busca por texto e "Clear all vehicles" valem para as duas.
- **Parâmetros (itens 4 e 6).** Combo do veículo na tela Parameters (troca o veículo ativo). Diálogo de edição com
  "Also apply to other vehicles" (opt-in). Aba nova "Compare vehicles" (`FleetParameterCompareModel`): o valor de cada
  parâmetro em todos os veículos, diferenças em laranja, nome antigo ("as …") e unidade diferente indicados; clicar num
  valor edita aquele veículo; "Set on all…" abre `FleetSetOnAllDialog.qml`, que muda o valor em todos os veículos
  compatíveis de uma vez. Compatível = mesmo autopiloto, mesma classe de veículo, parâmetros carregados, parâmetro
  existente (pelo nome ou por um nome das tabelas de renomeação do plugin), não somente leitura e mesma unidade bruta.
- **Restart All (item 10).** O programa esquece todos os veículos, como se tivesse acabado de abrir:
  `FleetRestartController` desconecta todos os links, espera os veículos saírem (até 10 s), limpa mensagens, mudos e
  filtros, e reconecta os links que estavam conectados. O painel cancela o comando da frota e o aviso aberto. Nada é
  enviado aos veículos; os que ainda transmitem voltam sozinhos, como novos. Configurações, planos, mapas e vídeo ficam.
  Entrada "Restart All" no menu principal, com o diálogo `RestartAllDialog.qml` (o que esquece, o que guarda, aviso de
  veículo armado).
- **Fase 2 (pedido de 2026-11-30, depois dos mockups):**
  - **SBC:** `VehicleSbc` (por veículo) acompanha o componente MAVLink 191 que o Python de cada Raspberry Pi publica
    (heartbeat, `ONBOARD_COMPUTER_STATUS`, `COMPONENT_INFORMATION_BASIC`, STATUSTEXT) e manda Start/Stop/Restart do
    script e Reboot. Etiqueta "● SBC" no painel e balão com os detalhes. Um módulo Python
    (`deploy/beswarm/sbc/beswarm_sbc.py`) implementa o lado do SBC.
  - **Cores e IDs:** `BeSwarmFleetSettings` guarda a cor de cada MAV_SYSID (e as outras preferências da frota);
    faixa de cor no painel e ícone colorido no mapa. `FleetDuplicateIdDetector` acha dois drones com o mesmo
    MAV_SYSID (sinais de vida em dobro na mesma conexão; número de série da placa diferente entre conexões).
  - **Go/No-Go:** `FleetGoNoGoModel` avalia 12 verificações por drone; janela própria com tabela.
  - **Perfis:** `FleetParameterProfiles` guarda perfis (JSON), compara e aplica com `FleetProfileApplyController`,
    nunca copiando calibração nem ids.
  - **Opções de segurança** (padrão = como hoje): alvo (todos, grupo, selecionados), decolagem/pouso um a um e camadas
    de altitude de RTL (`FleetRtlLayers`).
  - **Cerca e rally:** `FleetGeoController` manda a cerca do plano e um rally point por drone (linha ou grade, 2 m).
  - **Pós-voo:** `FleetLogDownloader` (log do piloto automático por MAVLink e arquivos do SBC por HTTP) e
    `FleetOperatorLog` (CSV das ações).
- **Paralelismo:** Onda 0 (contrato, coordenador) → Onda 1 (B: C++ e testes ∥ C: QML ∥ D: testes de UI, arquivos
  disjuntos) → Onda 2 (integração da fase 1) → Onda 3 (contrato da fase 2) → Onda 4 (B ∥ C ∥ D da fase 2) → Onda 5
  (integração da fase 2) → distribuição Windows ∥ Linux e entrega.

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

Refinamentos do usuário na revisão dos mockups (2026-11-30):

- A frota é ArduPilot a partir da 4.7. Veículo abaixo disso (ou de outro autopiloto) só ganha o aviso de incompatível.
- Painel: etiquetas com texto ("● Link", "● Ready", "Sound"); RTL ALL na largura toda em cima, TAKEOFF ALL | LAND ALL na
  2ª linha e FORCE ARM ALL | REBOOT ALL na 3ª. Clicar na etiqueta de prontidão (bolinha ou texto) abre o motivo de não
  poder armar, num balão ao lado do painel.
- FORCE ARM: confirmação com a lista dos veículos e escolha de quais armar.
- Mensagens: lista com veículos ao lado e filtros, e uma coluna por veículo, como duas abas da mesma janela.
- Parâmetros: aba de comparação entre veículos, com "Set on all" para mudar um parâmetro em todos de uma vez.
- Restart All: não reinicia nada nos veículos; o programa esquece todos os veículos e o que sabe deles.

Fase 2, pedida pelo usuário em 2026-11-30 (cada drone tem um Raspberry Pi com Python/pymavlink que conversa com ele e
chega à estação pela rede IP):

1. Etiqueta de estado do Raspberry Pi, chamado de "SBC" na tela.
2. Cor de cada drone escolhida pelo MAV_SYSID (os drones têm cores diferentes) e aviso de MAV_SYSID repetido.
3. Quadro Go/No-Go da frota, feito de maneira minuciosa (escolhida: janela com tabela).
4. Perfil de parâmetros da frota, completo.
5. Alvo dos comandos, decolagem/pouso escalonados e camadas de altitude de RTL, como opções: o comportamento atual é o
   padrão e a troca é fácil na tela principal.
6. Cerca para todos os drones e rally point com 2 m de distância entre cada drone.
7. Pós-voo: logs de todos e registro das ações do operador. Os arquivos do SBC vêm por HTTP.

Requisitos do plano: paralelizar com vários agentes; poder ser interrompido e retomado; permitir que outro modelo
assuma; ser detalhado o bastante para que um modelo menos sofisticado não precise planejar nem ponderar; ser criado
agora e não rodar até o usuário trocar de agente.

Contexto: `docs/superpowers/plans/2026-11-23-beswarm-acoes-da-frota.md` (painel de frota, aviso central de confirmação,
`FleetCommandController` com RTL/Land/Takeoff/Reboot; já executado, no `master` em `d8afb7ba7`). A 1ª versão deste plano
está no commit `760fc134a`; esta versão a substitui.

## Global Constraints

- Branch base: `master` com este plano commitado (assunto
  `docs: plan the fleet tlog copy and SBC-recorded bin logs`, pai `2e8a8251b`). Integração:
  `feat/fleet-multivehicle`. Agente B: `feat/fleet-multivehicle-core`. Agente D: `feat/fleet-multivehicle-uitests`.
- **Sem** `git push`, PR ou merge em `master` sem autorização explícita do usuário. Commits locais nos branches dos
  agentes são permitidos (a integração depende deles), sempre com `git add <arquivos da task>` (nunca `-A`/`.`).
- Conventional Commits, terminando com a linha `Co-Authored-By:` do modelo executor. **Um commit por task, com o
  assunto exato da tabela "Commits por task"**: é por ele que se descobre o que já foi feito ao retomar.
- Identidade interna inalterada: executável `QGroundControl` / `QGroundControl.exe`, `QGC_APP_NAME`, pastas de
  configuração. Nome exibido: `BeSwarm Vehicle GS`.
- **Frota alvo: ArduPilot ≥ 4.7.** Testes novos usam o MockLink ArduCopter (reporta 4.7.0) e fazem
  `QSKIP("ArduPilot firmware not supported")` se `!apmFirmwareSupported()`. PX4 e ArduPlane só entram onde o teste é
  justamente de autopiloto ou classe de veículo diferente.
- **Windows primeiro:** edição, git, lint, testes, cópia e hashes no Windows. O WSL só compila e empacota o Linux, e
  quem o chama é o `deploy\beswarm\dist-linux.ps1`.
- Estilo (`CODING_STYLE.md`): 4 espaços, LF, ≤ 120 colunas; C++ com membros `_privados`, chaves sempre, sem
  `Q_ASSERT`, `[[nodiscard]]` onde o retorno importa; QML sem tamanhos/cores fixos (`ScreenTools`, `QGCPalette`),
  `qsTr()` em todo texto visível, `Connections` com sintaxe de função, ordem de arquivo do `CODING_STYLE.md`; testes
  sem `QTest::qWait(<n>)` nem `QTest::ignoreMessage` (usar `QTRY_*_WITH_TIMEOUT`, `QTest::qWaitFor`,
  `QSignalSpy::wait`, `expectLogMessage`/`ignoreLogMessage`/`expectAppMessage` + `verifyExpectedLogMessage()`).
- Categorias de log novas: `FleetMessageModelLog` (`"Vehicle.FleetMessageModel"`, usada também pelo
  `FleetMessageFilterModel`), `FleetRestartControllerLog` (`"Vehicle.FleetRestartController"`),
  `FleetParameterControllerLog` (`"QmlControls.FleetParameterController"`, usada também pelo
  `FleetParameterCompareModel`). As existentes continuam (`FleetCommandControllerLog`, `VehicleLog`,
  `MultiVehicleManagerLog`). Mensagem ao usuário: `QGC::showAppMessage(...)` (`#include "AppMessages.h"`).
- Firmware Plugin: nada de `if (px4)`/`if (apm)`. A frota alvo e o nome do firmware vêm de
  `FirmwarePlugin::fleetFirmwareSupported()` e `FirmwarePlugin::fleetFirmwareName()`; os nomes renomeados vêm de
  `FirmwarePlugin::paramNameRemapMajorVersionMap()`.
- Segurança: force arm **nunca** é reenviado e só vai para os veículos marcados na confirmação; parâmetro **nunca** vai
  para veículo não marcado; FORCE ARM e REBOOT ALL sempre com 2 confirmações no centro da tela; "Restart All" sempre
  com confirmação e sem enviar nada aos veículos.
- Unity build: nomes locais de arquivo (namespace anônimo/`static`) não podem repetir nomes de outros `.cc`.
- Traduções `.ts` não são tocadas: strings novas em inglês, com `qsTr()`/`tr()`.
- Sem configurações (Facts) novas neste plano. As chaves globais novas de janela (`FleetMessagesWindowGeometry`,
  `FleetMessagesWindowTab`, `FleetGoNoGoWindowGeometry`, `FleetLogsWindowGeometry`, `FleetOperatorLogWindowGeometry`)
  usam `QGroundControl.saveGlobalSetting`/`loadGlobalSetting`, como a do painel; as preferências da frota da fase 2
  ficam no grupo `QSettings` `"BeSwarmFleet"`, só por `BeSwarmFleetSettings`.
- Na tela, o Raspberry Pi de bordo se chama **SBC** (textos, `objectName`s e nomes de classe usam "Sbc"). Ele é o
  componente MAVLink 191 (`MAV_COMP_ID_ONBOARD_COMPUTER`) com o mesmo MAV_SYSID do drone.
- Arquivos que o programa grava na fase 2 ficam embaixo de `<savePath do AppSettings>/BeSwarm/` (`Profiles/`,
  `Flights/`, `OperatorLog/`).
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

## Decisões adotadas (escolhidas pelo usuário nos mockups; se ele pedir outra coisa, ajustar a task indicada)

1. **Item 1** = os itens 2–10 e, no painel, a contagem de armados no cabeçalho, o rótulo de firmware por veículo, o
   aviso "Mixed firmware" e o aviso de firmware fora da frota alvo. Nada mais é redesenhado. (C1)
2. **Mudo** vale para toda fala que nasce no veículo: modo de voo, armado/desarmado, bateria, cerca, STATUSTEXT falado,
   perda e retorno de link. Não é salvo entre execuções do app (assim ninguém esquece um veículo mudo); continua se o
   mesmo id reconectar; "Restart All" limpa. "Mute all" afeta só os veículos conectados naquele momento. O mudo global
   do app (Settings) continua valendo para todos. O botão de cada veículo mostra "Sound" ou "Muted" (laranja quando
   mudo). (B1, C1)
3. **+50%** = fator fixo 1,5 em todo o painel de frota: largura 36 → 54 caracteres, fontes, altura dos botões, campos,
   bolinhas, etiquetas e ícones. Não vira configuração. O balão de motivo usa a mesma escala. O aviso central de
   confirmação não muda de escala. (C1)
4. **Parâmetros:** (B4, B6, C4)
   - O combo troca o veículo ativo (toda a tela Configure passa a mostrar o veículo escolhido).
   - Diálogo de edição: "Also apply to other vehicles" é opt-in (nenhum marcado ao abrir) e tem "Select all".
   - Aba "Compare vehicles" (só com 2+ veículos): linhas = parâmetros do componente padrão do veículo da tela que passam
     pela busca, em ordem alfabética; colunas = o veículo da tela e os outros, na ordem de `vehicles`; "Only
     differences" mostra só linhas com alguma diferença.
   - "Set on all…": todos os compatíveis já vêm marcados, inclusive o veículo da tela (o usuário pediu "todos"); "Select
     none" desmarca.
   - Copia o **valor bruto** e só para alvos compatíveis (regras P1–P13). "Reset To Default" continua só no veículo da
     tela. O resultado sai numa mensagem do app.
   - Os botões dos diálogos são os padrão do QGC ("Save"/"Cancel"); a quantidade de veículos aparece num texto acima
     ("Saves on N vehicles"), não no botão.
5. **Janela de mensagens:** janela do sistema, uma instância só, com as abas "All messages" e "By vehicle"; lembra a aba
   (`FleetMessagesWindowTab`), a posição e o tamanho (`FleetMessagesWindowGeometry`) e reabre centralizada na janela
   principal se a posição salva estiver fora de todas as telas. Guarda até 2000 mensagens (as mais antigas saem).
   Mensagens de veículo desconectado ficam até "Clear all vehicles", o "Clear" da coluna dele ou "Restart All". Filtro
   de gravidade ("All" = até 7, "Warnings and errors" = até 5, "Errors" = até 3, na escala `MAV_SEVERITY`) e busca por
   texto (parte do texto sem HTML, sem diferenciar maiúsculas) valem para as duas abas. Mostrar/esconder veículo e
   "Only" valem só para "All messages". Abre pelo botão de mensagens do painel, pelo "Messages" do balão de motivo (já
   filtrada no veículo) e pelo "All vehicles…" da aba Vehicle Messages. Links `param://` na janela não abrem editor.
   (B2, C2)
6. **Prontidão:** etiqueta "● Armed" / "● Ready" / "● Not ready" / "● Unknown" com uma seta "▾"; bolinha verde = armado
   ou `readiness.canArm`; vermelha = não pode armar e o status é conhecido; cinza = status `Unknown`/`Syncing` ou
   veículo sem `readiness`. Clicar na bolinha ou no texto abre o balão de motivo (substitui a dica ao passar o mouse do
   plano anterior). Motivos = avisos PreArm dos últimos 35 s. "Check again" fica desabilitado com o veículo armado.
   (B3, C1)
7. **FORCE ARM:** botão "FORCE ARM ALL" na 3ª linha de botões, à esquerda de REBOOT ALL, habilitado com pelo menos um
   veículo desarmado. A etapa 1 lista todos os veículos: armados sem caixa ("Skipped (already armed)"); desarmados
   marcados; botão "FORCE ARM N", desabilitado com 0 marcados. A etapa 2 é como a do REBOOT ALL ("Wait" por 1,5 s). Não
   decola; 5 s para confirmar o arm. (B3, C1)
8. **Limpar mensagens:** sem confirmação, como o "Clear" atual. (C2)
9. **Restart All** = o programa esquece os veículos: cancela o comando da frota, desconecta e reconecta os links,
   limpa veículos, mensagens, mudos e filtros. Não relança o executável, não envia nada aos veículos e não mexe em
   configurações, planos, mapas nem vídeo. Links que o usuário desconectou à mão antes continuam desconectados. O log de
   telemetria fecha e é salvo como ao fechar o programa (o `MAVLinkProtocol` já faz isso quando o último veículo sai).
   Mensagem final: "All vehicles forgotten. Vehicles that are still transmitting will show up again by themselves."
   (B5, C3)
10. **Distribuição**: gerar de novo os pacotes Windows e Linux no fim, como nos planos anteriores (Task 3). Se o usuário
    disser que não quer, pular a Task 3.
11. **Frota alvo ArduPilot 4.7+:** fora dela, só o aviso no painel. A correção do número mágico do force arm para PX4,
    da 1ª versão do plano, saiu. (B3, C1)
12. **SBC:** etiqueta "● SBC" na 2ª linha do drone (opção A dos mockups), com cinco estados: verde rodando, azul
    parado esperando, laranja com erro/80 °C ou mais/versão diferente da frota, vermelho sem resposta há 5 s, cinza sem
    SBC. O balão mostra os detalhes e os botões Start/Stop/Restart script e "Reboot SBC…" (este com confirmação).
    Drone sem SBC funciona normal. (B7, C5, D5)
13. **Cores:** faixa colorida na borda esquerda da linha do drone (opção A) e ícone do mapa na mesma cor. Cor por
    MAV_SYSID na página "BeSwarm Fleet" das configurações; ids sem cor ganham uma automática (pode desligar). (B8, C5)
14. **MAV_SYSID repetido:** sempre ligado; faixa vermelha no Fly View, borda vermelha na linha, mensagem e fala uma vez,
    e NO-GO no quadro. Não bloqueia comandos. (B8, C5)
15. **Go/No-Go:** janela com tabela (opção A), as 12 verificações da regra GO2, limites editáveis e guardados; drone
    armado aparece "In flight". Abrir a janela grava o resultado no registro do operador. (B9, C6)
16. **Perfis:** guardados em JSON; criados de um drone ou de um arquivo `.params`; exportados como `.params`;
    comparação e "Apply profile" incluem os parâmetros do SBC quando ele publica os dele; calibração, ids, portas
    seriais, estatísticas e `RTL_ALT_M` nunca são copiados (lista editável). (B10, C7)
17. **Opções de segurança:** padrão = Target "All", Return "Same altitude", Takeoff/land "Together" (exatamente a fase
    1). Trocam no próprio painel e ficam guardadas. Camadas: base 20 m + 5 m por drone, na ordem do MAV_SYSID; ligar
    grava `RTL_ALT_M` nos drones na hora; desligar devolve os valores antigos (guardados até mesmo entre execuções).
    Escalonamento só em TAKEOFF e LAND (RTL é emergência e nunca espera). (B11, C8)
18. **Cerca e rally:** a cerca do plano vai para todos os drones conectados, com `FENCE_ENABLE = 1` opcional (marcado);
    cada drone recebe só o seu rally point, em linha (padrão) ou grade, 2 m entre vizinhos, na ordem do MAV_SYSID; o
    centro é o 1º rally point desenhado no plano. (B12, C9)
19. **Pós-voo:** um botão baixa, de cada drone (drone armado fica de fora), o `.bin` do último voo e os arquivos do SBC
    por HTTP (o Python serve a pasta com `http.server`; endereço padrão `http://<hostname>.local:25000/`, com
    override por MAV_SYSID). Se o SBC gravou o `.bin` durante o voo (documentado no README do módulo), ele vem do SBC
    por HTTP; senão, do piloto automático por MAVLink. A pasta do voo recebe também uma cópia do tlog da estação até
    aquele momento (um arquivo com todos os drones; o original continua sendo salvo como hoje). O registro do
    operador é um CSV por dia, gravado linha a linha. (B13, C10, D5)
20. **Módulo Python do SBC:** fica no repositório (`deploy/beswarm/sbc/`) e não entra no pacote do programa; o usuário
    copia para os Raspberry Pi. (D5)

## Review Focus

1. **Veículo desconecta com um parâmetro ainda sendo aplicado nele** → o alvo vira `Failed` com "Vehicle
   disconnected", sem crash, e o resumo sai mesmo assim. → B4 `_testTargetRemovedWhileSending`.
2. **"Restart All" com comando da frota em curso e aviso central aberto** → o comando é cancelado, o aviso fecha sem
   executar e nada é enviado depois. → D2 `_testRestartAllFromMenu`.
3. **O monitor onde a janela de mensagens estava foi desconectado** (posição salva fora de todas as telas) → a janela
   reabre visível sobre a janela principal. → D2 `_testMessagesWindowIgnoresOffscreenGeometry`.
4. **Motivo de não armar que já foi resolvido** → some sozinho 35 s depois do último aviso, some ao armar e some na
   hora com "Check again". → B3 `_testReasonsExpire`, `_testReasonsClearedWhenArmed`,
   `_testRunPrearmChecksAsksTheVehicle`.
5. **Mensagem do veículo com `<`, `>` ou `&`** → aparece literal, sem virar HTML, e a busca por texto acha o texto
   literal. → B2 `_testHtmlIsEscaped`, `_testFilterByTextUsesPlainText`.

Review Focus da fase 2:

1. **Mesmo drone por duas conexões (rádio e Wi-Fi)** → não é MAV_SYSID repetido. → B8
   `_testRedundantLinkIsNotDuplicate`, `_testCounterRepeatedPackets`.
2. **SBC para de responder com o piloto automático bem** → etiqueta vermelha em até 5 s, botões do SBC desabilitados,
   NO-GO. → B7 `_testLostAndBack`, D3 `_testSbcLabelAndBalloon`.
3. **Programa fecha com as camadas de RTL ligadas e depois o usuário escolhe "Same altitude"** → o drone volta ao
   `RTL_ALT_M` antigo quando conecta. → B11 `_testRestoreAfterRestartOfTheApp`.
4. **Perfil criado num drone aplicado a outro** → calibração, ids e `RTL_ALT_M` nunca vão junto. → B10
   `_testCreateFromVehicleSkipsExclusions`.
5. **Plano sem rally point** → nada é enviado e a mensagem diz o que fazer. → B12 `_testNoCentreDoesNothing`.

Também cobertos (fora dos 5): veículo mudo que reconecta e veículo novo depois de "Mute all" → B1
`_testMuteKeptForIdAndNotForNewVehicles`; parâmetro renomeado entre 4.6 e 4.7 → B4 `_testResolvesRenamedParameter`;
veículo não marcado não recebe force arm → B3 `_testForceArmChosenVehicles`; LAND ALL durante o force arm → B3
`_testLandReachesVehicleBeingForceArmed`; firmware 4.6 avisado → B3 `_testFleetFirmwareSupport` e D1
`_testFirmwareLabelsAndWarnings`; comparação segue mudanças de valor → B6 `_testMarksDifferences`.

---

## Organização: ondas, agentes e posse de arquivos

```text
Fase 1: Onda 0 (coordenador, ~1 h 30): Task 0 → Task 1 ─► Onda 1: B1→…→B6 ∥ C1→C2→C3→C4 ∥ D1→D2 ─► Onda 2: Task 2
Fase 2: Onda 3: Task 5 ─► Onda 4: B7→…→B13 ∥ C5→…→C10 ∥ D3→D4→D5 ─► Onda 5: Task 6
Fim:    Task 3 (distribuição, Win ∥ Linux) → Task 4 (entrega)
```

| Agente | Onde trabalha | Branch | Build | Tasks |
| --- | --- | --- | --- | --- |
| Coordenador | `C:\gits\qgroundcontrol` | `feat/fleet-multivehicle` | `build\Windows` (Release, incremental) | 0, 1, 2, 5, 6, 3, 4 |
| B — C++ | worktree `C:\gits\qgroundcontrol\.claude\worktrees\fleet-core` | `feat/fleet-multivehicle-core` | `build\Windows-debug` do próprio worktree (já existe, com testes) | B1–B6; na fase 2, B7–B13 |
| C — QML | `C:\gits\qgroundcontrol` (o coordenador fica ocioso nas Ondas 1 e 4) | `feat/fleet-multivehicle` | `build\Windows` (Release, incremental) | C1–C4; na fase 2, C5–C10 |
| D — Testes de UI e Python | worktree `C:\gits\qgroundcontrol\.claude\worktrees\fleet-extras` | `feat/fleet-multivehicle-uitests` | nenhum nas Ondas 1 e 4 (executa nas Ondas 2 e 5) | D1–D2; na fase 2, D3–D5 |

Só existe um build Debug com testes, por isso há um único agente C++ (B), que faz as suas tasks em sequência. B é o
caminho crítico nas duas fases.

Posse de arquivos (ninguém edita arquivo de outro dono; a integração não pode ter conflito). Na fase 2, quem era dono
na fase 1 continua dono, mais o que está abaixo:

| Dono | Arquivos |
| --- | --- |
| Onda 0 | `src/Vehicle/Vehicle.h`, `src/Vehicle/Vehicle.cc` (só o que o Contrato manda), `src/Vehicle/MultiVehicleManager.h` e `.cc`, `src/FirmwarePlugin/FirmwarePlugin.h` e `.cc`, parte pública de `src/Vehicle/FleetCommandController.h`, stub em `src/Vehicle/FleetCommandController.cc`, novos `src/Vehicle/FleetMessageModel.h`/`.cc`, `src/Vehicle/FleetMessageFilterModel.h`/`.cc`, `src/Vehicle/FleetRestartController.h`/`.cc`, `src/QmlControls/FleetParameterController.h`/`.cc`, `src/QmlControls/FleetParameterCompareModel.h`/`.cc`, `src/Vehicle/CMakeLists.txt`, `src/QmlControls/CMakeLists.txt` (só as fontes C++) |
| B | depois da Onda 0, todos os arquivos C++ da linha acima menos `FirmwarePlugin.h`/`.cc` e os dois `CMakeLists.txt`, mais `src/Vehicle/VehicleLinkManager.cc`, `src/FirmwarePlugin/APM/APMFirmwarePlugin.h` e `.cc`, `src/Comms/MockLink/MockLink.cc`, `test/Vehicle/FleetCommandControllerTest.h` e `.cc`, `test/Vehicle/CMakeLists.txt` e os novos `test/Vehicle/FleetTestBase.h`/`.cc`, `VehicleAudioMuteTest.h`/`.cc`, `FleetMessageModelTest.h`/`.cc`, `VehiclePrearmReasonsTest.h`/`.cc`, `FleetParameterControllerTest.h`/`.cc`, `FleetRestartControllerTest.h`/`.cc`, `FleetParameterCompareModelTest.h`/`.cc` (todos em `test/Vehicle/`) |
| C | `src/FlyView/FlyViewFleetPanel.qml`, `src/FlyView/FleetConfirmOverlay.qml`, `src/FlyView/FleetArmReasonPopup.qml` (novo), `src/FlyView/FleetMessagesWindow.qml` (novo), `src/FlyView/CMakeLists.txt`, `src/MainWindow/MainWindow.qml`, `src/Toolbar/MainStatusIndicator.qml`, `src/Toolbar/SelectViewDropdown.qml`, `src/Toolbar/RestartAllDialog.qml` (novo), `src/Toolbar/CMakeLists.txt`, `src/QmlControls/ParameterEditor.qml`, `src/QmlControls/ParameterEditorDialog.qml`, `src/QmlControls/FleetParameterCompare.qml` (novo), `src/QmlControls/FleetSetOnAllDialog.qml` (novo), `src/QmlControls/CMakeLists.txt` (só a lista `QML_FILES`, depois da Task 1), `src/Vehicle/VehicleSetup/VehicleConfigView.qml` |
| D | `test/QmlUITests/FlyViewFleetPanelUITest.h` e `.cc`, `test/QmlUITests/FleetMultiVehicleUITest.h` e `.cc` (novos), `test/QmlUITests/CMakeLists.txt` |
| Onda 2 | só correções em commits `fix(...)`/`style: ...` (Task 2), mais `src/FlyView/FlyViewWidgetLayer.qml` se o teste de layout exigir (Task 2, Step 4) |
| Onda 3 (fase 2) | os novos `src/Vehicle/BeSwarmFleetSettings`, `VehicleSbc`, `FleetDuplicateIdDetector`, `FleetGoNoGoModel`, `FleetRtlLayers`, `FleetOperatorLog`, `src/QmlControls/FleetParameterProfiles`, `src/MissionManager/FleetGeoController`, `src/AnalyzeView/OnboardLogs/FleetLogDownloader` (`.h`/`.cc`); as partes públicas novas de `Vehicle.h`, `MultiVehicleManager.h`, `FleetCommandController.h`, `FleetParameterCompareModel.h` e `OnboardLogController.h` (com os stubs nos `.cc`); as listas de fontes C++ de `src/Vehicle`, `src/QmlControls`, `src/MissionManager` e `src/AnalyzeView/OnboardLogs` |
| B (fase 2) | depois da Onda 3, os `.cc` (e privados dos `.h`) da linha acima, `src/Vehicle/VehicleLinkManager.h`/`.cc`, `src/AnalyzeView/OnboardLogs/OnboardLogController.cc`, `src/Comms/MAVLinkProtocol.h`/`.cc`, `src/Comms/MockLink/MockLink.h`/`.cc`, `src/Comms/MockLink/MockConfiguration.h`/`.cc`, os `.cc` da fase 1 que gravam no registro do operador (OL2) e os testes novos `test/Vehicle/VehicleSbcTest`, `BeSwarmFleetSettingsTest`, `FleetDuplicateIdDetectorTest`, `FleetGoNoGoModelTest`, `FleetParameterProfilesTest`, `FleetRtlLayersTest`, `FleetOperatorLogTest`, `FleetLogDownloaderTest`, `test/MissionManager/FleetGeoControllerTest` e os `CMakeLists.txt` de teste deles |
| C (fase 2) | `src/FlyView/FleetSbcPopup.qml`, `FleetGoNoGoWindow.qml`, `FleetGroupsDialog.qml`, `FleetLogsWindow.qml`, `FleetOperatorLogWindow.qml` (novos), `src/FlyView/FlyViewWidgetLayer.qml`, `src/FlightMap/MapItems/VehicleMapItem.qml`, `src/AppSettings/FleetSettingsPage.qml` (novo), `src/AppSettings/pages/SettingsPages.json`, `src/AppSettings/CMakeLists.txt`, `src/QmlControls/FleetProfilesDialog.qml`, `FleetProfileApplyDialog.qml` (novos), `src/PlanView/FleetGeoPanel.qml` (novo), `src/PlanView/PlanView.qml`, `src/PlanView/CMakeLists.txt` (só `QML_FILES`) |
| D (fase 2) | `test/QmlUITests/FleetSbcColorsUITest.h`/`.cc`, `FleetToolsUITest.h`/`.cc` (novos), `deploy/beswarm/sbc/beswarm_sbc.py`, `deploy/beswarm/sbc/README.md`, `tools/tests/test_beswarm_sbc.py` (novos) |
| Onda 5 | só correções em commits `fix(...)`/`style: ...` (Task 6) |

Tempo estimado: fase 1 ≈ 11 h (Onda 0 ≈ 1 h 30; Onda 1 ≈ 7 h; Onda 2 ≈ 2 h 30); fase 2 ≈ 15 h (Onda 3 ≈ 2 h; Onda 4
≈ 10 h, B domina; Onda 5 ≈ 3 h); distribuição ≈ 1 h.

### Commits por task

| Task | Branch onde nasce | Assunto exato do commit |
| --- | --- | --- |
| (antes da Task 0) | `master` | `docs: plan the fleet tlog copy and SBC-recorded bin logs` |
| 1 | `feat/fleet-multivehicle` | `feat(fleet): add the multi-vehicle fleet interfaces` |
| B1 | `feat/fleet-multivehicle-core` | `feat(fleet): mute the speech of chosen vehicles` |
| B2 | `feat/fleet-multivehicle-core` | `feat(fleet): collect and filter the messages of every vehicle` |
| B3 | `feat/fleet-multivehicle-core` | `feat(fleet): force arm chosen vehicles and report pre-arm reasons` |
| B4 | `feat/fleet-multivehicle-core` | `feat(fleet): set a parameter on several vehicles across firmware renames` |
| B5 | `feat/fleet-multivehicle-core` | `feat(fleet): forget every vehicle without closing the app` |
| B6 | `feat/fleet-multivehicle-core` | `feat(fleet): compare the parameters of every vehicle` |
| C1 | `feat/fleet-multivehicle` | `feat(flyview): rework the fleet panel for readiness, mute and force arm` |
| C2 | `feat/fleet-multivehicle` | `feat(flyview): show the messages of every vehicle in a window of their own` |
| C3 | `feat/fleet-multivehicle` | `feat(toolbar): forget every vehicle from the main menu` |
| C4 | `feat/fleet-multivehicle` | `feat(params): choose, compare and set parameters across vehicles` |
| D1 | `feat/fleet-multivehicle-uitests` | `test(flyview): cover the reworked fleet panel` |
| D2 | `feat/fleet-multivehicle-uitests` | `test(fleet): cover fleet messages, restart all and parameters` |
| 2 | `feat/fleet-multivehicle` | os de B e D trazidos por cherry-pick (mesmo assunto), mais `fix(...)` e `style: fix lint findings in fleet multi-vehicle files` se precisar |
| 5 | `feat/fleet-multivehicle` | `feat(fleet): add the phase 2 fleet interfaces` |
| B7 | `feat/fleet-multivehicle-core` | `feat(fleet): track the onboard SBC of every vehicle` |
| B8 | `feat/fleet-multivehicle-core` | `feat(fleet): color vehicles by MAV_SYSID and warn about duplicate ids` |
| B9 | `feat/fleet-multivehicle-core` | `feat(fleet): evaluate go/no-go checks for every vehicle` |
| B10 | `feat/fleet-multivehicle-core` | `feat(fleet): keep fleet parameter profiles and apply them` |
| B11 | `feat/fleet-multivehicle-core` | `feat(fleet): add fleet targets, staggered takeoff and RTL altitude layers` |
| B12 | `feat/fleet-multivehicle-core` | `feat(fleet): send the fence and spaced rally points to every vehicle` |
| B13 | `feat/fleet-multivehicle-core` | `feat(fleet): download the logs of every vehicle and record operator actions` |
| C5 | `feat/fleet-multivehicle` | `feat(flyview): show the SBC, vehicle colors and duplicate ids` |
| C6 | `feat/fleet-multivehicle` | `feat(flyview): add the fleet go/no-go board` |
| C7 | `feat/fleet-multivehicle` | `feat(params): compare and apply fleet parameter profiles` |
| C8 | `feat/fleet-multivehicle` | `feat(flyview): add fleet targets, staggered takeoff and RTL layers to the panel` |
| C9 | `feat/fleet-multivehicle` | `feat(plan): send the fleet fence and rally points from Plan` |
| C10 | `feat/fleet-multivehicle` | `feat(flyview): add the fleet logs and operator log windows` |
| D3 | `feat/fleet-multivehicle-uitests` | `test(fleet): cover the SBC label, colors, duplicate ids and fleet options` |
| D4 | `feat/fleet-multivehicle-uitests` | `test(fleet): cover go/no-go, profiles, fence and rally, and fleet logs` |
| D5 | `feat/fleet-multivehicle-uitests` | `feat(sbc): add the pymavlink helper for the onboard SBC` |
| 6 | `feat/fleet-multivehicle` | os de B e D da fase 2 por cherry-pick, mais `fix(...)`/`style: ...` se precisar |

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
   um começa. A Onda 2 só começa quando B6, C4 e D2 estiverem commitados; a Onda 4, depois da Task 5; a Onda 5, quando B13, C10 e D5 estiverem commitados; a Task 3, depois da Task 6.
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

Inserções, no estilo de alinhamento das linhas vizinhas (incluir `<QtCore/QDateTime>` e `<QtCore/QHash>` se o header
ainda não incluir):

1. Depois de `Q_PROPERTY(bool readyToFly ...)`:

   ```cpp
   Q_PROPERTY(bool        audioMuted             READ audioMuted             WRITE setAudioMuted NOTIFY audioMutedChanged)
   Q_PROPERTY(QString     firmwareLabel          READ firmwareLabel                              NOTIFY firmwareLabelChanged)
   Q_PROPERTY(bool        fleetFirmwareSupported READ fleetFirmwareSupported                     NOTIFY firmwareLabelChanged)
   Q_PROPERTY(QStringList prearmReasons          READ prearmReasons                              NOTIFY prearmReasonsChanged)
   Q_PROPERTY(QDateTime   prearmReasonsTime      READ prearmReasonsTime                          NOTIFY prearmReasonsChanged)
   ```

2. Na seção pública, logo depois de `bool readyToFly() const ...`:

   ```cpp
   /// Speech from this vehicle is muted for the session (MultiVehicleManager keeps it per vehicle id)
   bool        audioMuted            () const;
   void        setAudioMuted         (bool muted);
   /// Firmware name and version, e.g. "ArduCopter 4.7.0"; only the name while the version is unknown
   QString     firmwareLabel         () const;
   /// True when the BeSwarm fleet supports this vehicle's firmware (ArduPilot 4.7 or newer)
   bool        fleetFirmwareSupported() const;
   /// Pre-arm failures reported in the last 35 s, without the "PreArm:" prefix, in order of arrival
   QStringList prearmReasons         () const { return _prearmReasons; }
   /// When the newest pre-arm failure arrived; invalid when there is none
   QDateTime   prearmReasonsTime     () const { return _prearmReasonsTime; }
   /// Forgets the reasons and asks the vehicle to run its pre-arm checks, which reports the failures again
   Q_INVOKABLE void runPrearmChecks  ();
   #ifdef QGC_UNITTEST_BUILD
   /// Lowercase texts that _say() handed to AudioOutput, oldest first
   QStringList spokenTextsForTest() const { return _spokenTextsForTest; }
   void setPrearmReasonTimeoutForTest(int msecs) { _prearmReasonTimeoutMs = msecs; }
   #endif
   ```

3. Em `signals:`, logo depois de `void readyToFlyChanged(...)`:

   ```cpp
   void audioMutedChanged   (bool audioMuted);
   void firmwareLabelChanged();
   /// Every message the vehicle message list stores, events included, HTML escaped like that list
   void statusTextLogged    (int componentId, int severity, const QString& htmlText);
   void prearmReasonsChanged();
   ```

4. Privados, logo depois de `bool _readyToFly = false;` (métodos junto dos outros privados, membros aqui):

   ```cpp
   void _addPrearmReason    (const QString& text);
   void _expirePrearmReasons();
   void _clearPrearmReasons ();

   QStringList            _prearmReasons;
   QHash<QString, qint64> _prearmReasonSeenMs;     ///< Reason → QDateTime::currentMSecsSinceEpoch() of its last arrival
   QDateTime              _prearmReasonsTime;
   QTimer                 _prearmReasonsTimer;     ///< 1 s, runs while there is a reason
   int                    _prearmReasonTimeoutMs = _prearmErrorTimeoutMSecs;
   #ifdef QGC_UNITTEST_BUILD
   QStringList _spokenTextsForTest;
   #endif
   ```

Corpos da Onda 0, em `Vehicle.cc`, logo depois de `Vehicle::forceArm()`: `audioMuted()` retorna
`MultiVehicleManager::instance()->vehicleAudioMuted(id())`; `setAudioMuted(muted)` chama
`MultiVehicleManager::instance()->setVehicleAudioMuted(id(), muted)`; `fleetFirmwareSupported()` retorna
`_firmwarePlugin->fleetFirmwareSupported(this)` (esses três já são os finais); `firmwareLabel()` retorna
`_firmwarePlugin->fleetFirmwareName(this)` (stub; B3 acrescenta a versão); `runPrearmChecks()` só com
`qCDebug(VehicleLog) << "not implemented";`; os três privados de motivo vazios.

### C++ — `FirmwarePlugin` (`src/FirmwarePlugin/FirmwarePlugin.h` e `.cc`)

Na seção pública, perto dos outros virtuais que recebem `const Vehicle*`:

```cpp
/// True when the BeSwarm fleet supports this vehicle's firmware and version
virtual bool fleetFirmwareSupported(const Vehicle* /*vehicle*/) const { return false; }
/// Firmware name the fleet shows for the vehicle, e.g. "ArduCopter"
virtual QString fleetFirmwareName(const Vehicle* vehicle) const;
```

`FirmwarePlugin.cc`: `fleetFirmwareName` retorna `vehicle ? vehicle->firmwareTypeString() : QString()` (final). O
override do ArduPilot é de B3 (regras FW1 e FW2).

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
#include <QtCore/QTime>
#include <QtCore/QVariantList>
#include <QtQmlIntegration/QtQmlIntegration>

class MultiVehicleManager;
class Vehicle;

Q_DECLARE_LOGGING_CATEGORY(FleetMessageModelLog)

/// Messages of every vehicle, newest first. Each view narrows them with a FleetMessageFilterModel.
class FleetMessageModel : public QAbstractListModel
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Owned by MultiVehicleManager")
    Q_PROPERTY(int count READ count NOTIFY countChanged)
    Q_PROPERTY(QVariantList vehicleSummaries READ vehicleSummaries NOTIFY vehicleSummariesChanged)

public:
    explicit FleetMessageModel(MultiVehicleManager* manager);

    enum Roles
    {
        VehicleIdRole = Qt::UserRole + 1,
        ComponentIdRole,
        SeverityRole,
        TextRole,
        PlainTextRole,
        TimeRole
    };

    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    int count() const { return rowCount(); }
    /// One map per vehicle id that is connected or has messages, ascending:
    /// { vehicleId, total, warnings (severity 4 and 5), errors (severity 0 to 3) }
    QVariantList vehicleSummaries() const;
    /// The vehicle ids of vehicleSummaries(), ascending
    QList<int> knownVehicleIds() const;

    /// Empties this list and the message list of every connected vehicle
    Q_INVOKABLE void clearAll();
    /// Empties the messages of one vehicle, here and in its own message list when it is connected
    Q_INVOKABLE void clearVehicle(int vehicleId);
    /// Empties this list without touching the vehicles; every FleetMessageFilterModel shows all vehicles again
    void reset();

#ifdef QGC_UNITTEST_BUILD
    void appendForTest(quint32 vehicleId, int severity, const QString& htmlText) { _append(vehicleId, 0, severity, htmlText); }
#endif

    static constexpr int kMaxMessages = 2000;

signals:
    void countChanged();
    void vehicleSummariesChanged();
    void wasReset();

private:
    struct Entry
    {
        quint32 vehicleId = 0;
        int componentId = 0;
        int severity = 0;
        QString text;       ///< HTML escaped, as the vehicle message list
        QString plainText;  ///< text without tags and entities, for the text filter
        QTime time;
    };

    void _vehicleAdded(Vehicle* vehicle);
    void _append(quint32 vehicleId, int componentId, int severity, const QString& htmlText);

    MultiVehicleManager* _manager = nullptr;
    QList<Entry> _entries;  ///< Newest first
};
```

Nomes das roles (QML): `vehicleId`, `componentId`, `severity`, `text`, `plainText`, `time` (`QString` `"hh:mm:ss"`). Na
Onda 0 o `.cc` define a categoria (`QGC_LOGGING_CATEGORY(FleetMessageModelLog, "Vehicle.FleetMessageModel")`), o
construtor (guarda `_manager`, sem conexões), `rowCount` = `_entries.size()`, `data` = `QVariant()`, `roleNames`
completo, `vehicleSummaries` e `knownVehicleIds` vazios e o resto como stubs com
`qCDebug(FleetMessageModelLog) << "not implemented";` (`_append` vazio).

### C++ — `FleetMessageFilterModel` (novo, `src/Vehicle/FleetMessageFilterModel.h`)

```cpp
#pragma once

#include <QtCore/QList>
#include <QtCore/QSet>
#include <QtCore/QSortFilterProxyModel>
#include <QtQmlIntegration/QtQmlIntegration>

/// One view of the fleet messages: hides vehicles or keeps a single one, and filters by severity and text
class FleetMessageFilterModel : public QSortFilterProxyModel
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(int count READ count NOTIFY countChanged)
    Q_PROPERTY(int vehicleId READ vehicleId WRITE setVehicleId NOTIFY vehicleIdChanged)
    Q_PROPERTY(int maxSeverity READ maxSeverity WRITE setMaxSeverity NOTIFY maxSeverityChanged)
    Q_PROPERTY(QString textFilter READ textFilter WRITE setTextFilter NOTIFY textFilterChanged)
    Q_PROPERTY(QList<int> hiddenVehicleIds READ hiddenVehicleIds NOTIFY hiddenVehicleIdsChanged)

public:
    /// The source is MultiVehicleManager::instance()->fleetMessages()
    explicit FleetMessageFilterModel(QObject* parent = nullptr);

    int count() const { return rowCount(); }
    /// -1 shows every vehicle that is not hidden; a vehicle id shows only that vehicle, hidden or not
    int vehicleId() const { return _vehicleId; }
    void setVehicleId(int vehicleId);
    /// Shows messages whose MAV_SEVERITY is <= maxSeverity (0 = emergency ... 7 = debug)
    int maxSeverity() const { return _maxSeverity; }
    void setMaxSeverity(int maxSeverity);
    /// Case-insensitive part of the plain text; empty shows everything
    QString textFilter() const { return _textFilter; }
    void setTextFilter(const QString& textFilter);
    /// Hidden vehicle ids, ascending
    QList<int> hiddenVehicleIds() const;

    Q_INVOKABLE bool vehicleShown(int vehicleId) const;
    Q_INVOKABLE void setVehicleShown(int vehicleId, bool shown);
    Q_INVOKABLE void showOnlyVehicle(int vehicleId);
    Q_INVOKABLE void showAllVehicles();

signals:
    void countChanged();
    void vehicleIdChanged();
    void maxSeverityChanged();
    void textFilterChanged();
    void hiddenVehicleIdsChanged();

protected:
    bool filterAcceptsRow(int sourceRow, const QModelIndex& sourceParent) const override;

private:
    int _vehicleId = -1;
    int _maxSeverity = 7;
    QString _textFilter;
    QSet<int> _hiddenVehicleIds;
};
```

Na Onda 0 o `.cc` (inclui `FleetMessageModel.h` e usa a categoria dele): o construtor chama
`setSourceModel(MultiVehicleManager::instance()->fleetMessages())`; `filterAcceptsRow` retorna `true`; os setters
guardam o valor e emitem o sinal se mudou; `hiddenVehicleIds` vazio; `vehicleShown` = `true`; os três invocáveis
restantes com `qCDebug(FleetMessageModelLog) << "not implemented";`.

### C++ — `FleetCommandController` (parte pública)

- `enum class Command { None, RTL, Land, Takeoff, Reboot, ForceArm };` (`ForceArm` no fim; um enumerador por linha, como
  o clang-format deixa).
- Logo depois de `rebootAll()`:

  ```cpp
  /// Force arms the listed vehicles (ids as numbers); the others are left out of the command
  Q_INVOKABLE void forceArmVehicles(const QVariantList& vehicleIds);
  ```

- `static constexpr int kForceArmTimeoutMs = 5000;` logo depois de `kRebootTimeoutMs`.
- Comentário da classe:
  `/// Sends RTL, Land, Takeoff, Reboot or Force Arm to the connected vehicles and tracks the result per vehicle.`
- Stub da Onda 0: `forceArmVehicles()` só com `qCDebug(FleetCommandControllerLog) << "not implemented";`.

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

/// One vehicle that may receive the parameter value being edited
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
    bool applicable() const { return _applicable; }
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
    bool _applicable = false;  ///< Set once in the constructor from reason.isEmpty()
    QString _reason;
    bool _selected = false;
    ApplyState _state = ApplyState::Idle;
    QTimer* _timer = nullptr;
    QList<QMetaObject::Connection> _connections;
};

/// Lists the vehicles for a parameter being edited and copies its raw value to the ones the user selected
class FleetParameterController : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    Q_MOC_INCLUDE("Fact.h")
    Q_MOC_INCLUDE("Vehicle.h")
    Q_PROPERTY(QmlObjectListModel* targets READ targets CONSTANT)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(int selectedCount READ selectedCount NOTIFY selectedCountChanged)

public:
    explicit FleetParameterController(QObject* parent = nullptr);
    ~FleetParameterController() override;

    /// How a vehicle stands for a parameter of another vehicle, in the order the checks run
    enum class Mismatch
    {
        None,
        DifferentAutopilot,
        DifferentVehicleType,
        ParametersNotLoaded,
        Missing,
        ReadOnly,
        DifferentUnits
    };
    Q_ENUM(Mismatch)

    /// One target per connected vehicle other than sourceVehicle; none is selected
    Q_INVOKABLE void prepare(Vehicle* sourceVehicle, Fact* sourceFact);
    /// Like prepare(), with sourceVehicle as the first target and every applicable target selected
    Q_INVOKABLE void prepareAll(Vehicle* sourceVehicle, Fact* sourceFact);
    Q_INVOKABLE void selectAllApplicable();
    Q_INVOKABLE void selectNone();
    /// Sends rawValue to every selected, applicable target and reports the outcome with an app message
    Q_INVOKABLE void applyRawValue(const QVariant& rawValue);
    /// Converts cookedText with the edited parameter's metadata and applies it. Returns the validation error, or an
    /// empty string when the value went out.
    Q_INVOKABLE QString applyCookedText(const QString& cookedText);

    QmlObjectListModel* targets() { return _targets; }
    bool busy() const;
    /// Targets that are selected and applicable
    int selectedCount() const;

    /// Every name the firmware gave this parameter across the renames of majorVersion, name first
    static QStringList parameterNameAliases(const FirmwarePlugin::remapParamNameMajorVersionMap_t& remapMap,
                                            int majorVersion, const QString& name);
    /// Name of the parameter on vehicle, following firmware renames; empty when the vehicle has none of them
    static QString resolveParameterName(Vehicle* vehicle, int componentId, const QString& name);
    /// Empty when both raw units match, otherwise the user visible reason
    static QString unitsMismatchReason(const QString& sourceRawUnits, const QString& targetRawUnits);
    /// How targetVehicle stands for sourceFact of sourceVehicle. On None, ReadOnly and DifferentUnits, *targetFact is
    /// the parameter on targetVehicle; otherwise it is set to nullptr.
    static Mismatch checkTarget(Vehicle* sourceVehicle, Fact* sourceFact, Vehicle* targetVehicle, Fact** targetFact);
    /// User visible reason for a mismatch (rule P3); empty for None
    static QString mismatchReason(Mismatch mismatch, Fact* sourceFact, Fact* targetFact);

    static constexpr int kApplyTimeoutMs = 5000;

signals:
    void busyChanged();
    void selectedCountChanged();
    void finished(int succeeded, int failed);

private:
    QmlObjectListModel* _targets = nullptr;
    QPointer<Vehicle> _sourceVehicle;
    QPointer<Fact> _sourceFact;
    QString _sourceName;
};
```

B pode acrescentar membros/métodos **privados**. Na Onda 0 o `.cc` define a categoria
(`"QmlControls.FleetParameterController"`), cria `_targets = new QmlObjectListModel(this)`, implementa os getters
simples do alvo (o construtor do alvo faz `_applicable = reason.isEmpty()`) e deixa `prepare`/`prepareAll` só com
`_targets->clearAndDeleteContents();`, `busy` = `false`, `selectedCount` = `0`, `applyCookedText` retornando
`QString()`, os estáticos retornando `{name}` / `QString()` / `QString()` / `Mismatch::Missing` (com `*targetFact =
nullptr`) / `QString()` e o resto com `qCDebug(...) << "not implemented";`. Conferir o nome exato do método que esvazia e
apaga o conteúdo do `QmlObjectListModel` (`clearAndDeleteContents`) no header dele.

### C++ — `FleetParameterCompareModel` (novo, `src/QmlControls/FleetParameterCompareModel.h`)

```cpp
#pragma once

#include <QtCore/QAbstractListModel>
#include <QtCore/QList>
#include <QtCore/QPointer>
#include <QtCore/QTimer>
#include <QtCore/QVariantList>
#include <QtQmlIntegration/QtQmlIntegration>

class Fact;
class Vehicle;

/// The parameters of one vehicle side by side with the same parameters on every other connected vehicle
class FleetParameterCompareModel : public QAbstractListModel
{
    Q_OBJECT
    QML_ELEMENT
    Q_MOC_INCLUDE("Fact.h")
    Q_MOC_INCLUDE("Vehicle.h")
    Q_PROPERTY(Vehicle* sourceVehicle READ sourceVehicle WRITE setSourceVehicle NOTIFY sourceVehicleChanged)
    Q_PROPERTY(QString searchText READ searchText WRITE setSearchText NOTIFY searchTextChanged)
    Q_PROPERTY(bool onlyDifferences READ onlyDifferences WRITE setOnlyDifferences NOTIFY onlyDifferencesChanged)
    Q_PROPERTY(QVariantList columns READ columns NOTIFY columnsChanged)
    Q_PROPERTY(int count READ count NOTIFY countChanged)

public:
    enum Roles
    {
        NameRole = Qt::UserRole + 1,
        SourceValueRole,
        CellsRole
    };

    enum class CellState
    {
        Same,
        Different,
        NotComparable
    };
    Q_ENUM(CellState)

    explicit FleetParameterCompareModel(QObject* parent = nullptr);

    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    Vehicle* sourceVehicle() const { return _sourceVehicle; }
    void setSourceVehicle(Vehicle* vehicle);
    QString searchText() const { return _searchText; }
    void setSearchText(const QString& searchText);
    bool onlyDifferences() const { return _onlyDifferences; }
    void setOnlyDifferences(bool onlyDifferences);
    /// One map per other connected vehicle, in MultiVehicleManager order: { vehicleId, label }
    QVariantList columns() const { return _columns; }
    int count() const { return rowCount(); }

    /// The parameter of row on vehicleId (the source vehicle or a column); nullptr when it cannot be compared
    Q_INVOKABLE Fact* fact(int row, int vehicleId) const;
    /// Rebuilds rows and columns now
    Q_INVOKABLE void refresh();

    static constexpr int kRefreshDelayMs = 200;

signals:
    void sourceVehicleChanged();
    void searchTextChanged();
    void onlyDifferencesChanged();
    void columnsChanged();
    void countChanged();

private:
    struct Cell
    {
        int vehicleId = 0;
        QPointer<Fact> fact;
        QString valueText;
        QString parameterName;  ///< Name on that vehicle when it differs from the row name, else empty
        CellState state = CellState::NotComparable;
        QString note;
    };

    struct Row
    {
        QString name;
        QPointer<Fact> sourceFact;
        QString sourceValueText;
        QList<Cell> cells;
    };

    void _scheduleRefresh();

    QPointer<Vehicle> _sourceVehicle;
    QString _searchText;
    bool _onlyDifferences = false;
    QVariantList _columns;
    QList<Row> _rows;
    QTimer _refreshTimer;
    QList<QMetaObject::Connection> _factConnections;
};
```

Nomes das roles (QML): `name`, `sourceValue`, `cells` (lista de mapas `{ vehicleId, valueText, parameterName, state,
note }`, na ordem de `columns`). Na Onda 0 o `.cc` (usa `FleetParameterControllerLog`) implementa os getters, os
setters (guardam e emitem se mudou), `rowCount` = `_rows.size()`, `data` = `QVariant()`, `roleNames` completo, `fact`
= `nullptr` e `refresh()` com `qCDebug(FleetParameterControllerLog) << "not implemented";`. O construtor configura
`_refreshTimer` (single shot, `kRefreshDelayMs`, `timeout` ligado a `refresh`).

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

/// Makes the application forget every vehicle: disconnects every link and connects the links again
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
- **M2** O construtor de `FleetMessageModel` conecta `MultiVehicleManager::vehicleAdded` (chama `_vehicleAdded`) e
  `vehicleRemoved` (só emite `vehicleSummariesChanged()`). `_vehicleAdded` conecta `Vehicle::statusTextLogged` com
  `this` como contexto (o Qt desfaz a conexão quando o veículo é destruído) e emite `vehicleSummariesChanged()`.
- **M3** `_append`: entrada nova no topo (linha 0) com `QTime::currentTime()`. `plainText` = o texto sem tags
  (`QRegularExpression(QStringLiteral("<[^>]*>"))`) e com `&lt;` → `<`, `&gt;` → `>`, `&quot;` → `"`, `&#39;` → `'` e,
  por último, `&amp;` → `&`. Com mais de `kMaxMessages` entradas, a mais antiga sai. Inserção e remoção usam
  `beginInsertRows/beginRemoveRows`; toda mudança emite `countChanged()` e `vehicleSummariesChanged()`.
- **M4** `vehicleSummaries()`: ids = veículos conectados ∪ ids presentes nas entradas, em ordem crescente; para cada
  um, `QVariantMap{ {"vehicleId", id}, {"total", n}, {"warnings", n com severidade 4 ou 5}, {"errors", n com
  severidade ≤ 3} }`. `knownVehicleIds()` = os mesmos ids.
- **M5** `clearAll()`: `vehicle->clearMessages()` em todo veículo conectado; `beginResetModel`, esvazia as entradas,
  `endResetModel`; `countChanged()` e `vehicleSummariesChanged()`.
- **M6** `clearVehicle(id)`: se `MultiVehicleManager::getVehicleById(id)` existir, `clearMessages()` nele; tira as
  entradas desse id (`beginResetModel/endResetModel`); `countChanged()` e `vehicleSummariesChanged()`.
- **M7** `reset()`: esvazia as entradas (reset do modelo), emite `wasReset()`, `countChanged()` e
  `vehicleSummariesChanged()`, sem tocar nos veículos.
- **M8** Veículo removido: as entradas dele ficam (e o id continua em `vehicleSummaries()` enquanto houver entrada).
- **M9** `FleetMessageFilterModel`: `filterAcceptsRow` aceita a linha quando (`vehicleId == -1` ? o id da linha não está
  em `_hiddenVehicleIds` : o id da linha == `vehicleId`) e `severity <= maxSeverity` e (`textFilter` vazio ou
  `plainText.contains(textFilter, Qt::CaseInsensitive)`). Toda mudança de filtro usa a API de mudança de filtro do Qt
  6.12 (`beginFilterChange()`/`endFilterChange()`; se não existir no Qt instalado, `invalidateFilter()`).
  `setVehicleShown(id, false)` põe o id no conjunto, `true` tira; `showOnlyVehicle(id)` esconde todo id de
  `knownVehicleIds()` menos `id`; `showAllVehicles()` esvazia o conjunto; cada um emite `hiddenVehicleIdsChanged()` se
  o conjunto mudou. O construtor liga `rowsInserted`, `rowsRemoved`, `modelReset` e `layoutChanged` do próprio proxy a
  `countChanged()` e `wasReset` da fonte a `showAllVehicles()`.

Force arm (B3):

- **F1** `forceArmVehicles(ids)`: os ids são convertidos com `toUInt()`; os que não são de veículo conectado são
  ignorados. Sem nenhum veículo válido → `qCDebug(FleetCommandControllerLog) << "force arm: no vehicle chosen";` e
  retorna sem iniciar comando. Senão inicia `Command::ForceArm`. As regras G1–G6 do plano de 2026-11-23 continuam
  valendo (comando novo substitui o anterior sem `finished`, fotografia dos veículos, `busy`, `cancel()`,
  `vehicleStatus`, remoção), com a fotografia limitada aos veículos escolhidos: os outros não ganham entrada em
  `vehicleStatus`.
- **F2** Classificação dos escolhidos: `vehicle->armed()` → `Skipped` (`attempt = 0`); senão `Pending` com
  `attempt = 1`, `maxAttempts = 1`.
- **F3** Início por veículo: conectar `armedChanged` (armado → `Succeeded`), chamar `vehicle->forceArm()` **uma vez** e
  iniciar o timer de passo com `kForceArmTimeoutMs`.
- **F4** Tempo esgotado → `Failed` e
  `qCWarning(FleetCommandControllerLog) << "vehicle:" << id << "command:" << _activeCommand << "failed: not armed after" << kForceArmTimeoutMs << "ms"`.
- **F5** Um comando novo que substitui um ForceArm trata as entradas ForceArm `Pending` ou `Cancelled` como "arm já
  enviado" (mesma regra das entradas Takeoff nos passos Arm/Climb): LAND ALL/RTL ALL apertados durante o force arm
  alcançam esses veículos.
- **F6** `Vehicle::forceArm()` não muda (continua mandando o 2989 do ArduPilot).

Motivos de não armar (B3):

- **PR1** Em `Vehicle::_textMessageReceived`, dentro do `if (ardupilotPrearm || px4Prearm)`, depois do `return` de
  `healthAndArmingChecksSupported(componentid)` e **antes** do teste de repetição de 10 s: `_addPrearmReason(text);`
  (todo aviso entra, mesmo os que não são falados de novo).
- **PR2** `_addPrearmReason(text)`: motivo = `text` sem um `"PreArm:"` ou `"PreArm"` do começo, com `trimmed()`; vazio →
  retorna. Motivo novo vai para o fim de `_prearmReasons`. `_prearmReasonSeenMs[motivo] = agora` (ms desde a época),
  `_prearmReasonsTime = QDateTime::currentDateTime()`, inicia `_prearmReasonsTimer` se parado e emite
  `prearmReasonsChanged()`.
- **PR3** `_prearmReasonsTimer` (1000 ms, repetitivo; configurado e ligado a `_expirePrearmReasons` no construtor
  principal, junto do `_prearmErrorTimer`): tira os motivos vistos há mais de `_prearmReasonTimeoutMs`; se tirou algum,
  emite `prearmReasonsChanged()`; lista vazia → para o timer e `_prearmReasonsTime = QDateTime()`.
- **PR4** `armedChanged` com `true` → `_clearPrearmReasons()` (esvazia lista e mapa, zera o horário, para o timer e
  emite `prearmReasonsChanged()` se havia motivo).
- **PR5** `runPrearmChecks()`: `_clearPrearmReasons()` e
  `sendMavCommand(defaultComponentId(), MAV_CMD_RUN_PREARM_CHECKS, false /* showError */)`.
- **PR6** `MockLink.cc`: `MAV_CMD_RUN_PREARM_CHECKS` tratado no `switch` de `_handleCommandLong` e no `switch` do
  `COMMAND_INT` (o que começa com `MAV_CMD_DO_SET_ROI_LOCATION`): resultado `MAV_RESULT_ACCEPTED`; se o pre-arm do
  `SYS_STATUS` está habilitado e não passou (`setPrearmCheck(true, false)`), também
  `sendStatusTextMessage(MAV_SEVERITY_CRITICAL, QStringLiteral("PreArm: Mock check failed"))`.

Firmware (B3):

- **FW1** `APMFirmwarePlugin::fleetFirmwareSupported(vehicle)`: versão maior desconhecida
  (`Vehicle::versionNotSetValue`) → `true`; senão `major > 4 || (major == 4 && minor >= 7)`.
- **FW2** `APMFirmwarePlugin::fleetFirmwareName(vehicle)`, por `vehicle->vehicleClass()`: `VehicleClassMultiRotor` →
  `"ArduCopter"`; `VehicleClassFixedWing` ou `VehicleClassVTOL` → `"ArduPlane"`; `VehicleClassRoverBoat` →
  `"ArduRover"`; `VehicleClassSub` → `"ArduSub"`; outro → `vehicle->firmwareTypeString()` (`QStringLiteral`, sem
  tradução: são nomes de produto).
- **FW3** `Vehicle::firmwareLabel()`: nome = `_firmwarePlugin->fleetFirmwareName(this)`; versão maior desconhecida →
  nome; senão `QStringLiteral("%1 %2.%3.%4").arg(nome).arg(major).arg(minor).arg(patch)`. No construtor principal,
  `firmwareTypeChanged`, `firmwareVersionChanged` e `vehicleTypeChanged` são ligados a `firmwareLabelChanged` (sinal
  para sinal).

Parâmetros (B4):

- **P1** `prepare(sourceVehicle, sourceFact)`: cancela envios pendentes, apaga os alvos anteriores e cria um
  `FleetParameterTarget` por veículo conectado diferente de `sourceVehicle`, na ordem de
  `MultiVehicleManager::vehicles()`, com o fato e o motivo de `checkTarget`/`mismatchReason`. Todos com
  `selected = false`. Argumento nulo → lista vazia. Guarda `_sourceVehicle`, `_sourceFact` e `_sourceName`.
- **P2** Componente: `compId = (sourceFact->componentId() == sourceVehicle->defaultComponentId()) ?
  ParameterManager::defaultComponentId : sourceFact->componentId()`.
- **P3** `checkTarget`, nesta ordem: `firmwareType()` diferente → `DifferentAutopilot`; `vehicleClass()` diferente →
  `DifferentVehicleType`; `!parameterManager()->parametersReady()` → `ParametersNotLoaded`; `resolveParameterName(...)`
  vazio → `Missing`; fato do alvo `readOnly()` → `ReadOnly`; `unitsMismatchReason(sourceFact->rawUnits(),
  targetFact->rawUnits())` não vazio → `DifferentUnits`; senão `None`. `mismatchReason`: `DifferentAutopilot` →
  `tr("Different autopilot")`; `DifferentVehicleType` → `tr("Different vehicle type")`; `ParametersNotLoaded` →
  `tr("Parameters not loaded")`; `Missing` → `tr("Not on this vehicle")`; `ReadOnly` → `tr("Read-only on this
  vehicle")`; `DifferentUnits` → `unitsMismatchReason(...)`; `None` → `QString()`. Aplicável = `None`.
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
- **P10** `selectAllApplicable()`: `selected = applicable` em todos. `selectNone()`: `selected = false` em todos.
- **P11** `prepareAll(sourceVehicle, sourceFact)`: como P1, mas o 1º alvo é o próprio `sourceVehicle` com
  `sourceFact` (motivo `tr("Read-only on this vehicle")` se `sourceFact->readOnly()`, senão vazio) e todo alvo nasce
  com `selected = applicable`.
- **P12** `applyCookedText(text)`: sem `_sourceFact` → retorna `tr("No parameter")`;
  `_sourceFact->metaData()->convertAndValidateCooked(text, true, typed, error)` falhou → retorna `error` sem enviar
  nada; senão `applyRawValue(_sourceFact->metaData()->cookedTranslator()(typed))` (o tradutor de cozido para bruto;
  `rawTranslator()` faz o contrário, como em `FactMetaData::cookedDefaultValue()`) e retorna `QString()`.
- **P13** `selectedCount()` = alvos `selected && applicable`. `selectedCountChanged()` sai quando o `selectedChanged`
  de qualquer alvo dispara e depois de `prepare`, `prepareAll`, `selectAllApplicable` e `selectNone`.

Comparação (B6):

- **CP1** Linhas: `sourceVehicle->parameterManager()->parameterNames(ParameterManager::defaultComponentId)` que contêm
  `searchText` (sem diferenciar maiúsculas; vazio = todas), em ordem crescente. Sem veículo ou com parâmetros não
  carregados → nenhuma linha. `sourceValueText` no formato de P7.
- **CP2** Colunas: todo veículo de `MultiVehicleManager::vehicles()` menos o de origem, na ordem da lista;
  `label` = `tr("Vehicle %1").arg(id)`.
- **CP3** Célula, por `FleetParameterController::checkTarget(source, sourceFact, alvo, &targetFact)`:
  - `None` ou `ReadOnly` → comparável: `Same` se os valores brutos são iguais (tipos `float`/`double` de
    `FactMetaData`: `qFuzzyCompare(1.0 + a, 1.0 + b)`; outros: `rawValue() == rawValue()`), senão `Different`.
    `valueText` no formato de P7; `parameterName` = nome no alvo quando difere do da linha.
  - `DifferentUnits` → `NotComparable`, `valueText` no formato de P7 com as unidades do alvo, `note` =
    `tr("different units")`, `parameterName` como acima.
  - `Missing` → `note` = `tr("not on this vehicle")`; `ParametersNotLoaded` → `tr("not loaded")`;
    `DifferentAutopilot` → `tr("different autopilot")`; `DifferentVehicleType` → `tr("different vehicle type")`; os
    quatro com `NotComparable` e `valueText` vazio.
- **CP4** `onlyDifferences` → só linhas com ao menos uma célula `Different`.
- **CP5** `refresh()`: desfaz `_factConnections`, `beginResetModel`, refaz colunas e linhas, `endResetModel`; liga
  `rawValueChanged` de todo fato de origem e de alvo das linhas a `_scheduleRefresh()`; emite `columnsChanged()` se as
  colunas mudaram e `countChanged()`.
- **CP6** Chamam `_scheduleRefresh()` (reinicia o `_refreshTimer`): os três setters (quando mudam), `vehicleAdded` e
  `vehicleRemoved` do `MultiVehicleManager` (ligados no construtor) e `parametersReadyChanged` do `ParameterManager` de
  cada veículo (ligado ao refazer as colunas e ao trocar a origem).
- **CP7** `fact(row, vehicleId)`: linha fora do intervalo → `nullptr`; `vehicleId` da origem → `sourceFact` da linha;
  de uma coluna → o fato da célula se o estado não é `NotComparable`, senão `nullptr`; id desconhecido → `nullptr`.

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
- **R5** `MultiVehicleManager::instance()->clearVehicleAudioMutes()` e `fleetMessages()->reset()` (que, por M7/M9, faz
  todo filtro mostrar todos os veículos de novo).
- **R6** `setConnectionsAllowed()`; para cada configuração guardada sem link (`!config->link()`),
  `LinkManager::instance()->createConnectedLink(config)`; contar os `true`. Esvaziar `_reconnectConfigs`.
- **R7** `_restarting = false`, `restartingChanged()`, `restartFinished(n)` e
  `QGC::showAppMessage(tr("All vehicles forgotten. Vehicles that are still transmitting will show up again by themselves."))`;
  `qCDebug(FleetRestartControllerLog) << "links reconnected:" << n;`.
- **R8** Nunca bloquear o loop de eventos (nada de `processEvents` nem laço de espera). Nada é enviado aos veículos.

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

Ordem, de cima para baixo, com o painel expandido (o que já existe mantém o `objectName`):

1. Cabeçalho `fleetPanelHeader`: "Fleet (N)", `fleetArmedCountLabel`, "N lost", espaço, `fleetMuteAllButton`,
   `fleetMessagesButton`, `fleetPanelToggle`.
2. `fleetMixedFirmwareLabel`.
3. Lista `fleetVehicleList` (linhas abaixo).
4. `fleetSummary` e `fleetStopButton` (continuam acima dos botões: o painel cresce para cima e os botões não saem do
   lugar).
5. `RowLayout` `fleetRtlRow`: `fleetRtlAllButton` com `Layout.fillWidth`.
6. `RowLayout` `fleetTakeoffLandRow`: `fleetTakeoffAllButton` | `fleetLandAllButton`.
7. `RowLayout` `fleetForceArmRow`: `fleetForceArmAllButton` | `fleetRebootAllButton`.
8. `fleetResendRow` ("Send [N] times, every [X s]"), agora a última linha.

As linhas 5 a 8 ficam visíveis com o painel expandido, como hoje. Cores e textos dos botões que já existem não mudam.

| objectName | Onde | O que é |
| --- | --- | --- |
| `fleetArmedCountLabel` | cabeçalho, depois de "Fleet (N)" | `qsTr("%1 armed").arg(n)`, visível com n > 0 |
| `fleetMuteAllButton` | cabeçalho, antes do botão de mensagens | `QGCColoredImage` + `QGCMouseArea`; `property bool allMuted` (todos os veículos mudos); ícone `"/InstrumentValueIcons/volume-off.svg"` se `allMuted`, senão `"/InstrumentValueIcons/volume-up.svg"`; clique → `QGroundControl.multiVehicleManager.setAllVehiclesAudioMuted(!allMuted)` |
| `fleetMessagesButton` | cabeçalho, antes de `fleetPanelToggle` | `QGCColoredImage` `"/InstrumentValueIcons/chat-bubble-dots.svg"` + `QGCMouseArea`; clique → `mainWindow.showFleetMessages(-1)` |
| `fleetMixedFirmwareLabel` | logo abaixo do cabeçalho | `qsTr("Mixed firmware: check each vehicle before changing parameters")`, `qgcPal.warningText`, `wrapMode: Text.WordWrap`; visível com painel expandido e mais de um `firmwareLabel` distinto entre os veículos |
| `fleetForceArmAllButton` | linha 7, à esquerda | `qsTr("FORCE ARM ALL")`, `backgroundColor: qgcPal.colorRed`, `textColor: qgcPal.mapWidgetBorderLight`, `Layout.fillWidth`; `enabled` com ao menos um veículo desarmado; clique → `_confirmForceArm()` |

Linha do veículo (`fleetVehicleRow_<id>`; clicar na linha continua trocando o veículo ativo; clicar nas etiquetas e no
botão de som **não** troca), um `ColumnLayout`:

1. `RowLayout`: "Vehicle N" (negrito, já existe) e, à direita, o modo · armado (já existe).
2. `RowLayout`, fonte pequena:
   - `fleetLinkPill_<id>`: `Rectangle` arredondado com borda `qgcPal.groupBorder` e fundo transparente, contendo a
     bolinha `fleetLinkDot_<id>` (a que já existe, movida para cá) e `fleetLinkPillText_<id>`: `qsTr("Lost")` com
     comunicação perdida, senão `qsTr("Link")`.
   - `fleetArmableButton_<id>`: `Rectangle` arredondado + `QGCMouseArea`, contendo a bolinha `fleetArmableDot_<id>`
     (`property string armableStatus`, regra abaixo), o texto `fleetArmableText_<id>` (`armed` → `qsTr("Armed")`,
     `ready` → `qsTr("Ready")`, `notReady` → `qsTr("Not ready")`, `unknown` → `qsTr("Unknown")`) e a seta
     `QGCLabel { text: "▾" }`, girada 180° quando o balão está aberto para este veículo. Aberto: borda
     `qgcPal.colorRed` e fundo `qgcPal.colorRed` com `opacity` 0,18 (num `Rectangle` de fundo); fechado: borda
     `qgcPal.groupBorder`, fundo transparente. Clique → `armReasonPopup.openFor(vehicle, fleetArmableButton_<id>)`.
   - Espaço (`Item { Layout.fillWidth: true }`).
   - `fleetMuteButton_<id>`: `Rectangle` arredondado + `QGCMouseArea`, `property bool muted: vehicle.audioMuted`,
     com ícone (`volume-off.svg` mudo, `volume-up.svg` senão) e texto `qsTr("Muted")`/`qsTr("Sound")`. Mudo: fundo e
     borda `qgcPal.colorOrange`, texto e ícone `qgcPal.mapWidgetBorderDark`; senão fundo transparente, borda
     `qgcPal.groupBorder`, texto `qgcPal.text`. Clique → `vehicle.audioMuted = !vehicle.audioMuted`.
3. `RowLayout`, fonte pequena: `fleetLinkText_<id>` (já existe, texto igual ao de hoje), um `QGCLabel` "·" e
   `fleetFirmwareText_<id>` com `vehicle.firmwareLabel`, cor `qgcPal.warningText` se `!vehicle.fleetFirmwareSupported`,
   senão `qgcPal.textSecondary`; os textos cortam com `elide`.
4. `fleetIncompatibleText_<id>`: `QGCLabel` `qgcPal.warningText`, fonte pequena,
   `qsTr("Not compatible: needs ArduPilot 4.7 or newer")`, visível com `vehicle && !vehicle.fleetFirmwareSupported`.
5. `fleetCommandStatus_<id>` (já existe).

Regra da prontidão (função do painel, usada pela linha, pelo balão e pelo FORCE ARM):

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

Cor (função `_armableColor(status)` do painel): `armed`/`ready` → `qgcPal.colorGreen`; `notReady` →
`qgcPal.colorRed`; `unknown` → `qgcPal.colorGrey`.

Instância do balão no painel: `FleetArmReasonPopup { id: armReasonPopup; fontPointSize: root._fontPointSize;
armableStatus: vehicle ? root._armableStatus(vehicle) : "unknown"; statusColor: root._armableColor(armableStatus) }`.

FORCE ARM (`_confirmForceArm()`): monta uma linha por veículo de `_vehicles`, na ordem da lista, e chama
`confirmOverlay.show(steps, (ids) => fleetController.forceArmVehicles(ids))`. Cada linha é
`{ vehicleId, name: qsTr("Vehicle %1").arg(id), dotColor, now, nowColor, outcome, outcomeColor, outcomeBold,
selectable }`, decidida nesta ordem:

| Situação | `selectable` | `now` (`nowColor`) | `outcome` (`outcomeColor`, `outcomeBold`) |
| --- | --- | --- | --- |
| armado | `false` | `qsTr("Armed")` (`qgcPal.text`) | `qsTr("Skipped (already armed)")` (`qgcPal.textSecondary`, não) |
| comunicação perdida | `true` | `qsTr("Comm lost")` (`qgcPal.text`) | `qsTr("Sent once, may not arrive")` (`qgcPal.warningText`, sim) |
| `notReady` | `true` | `qsTr("Not ready: %1").arg(reasons.join(" · "))`, ou `qsTr("Not ready")` sem motivo (`qgcPal.errorText`) | `qsTr("Arm WITHOUT checks")` (`qgcPal.errorText`, sim) |
| `ready` | `true` | `qsTr("Ready")` (`qgcPal.text`) | `qsTr("Arm")` (`qgcPal.text`, sim) |
| `unknown` | `true` | `qsTr("Unknown")` (`qgcPal.text`) | `qsTr("Arm WITHOUT checks")` (`qgcPal.errorText`, sim) |

`dotColor` = cor da prontidão. Etapas:

| Etapa | `title` | `message` | `confirmText` | `accentColor` | extra |
| --- | --- | --- | --- | --- | --- |
| 1 | `qsTr("FORCE ARM VEHICLES")` | `qsTr("Choose the vehicles to arm WITHOUT their pre-arm safety checks. Their motors may start.")` | `qsTr("FORCE ARM %1")` | `qgcPal.colorRed` | `vehicles`: as linhas; `vehicleColumns: [qsTr("Arm"), qsTr("Vehicle"), qsTr("Now"), qsTr("FORCE ARM will")]`; `selectedCountText: qsTr("%1 of %2 disarmed vehicles selected")` |
| 2 | `qsTr("CONFIRM FORCE ARM")` | `qsTr("Second confirmation: force arm %1 vehicles now?")` | `qsTr("YES, FORCE ARM NOW")` | `qgcPal.colorRed` | — |

Status por veículo do ForceArm (`fleetCommandStatus_<id>`): `Pending` → `qsTr("Force arm: sent")`; `Succeeded` →
`qsTr("Force arm: armed")`; `Failed` → `qsTr("Force arm: failed")`; `Skipped` → `qsTr("Force arm: skipped (armed)")`;
`Cancelled` → `qsTr("Force arm: stopped")`. `_commandName()` devolve `qsTr("Force arm")` para `ForceArm` (resumo
`fleetSummary`).

Restart All: `Connections { target: FleetRestartController; function onRestartStarted() { ... } }` chama
`fleetController.cancel()`, `armReasonPopup.close()` e, se houver, `root.confirmOverlay.cancel()`.

### QML — aviso central com lista de veículos (`FleetConfirmOverlay.qml`; C1 implementa, D1 testa)

- Um passo pode ter, além de `title`, `message`, `confirmText` e `accentColor`: `vehicles` (linhas como acima),
  `vehicleColumns` (4 títulos) e `selectedCountText`. Os passos de LAND ALL e REBOOT ALL não mudam.
- `show(steps, onAccepted)`: se o passo 1 tem `vehicles`, a seleção começa com todo id `selectable`.
  `readonly property var selectedVehicleIds` = os ids marcados, na ordem das linhas. `onAccepted` recebe
  `selectedVehicleIds` como argumento (os callbacks atuais ignoram).
- Com seleção ativa (`selectedVehicleIds` vindo de um passo com `vehicles`), todo `%1` de `title`, `message` e
  `confirmText` de qualquer passo vira `selectedVehicleIds.length` (`String.arg`).
- Passo com `vehicles`: abaixo da mensagem, `GridLayout` `fleetConfirmVehicleList` com 4 colunas: os títulos de
  `vehicleColumns` (`qgcPal.textSecondary`) e, por linha, um `QGCCheckBox` `fleetConfirmVehicle_<id>` (só se
  `selectable`; senão `Item` vazio), bolinha `dotColor` + `name`, `now` em `nowColor` (quebra de linha) e `outcome` em
  `outcomeColor` (negrito se `outcomeBold`); linha não `selectable` com `opacity: 0.55`. Depois,
  `QGCLabel` `fleetConfirmSelectedCount` = `selectedCountText.arg(selecionados).arg(selecionáveis)`. O aceitar fica
  desabilitado com 0 selecionados. Largura do cartão: `Math.min(root.width * 0.9, ScreenTools.defaultFontPixelWidth *
  90)` com lista, a de hoje sem lista.

### QML — balão de motivo (`FleetArmReasonPopup.qml`, novo; C1 implementa, D1 testa)

- Raiz `Popup`, `objectName: "fleetArmReasonPopup"`, `closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside`,
  `parent` = o painel. Propriedades: `property var vehicle: null`, `property Item anchorItem: null`,
  `property real fontPointSize`, `property string armableStatus`, `property color statusColor`.
- `function openFor(vehicle, anchorItem)`: se já está aberto para o mesmo veículo, fecha; senão guarda os dois,
  posiciona e abre. Posição: `x = -width - ScreenTools.defaultFontPixelWidth` (à esquerda do painel); `y` alinha a seta
  com o centro de `anchorItem` (`anchorItem.mapToItem(parent, 0, anchorItem.height / 2).y - _arrowY`), limitado para o
  balão caber na janela (`parent.mapToItem(null, 0, 0)` dá o deslocamento do painel; margem de
  `ScreenTools.defaultFontPixelHeight`). Fecha quando `vehicle` vira `null` (veículo removido).
- Largura `ScreenTools.defaultFontPixelWidth * 42 * 1.5`. Fundo `qgcPal.window`, borda `qgcPal.groupBorder`, raio
  `ScreenTools.defaultFontPixelWidth / 2`; seta = `Rectangle` quadrado girado 45° na borda direita, na altura `_arrowY`.
  Todo texto com `font.pointSize: fontPointSize` (os secundários com 0,85 disso).
- Conteúdo (`ColumnLayout`):
  - `RowLayout`: bolinha `statusColor`; `fleetArmReasonTitle` em negrito: `armed` → `qsTr("Vehicle %1 · Armed")`,
    `ready` → `qsTr("Vehicle %1 · Ready to arm")`, `notReady` → `qsTr("Vehicle %1 · Not ready to arm")`, `unknown` →
    `qsTr("Vehicle %1 · Arming readiness unknown")`; `QGCButton` `fleetArmReasonClose` com texto `"✕"` → `close()`.
  - `fleetArmReasonBody` (`QGCLabel`, quebra de linha): `ready` → `qsTr("All pre-arm checks passed.")`; `armed` →
    `qsTr("The vehicle is armed.")`; `unknown` → `qsTr("No link to the vehicle.")` com comunicação perdida, senão
    `qsTr("Waiting for the vehicle's health report.")`; `notReady` sem motivo →
    `qsTr("The vehicle has not said why yet. Use Check again.")`; `notReady` com motivo → invisível.
  - `fleetArmReasonList`: `ColumnLayout` com `Repeater` sobre `vehicle.prearmReasons`, um `QGCLabel` `"• " + modelData`
    por motivo (quebra de linha); visível com `notReady` e motivos.
  - `fleetArmReasonAge`: `qsTr("Reported by the vehicle %1 s ago").arg(idade)`, `qgcPal.textSecondary`, visível com
    motivos; `idade = Math.max(0, Math.round((_nowMs - vehicle.prearmReasonsTime.getTime()) / 1000))`, com um `Timer` de
    1000 ms que atualiza `_nowMs = Date.now()` enquanto o balão está visível.
  - `RowLayout` com dois `QGCButton`: `fleetArmReasonCheckAgain` `qsTr("Check again")`, `enabled: !vehicle.armed` →
    `vehicle.runPrearmChecks()`; `fleetArmReasonMessages` `qsTr("Messages")` → `close()` e
    `mainWindow.showFleetMessages(vehicle.id)`.

### QML — janela de mensagens (`FleetMessagesWindow.qml`, novo; C2 implementa, D2 testa)

- Raiz `Window`, `objectName: "fleetMessagesWindow"`, `visible: false`,
  `title: qsTr("Vehicle Messages - %1").arg(QGroundControl.appName)`, `color: qgcPal.window`, largura inicial
  `ScreenTools.defaultFontPixelWidth * 110`, altura `ScreenTools.defaultFontPixelHeight * 32`, mínimos de metade disso.
  `QGCPalette { id: qgcPal }` dentro da janela.
- `property var hostWindow` (a janela principal; usada para centralizar). `property int maxSeverity: 7`,
  `property string textFilter: ""`. `readonly property var _messages: QGroundControl.multiVehicleManager.fleetMessages`.
  `FleetMessageFilterModel { id: listFilter; maxSeverity: root.maxSeverity; textFilter: root.textFilter }`.
- `function showForVehicle(vehicleId)`: `vehicleId >= 0` → aba "All messages" e `listFilter.showOnlyVehicle(vehicleId)`;
  restaura a geometria (regra abaixo); `show()`, `raise()`, `requestActivate()`.
- Barra de cima (vale para as duas abas), `RowLayout`: três `QGCButton` `checkable`, `autoExclusive`:
  `fleetMessagesSeverityAll` `qsTr("All")` (marcado de início) → `maxSeverity = 7`; `fleetMessagesSeverityWarnings`
  `qsTr("Warnings and errors")` → `5`; `fleetMessagesSeverityErrors` `qsTr("Errors")` → `3`; espaço;
  `QGCTextField` `fleetMessagesTextFilter` (`placeholderText: qsTr("Filter text")`, `onTextChanged: root.textFilter =
  text`); `QGCButton` `fleetMessagesClearAllButton` `qsTr("Clear all vehicles")` → `_messages.clearAll()`.
- Abas: `QGCGroupBox` com dois `QGCGroupBoxTab` (o mesmo mecanismo da tela de parâmetros e do `MainStatusIndicator`),
  `buttonObjectName` `fleetMessagesTabList` (título `qsTr("All messages")`) e `fleetMessagesTabColumns` (título
  `qsTr("By vehicle")`). A aba escolhida é salva em `FleetMessagesWindowTab` (`"0"`/`"1"`) ao mudar e restaurada ao
  criar a janela.
- Estado de um veículo (função da janela, usada nas duas abas): veículo de
  `QGroundControl.multiVehicleManager.getVehicleById(id)`; `null` → `qsTr("Disconnected")` e cor `qgcPal.colorGrey`;
  comunicação perdida → `qsTr("Comm lost")` e `qgcPal.colorGrey`; armado → `qsTr("Armed")` e `qgcPal.colorGreen`;
  `readiness.canArm` → `qsTr("Ready")` e `qgcPal.colorGreen`; status `NotReady` → `qsTr("Not ready")` e
  `qgcPal.colorRed`; senão `qsTr("Unknown")` e `qgcPal.colorGrey`.
- Aba "All messages": `RowLayout` com
  - à esquerda (largura `ScreenTools.defaultFontPixelWidth * 32`): `QGCLabel` `qsTr("VEHICLES")`
    (`qgcPal.textSecondary`); `Repeater` sobre `_messages.vehicleSummaries`, um item `fleetMessagesVehicle_<id>` por
    mapa: `QGCCheckBox` `fleetMessagesFilter_<id>` (`checked: listFilter.hiddenVehicleIds.indexOf(id) < 0`,
    `onClicked: listFilter.setVehicleShown(id, checked)`), bolinha na cor do estado, `qsTr("Vehicle %1")` em negrito e,
    embaixo, `qsTr("%1 · %2 messages").arg(estado).arg(total)` (`qgcPal.textSecondary`), selo `fleetMessagesErrors_<id>`
    (fundo `qgcPal.colorRed`, número de `errors`, visível com `errors > 0`), selo `fleetMessagesWarnings_<id>` (fundo
    `qgcPal.colorOrange`, número de `warnings`, visível com `warnings > 0`) e `QGCButton` pequeno
    `fleetMessagesOnly_<id>` `qsTr("Only")` → `listFilter.showOnlyVehicle(id)`; no fim, `QGCButton`
    `fleetMessagesShowAllButton` `qsTr("Show all")` → `listFilter.showAllVehicles()`;
  - à direita: `ListView` `fleetMessagesList` (`model: listFilter`, `clip: true`, rolagem). Delegate: `RowLayout` com
    `time` (`qgcPal.textSecondary`), `qsTr("V%1").arg(vehicleId)` em negrito e `text` com
    `textFormat: Text.StyledText`, `wrapMode: Text.WordWrap`, `Layout.fillWidth`. Cor do texto pela `severity`: ≤ 3 →
    `qgcPal.errorText`; 4 e 5 → `qgcPal.warningText`; senão `qgcPal.textPrimary`.
    `onLinkActivated: (link) => { if (!link.startsWith("param://")) Qt.openUrlExternally(link) }`.
    `QGCLabel` `fleetMessagesEmptyLabel` `qsTr("No messages")`, visível com `listFilter.count === 0`.
- Aba "By vehicle": `QGCFlickable` horizontal `fleetMessagesColumns` com um `RowLayout`; `Repeater` sobre
  `_messages.vehicleSummaries`, uma coluna `fleetMessagesColumn_<id>` por mapa, largura
  `Math.max(ScreenTools.defaultFontPixelWidth * 32, (largura visível - espaços) / quantidade)`, fundo
  `qgcPal.windowShade`: cabeçalho com bolinha na cor do estado, `qsTr("Vehicle %1")` em negrito, embaixo o
  `firmwareLabel` do veículo (vazio se desconectado), e `QGCButton` pequeno `fleetMessagesColumnClear_<id>`
  `qsTr("Clear")` → `_messages.clearVehicle(id)`; abaixo, `ListView` `fleetMessagesColumnList_<id>` com
  `FleetMessageFilterModel { vehicleId: id; maxSeverity: root.maxSeverity; textFilter: root.textFilter }` e delegate
  com `time` e `text` (mesmas cores e links da outra aba). Sem nenhum veículo: `QGCLabel`
  `fleetMessagesNoVehiclesLabel` `qsTr("No vehicles")`.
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
  na visibilidade (assim continuam aparecendo exatamente quando aparecem hoje). Botões novos, `small: true`, à
  esquerda (antes do `Item` que empurra os atuais para a direita): `vehicleMessagesAllVehiclesButton`
  `qsTr("All vehicles…")` → `mainWindow.closeIndicatorDrawer(); mainWindow.showFleetMessages(-1)`;
  `vehicleMessagesClearAllVehiclesButton` `qsTr("Clear all vehicles")`, visível com
  `QGroundControl.multiVehicleManager.vehicles.count > 1` →
  `QGroundControl.multiVehicleManager.fleetMessages.clearAll(); mainWindow.closeIndicatorDrawer()`.

### QML — Restart All (C3 implementa, D2 testa)

- `MainWindow.qml`: `QGCPopupDialogFactory { id: restartAllDialogFactory; dialogComponent: restartAllDialogComponent }`,
  `Component { id: restartAllDialogComponent; RestartAllDialog { } }` e
  `function showRestartAllDialog() { restartAllDialogFactory.open() }`, ao lado de `showFleetMessages` (o diálogo
  nasce na janela principal, não no menu, que fecha e seria destruído).
- `SelectViewDropdown.qml`, novo `SubMenuButton` logo depois de `closeButton`: `objectName: "toolbar_restartAll"`, texto
  `qsTr("Restart All")`, `imageResource: "/InstrumentValueIcons/reload.svg"`, `enabled: !FleetRestartController.restarting`.
  Clique: `mainWindow.closeIndicatorDrawer()` e `mainWindow.showRestartAllDialog()`.
- `src/Toolbar/RestartAllDialog.qml` (novo): `QGCPopupDialog`, `objectName: "restartAllDialog"`,
  `title: qsTr("Restart All")`, `buttons: Dialog.Ok | Dialog.Cancel`, `onAccepted: FleetRestartController.restartAll()`.
  Na abertura, conta os veículos (`n`) e os armados (lista de ids) de `QGroundControl.multiVehicleManager.vehicles`.
  Conteúdo, `ColumnLayout` com largura `ScreenTools.defaultFontPixelWidth * 60`:
  - negrito: `qsTr("Start fresh, as if you had just opened the program.")`;
  - `RowLayout` com duas colunas: `qsTr("Forgets")` em negrito e, embaixo, `qsTr("• the %1 vehicles in the list").arg(n)`,
    `qsTr("• their messages and speech mutes")`, `qsTr("• fleet command status and the vehicle tracks on the map")`;
    `qsTr("Keeps")` em negrito e `qsTr("• settings and saved links")`, `qsTr("• plans")`, `qsTr("• maps and video")`;
  - `qsTr("Nothing is sent to the vehicles. The ones still transmitting show up again by themselves in a few seconds, as new vehicles.")`;
  - `qgcPal.textSecondary`: `qsTr("The telemetry log so far is closed and saved, as when you close the program.")`;
  - `QGCLabel` `restartAllArmedWarning`, `qgcPal.errorText`, visível com armados: 1 armado →
    `qsTr("Vehicle %1 is ARMED: for a few seconds it does not hear this ground station, as if you closed the program.").arg(id)`;
    mais de 1 → `qsTr("%1 vehicles are ARMED: for a few seconds they do not hear this ground station, as if you closed the program.").arg(quantidade)`.
  Importar `QtQuick.Dialogs` (por `Dialog.Ok`).

### QML — parâmetros (C4 implementa, D2 testa)

- `ParameterEditor.qml`: raiz com `objectName: "parameterEditor"` e `readonly property int vehicleId: controller.vehicle
  ? controller.vehicle.id : -1`. Duas instâncias: `FleetParameterController { id: fleetParameterController }` (diálogo
  de edição) e `FleetParameterController { id: fleetSetOnAllController }` ("Set on all"), para um não cancelar os
  envios do outro. O campo de busca ganha `objectName: "parameterEditor_searchField"`.
- Cabeçalho, antes do campo de busca: `QGCLabel` `qsTr("Vehicle")` e `QGCComboBox` `parameterEditor_vehicleCombo`,
  visíveis com `QGroundControl.multiVehicleManager.vehicles.count > 1`; modelo = lista JS
  `qsTr("Vehicle %1 · %2").arg(v.id).arg(v.firmwareLabel)` na ordem de `vehicles`, refeita quando `vehicles.count` muda;
  `currentIndex` = índice do veículo de `controller.vehicle`; `onActivated: (index) =>
  QGroundControl.multiVehicleManager.activeVehicle = QGroundControl.multiVehicleManager.vehicles.get(index)`.
- Funções: `_openEditorFor(vehicle, paramFact)`: `_editorDialogFact = paramFact`,
  `fleetParameterController.prepare(vehicle, paramFact)`, `editorDialogFactory.open()`. `_openEditor(paramFact)` =
  `_openEditorFor(controller.vehicle, paramFact)`; o clique na linha da tabela passa a chamar `_openEditor(fact)`.
  `editParameter(paramName)`: `const paramFact = controller.getParameterFact(-1, paramName, false)`; nulo →
  `return false`; senão `_openEditor(paramFact)` e `return true`. `openSetOnAll(paramFact)`:
  `setOnAllDialogFactory.open({ fact: paramFact, sourceVehicle: controller.vehicle, fleetController:
  fleetSetOnAllController })`, com `QGCPopupDialogFactory { id: setOnAllDialogFactory }` e um `Component` com
  `FleetSetOnAllDialog { }`.
- `editorDialogComponent` passa `fleetParameterController: fleetParameterController` ao `ParameterEditorDialog`.
- Abas: depois de "Favorites", `QGCGroupBoxTab { title: qsTr("Compare vehicles"); buttonObjectName:
  "parameterEditor_compareTab"; tabVisible: QGroundControl.multiVehicleManager.vehicles.count > 1 }`. Em
  `onCurrentIndexChanged`, além do que já existe: `_compareMode = (currentIndex === 3)`. Com `_compareMode`, a lista de
  grupos e a tabela ficam invisíveis e aparece `FleetParameterCompare { anchors.fill: parent; sourceVehicle:
  controller.vehicle; searchText: searchText.displayText; editor: root }`. Se os veículos caírem para 1 com essa aba
  aberta, voltar para a aba 0 (conferir que o `currentIndex` do `QGCGroupBox` aceita escrita).
- `src/QmlControls/FleetParameterCompare.qml` (novo): `Item`, `objectName: "parameterEditor_compare"`; propriedades
  `sourceVehicle`, `searchText`, `editor`;
  `FleetParameterCompareModel { id: compareModel; sourceVehicle: root.sourceVehicle; searchText: root.searchText;
  onlyDifferences: onlyDifferencesCheck.checked }`.
  - Linha de cima: `QGCCheckBox` `parameterEditor_compareOnlyDifferences` `qsTr("Only differences")` e
    `QGCLabel` `qgcPal.textSecondary`
    `qsTr("Orange: differs from Vehicle %1. Click a value to edit it on that vehicle.").arg(sourceVehicle.id)`.
  - Cabeçalho da tabela: `qsTr("Name")`, `qsTr("Vehicle %1 (this)").arg(sourceVehicle.id)` e um título por item de
    `compareModel.columns` (`modelData.label`). Larguras: nome `ScreenTools.defaultFontPixelWidth * 22`, cada valor
    `* 16`, o botão no fim.
  - `ListView` `parameterEditor_compareList` (`model: compareModel`); delegate `RowLayout`: `name` em negrito;
    célula do veículo da tela (`sourceValue`; clique → `editor._openEditorFor(sourceVehicle, compareModel.fact(index,
    sourceVehicle.id))`); `Repeater` sobre `cells`, uma célula `parameterEditor_compareCell_<name>_<vehicleId>` por
    mapa, com `property int cellState: modelData.state`: texto `valueText` (+ `" · " + note` com `note`) e, embaixo,
    `qsTr("as %1").arg(parameterName)` em fonte pequena `qgcPal.textSecondary` quando `parameterName` não é vazio;
    `Different` → fundo `qgcPal.colorOrange` com `opacity` 0,22 (num `Rectangle` de fundo) e texto em negrito
    `qgcPal.warningText`; `NotComparable` → texto `qgcPal.textSecondary` em itálico; `Same` → normal. Clique numa célula
    que não é `NotComparable` →
    `editor._openEditorFor(QGroundControl.multiVehicleManager.getVehicleById(vehicleId), compareModel.fact(index, vehicleId))`.
    No fim da linha, `QGCButton` pequeno `parameterEditor_setOnAll_<name>` `qsTr("Set on all…")` →
    `editor.openSetOnAll(compareModel.fact(index, sourceVehicle.id))`.
  - `QGCLabel` `qsTr("No parameters match")`, visível com `compareModel.count === 0`.
- `src/QmlControls/FleetSetOnAllDialog.qml` (novo): `QGCPopupDialog`, `objectName: "parameterEditor_setOnAllDialog"`,
  `title: qsTr("Set %1 on all vehicles").arg(fact.name)`, `buttons: Dialog.Save | Dialog.Cancel`; propriedades `fact`,
  `sourceVehicle`, `fleetController`; `Component.onCompleted: fleetController.prepareAll(sourceVehicle, fact)`;
  `acceptButtonEnabled: fleetController.selectedCount > 0`. Conteúdo:
  - `QGCLabel` com `fact.shortDescription` (quebra de linha);
  - `RowLayout`: `QGCTextField` `parameterEditor_setOnAllValue` (texto inicial `fact.valueString`, largura
    `ScreenTools.defaultFontPixelWidth * 14`), `QGCLabel` com `fact.units`, espaço e `QGCLabel` `qgcPal.textSecondary`
    `qsTr("Min %1 · Max %2 · Default %3").arg(fact.minString).arg(fact.maxString).arg(fact.defaultValueString)`;
  - `QGCLabel` `parameterEditor_setOnAllError` `qgcPal.errorText`, visível com texto;
  - caixa: `qsTr("Vehicles")` em negrito e `QGCButton` pequeno `parameterEditor_setOnAllSelectNone`
    `qsTr("Select none")` → `fleetController.selectNone()`; `Repeater` sobre `fleetController.targets`, cada item um
    `RowLayout` com `QGCCheckBox` `parameterEditor_setOnAllTarget_<vehicleId>` (texto `object.vehicleLabel`,
    `enabled: object.applicable`, `checked: object.selected`, `onClicked: object.selected = checked`) e `QGCLabel`
    `parameterEditor_setOnAllInfo_<vehicleId>`: aplicável → `qsTr("now %1 → %2").arg(object.valueText).arg(<texto do
    campo> + (fact.units ? " " + fact.units : ""))`, mais `qsTr(" (as %1)").arg(object.parameterName)` quando o nome
    difere de `fact.name`; não aplicável → `object.reason` em `qgcPal.warningText`;
  - `QGCLabel` `parameterEditor_setOnAllCount` `qsTr("Saves on %1 vehicles").arg(fleetController.selectedCount)`;
  - o mesmo aviso "Warning: Modifying values while vehicle is in flight…" do diálogo de edição.
  - `onAccepted`: `const error = fleetController.applyCookedText(<texto do campo>)`; com erro →
    `parameterEditor_setOnAllError.text = error` e `preventClose = true`.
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
- `onAccepted` do `ParameterEditorDialog`: guardar se o valor do fato foi aceito (os três ramos atuais; o ramo do texto
  só quando `errorString === ""`) e, nesse caso, com `_showFleet`, chamar
  `fleetParameterController.applyRawValue(fact.rawValue)` depois de atualizar o fato. Com erro de validação, nada vai
  para os outros veículos.
- `VehicleConfigView.qml`: `property bool _parametersPanelPending: false`. Em `onParameterReadyVehicleAvailableChanged`:
  se `!parametersReady && _selectedSpecial === "parameters"` → `_parametersPanelPending = true` e segue para o
  `_showSummaryPanel()` de hoje; se `parametersReady && _parametersPanelPending` → `_parametersPanelPending = false`,
  `showParametersPanel()` e `return` (sem cair no `_showSummaryPanel()`). `showPanel`, `showSummaryPanel` (a pública) e
  `_navigateToComponent` zeram `_parametersPanelPending`.
- Listas `QML_FILES`: `src/QmlControls/CMakeLists.txt` ganha `FleetParameterCompare.qml` e `FleetSetOnAllDialog.qml` em
  ordem alfabética; `src/Toolbar/CMakeLists.txt` ganha `RestartAllDialog.qml` em ordem alfabética; `src/FlyView/CMakeLists.txt`
  ganha `FleetArmReasonPopup.qml` e `FleetMessagesWindow.qml` logo depois de `FleetConfirmOverlay.qml`.

---

## Onda 0 — coordenador

### Task 0: Branch e worktrees

- [ ] **Step 1: Conferir o plano no master** — `git -C C:\gits\qgroundcontrol log -1 --format=%s master` deve ser
  `docs: plan the fleet tlog copy and SBC-recorded bin logs`. Se não for, parar e perguntar ao usuário.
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

- Modify: `src/Vehicle/Vehicle.h`, `src/Vehicle/Vehicle.cc`, `src/FirmwarePlugin/FirmwarePlugin.h`,
  `src/FirmwarePlugin/FirmwarePlugin.cc`, `src/Vehicle/MultiVehicleManager.h`, `src/Vehicle/MultiVehicleManager.cc`,
  `src/Vehicle/FleetCommandController.h`, `src/Vehicle/FleetCommandController.cc`, `src/Vehicle/CMakeLists.txt`,
  `src/QmlControls/CMakeLists.txt`
- Create: `src/Vehicle/FleetMessageModel.h`, `src/Vehicle/FleetMessageModel.cc`, `src/Vehicle/FleetMessageFilterModel.h`,
  `src/Vehicle/FleetMessageFilterModel.cc`, `src/Vehicle/FleetRestartController.h`,
  `src/Vehicle/FleetRestartController.cc`, `src/QmlControls/FleetParameterController.h`,
  `src/QmlControls/FleetParameterController.cc`, `src/QmlControls/FleetParameterCompareModel.h`,
  `src/QmlControls/FleetParameterCompareModel.cc`

**Interfaces:**

- Produces: tudo da seção "Contrato — C++". Em QML: `vehicle.{audioMuted, firmwareLabel, fleetFirmwareSupported,
  prearmReasons, prearmReasonsTime, runPrearmChecks()}`, `QGroundControl.multiVehicleManager.{fleetMessages,
  vehicleAudioMuted(), setVehicleAudioMuted(), setAllVehiclesAudioMuted()}`, `FleetMessageModel.{vehicleSummaries,
  clearAll(), clearVehicle()}`, `FleetMessageFilterModel`, `FleetCommandController.Command.ForceArm`,
  `forceArmVehicles()`, `FleetParameterController` (com `prepareAll`, `selectNone`, `applyCookedText`,
  `selectedCount`), `FleetParameterTarget.ApplyState`, `FleetParameterCompareModel` (com `CellState`), singleton
  `FleetRestartController`.

- [ ] **Step 1: Vehicle** — aplicar "Contrato — `Vehicle`" (header e os corpos da Onda 0).
- [ ] **Step 2: FirmwarePlugin** — aplicar "Contrato — `FirmwarePlugin`".
- [ ] **Step 3: MultiVehicleManager** — aplicar "Contrato — `MultiVehicleManager`" (criação de `_fleetMessages` no
  construtor + stubs).
- [ ] **Step 4: FleetCommandController** — aplicar "Contrato — `FleetCommandController`" (sem mexer na seção `private:`).
- [ ] **Step 5: Classes novas** — criar os dez arquivos com os headers do Contrato e os `.cc` de stub descritos lá.
- [ ] **Step 6: CMake** — em `src/Vehicle/CMakeLists.txt`, `FleetMessageFilterModel.cc`/`.h`, `FleetMessageModel.cc`/`.h`
  e `FleetRestartController.cc`/`.h` logo depois de `FleetCommandController.h`; em `src/QmlControls/CMakeLists.txt`,
  `FleetParameterCompareModel.cc`/`.h` e `FleetParameterController.cc`/`.h` na lista do `target_sources`, em ordem
  alfabética.
- [ ] **Step 7: Build** — PS-ENV + `cmake --build C:\gits\qgroundcontrol\build\Windows` (background). Esperado: código
  0.
- [ ] **Step 8: Lint** — LINT-ENV + prek nos 20 arquivos da task. Esperado: `Passed`/`Skipped`.
- [ ] **Step 9: Commit** — `git add` dos 20 arquivos; mensagem `feat(fleet): add the multi-vehicle fleet interfaces`.
- [ ] **Step 10:** executar Task 0, Step 4.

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
- Produces: regras A1–A5; base de teste `FleetTestBase`, usada por B2–B6:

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
  //   ArduCopter v1 e ArduCopter v2; QSignalSpy spy(v1, &Vehicle::audioMutedChanged)
  //   v1->setAudioMuted(true): v1->audioMuted(); !v2->audioMuted(); spy.count() == 1
  //   MultiVehicleManager::instance()->vehicleAudioMuted(v1->id())
  //   v1->setAudioMuted(true) de novo: spy.count() continua 1
  void _testMutedVehicleIsSilent();
  //   ArduCopter v1 (mudo) e ArduCopter v2; n1 = v1->spokenTextsForTest().size()
  //   v1->setFlightMode(v1->rtlFlightMode()); v2->setFlightMode(v2->rtlFlightMode())
  //   QTRY algum texto de v2->spokenTextsForTest() contém "flight mode" (TestTimeout::longMs())
  //   QTRY v1->flightMode() == v1->rtlFlightMode(); v1->spokenTextsForTest().size() == n1
  void _testMutedVehicleLinkLossIsSilent();
  //   ArduCopter v1 (mudo) e ArduCopter v2; _setCommLost(v1, true); _setCommLost(v2, true)
  //   QTRY v1->vehicleLinkManager()->communicationLost() && v2->vehicleLinkManager()->communicationLost() (longMs)
  //   algum texto de v2 contém "communication lost"; nenhum texto de v1 contém "communication lost"
  void _testMuteAllAndClear();
  //   ArduCopter v1 e v2; setAllVehiclesAudioMuted(true) → os dois mudos; setAllVehiclesAudioMuted(false) → nenhum
  //   v1->setAudioMuted(true); QSignalSpy spy(v1, ...); clearVehicleAudioMutes() → !v1->audioMuted(),
  //   spy.count() == 1 com argumento false
  void _testMuteKeptForIdAndNotForNewVehicles();   // Review Focus 5
  //   sem veículo: setVehicleAudioMuted(250, true) → vehicleAudioMuted(250) (o mudo é por id, com ou sem veículo)
  //   ArduCopter v1; setAllVehiclesAudioMuted(true); ArduCopter v2 conectado depois → !v2->audioMuted()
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

### Task B2 (agente B): mensagens de todos os veículos e filtros

**Files:**

- Modify: `src/Vehicle/FleetMessageModel.cc`, `src/Vehicle/FleetMessageFilterModel.cc` (e privados dos `.h`, se
  precisar), `src/Vehicle/Vehicle.cc` (dois `emit statusTextLogged`), `test/Vehicle/CMakeLists.txt`
- Create: `test/Vehicle/FleetMessageModelTest.h`, `test/Vehicle/FleetMessageModelTest.cc`

**Interfaces:**

- Consumes: `FleetTestBase`; `MockLink::sendStatusTextMessage(uint8_t severity, const QString& text)`;
  `Vehicle::formattedMessages()`.
- Produces: regras M1–M9.

Em todo teste: conectar os veículos (ArduCopter), depois `model->reset()` (as contagens valem a partir daí);
`model = MultiVehicleManager::instance()->fleetMessages()`. Ler linhas com
`model->data(model->index(row, 0), FleetMessageModel::TextRole)` etc. Filtros: `FleetMessageFilterModel f;` local (a
fonte é a lista da frota).

- [ ] **Step 1: Escrever os testes** (`FleetMessageModelTest : public FleetTestBase`)

  ```cpp
  void _testCollectsNewestFirst();
  //   v1 e v2; _link(v1)->sendStatusTextMessage(MAV_SEVERITY_WARNING, "fleet one"); QTRY count == 1
  //   _link(v2)->sendStatusTextMessage(MAV_SEVERITY_ERROR, "fleet two"); QTRY count == 2
  //   linha 0: vehicleId == v2->id(), severity == MAV_SEVERITY_ERROR, text == "fleet two"; linha 1: v1, "fleet one"
  //   time da linha 0 casa com QRegularExpression("^\\d{2}:\\d{2}:\\d{2}$")
  void _testVehicleSummaries();
  //   v1 e v2; v1: WARNING "w1", ERROR "e1", INFO "i1"; QTRY count == 3
  //   vehicleSummaries() tem 2 mapas, ids crescentes: v1 {total 3, warnings 1, errors 1}; v2 {total 0, warnings 0,
  //   errors 0}; knownVehicleIds() == {v1, v2} (ordem crescente)
  void _testFilterByVehicle();
  //   1 mensagem de v1 e 1 de v2; FleetMessageFilterModel f; QSignalSpy de hiddenVehicleIdsChanged
  //   f.setVehicleShown(v1, false): f.count() == 1 (de v2); f.hiddenVehicleIds() == {v1}; spy 1
  //   f.showOnlyVehicle(v1): f.count() == 1 (de v1); f.showAllVehicles(): f.count() == 2, hiddenVehicleIds() vazio
  //   f.setVehicleShown(v2, false); f.setVehicleId(v2): f.count() == 1 (de v2: vehicleId ignora os escondidos)
  void _testFilterBySeverityAndText();
  //   v1: ERROR "Compass bad", WARNING "GPS glitch", INFO "EKF ok"; FleetMessageFilterModel f
  //   f.setMaxSeverity(5): count 2; f.setMaxSeverity(3): count 1 ("Compass bad"); f.setMaxSeverity(7): count 3
  //   f.setTextFilter("gps"): count 1 ("GPS glitch"); f.setTextFilter(""): count 3
  void _testFilterByTextUsesPlainText();   // Review Focus 5
  //   v1: WARNING "a < b & c"; FleetMessageFilterModel f
  //   f.setTextFilter("a < b & c"): count 1; f.setTextFilter("&lt;"): count 0; f.setTextFilter("&amp;"): count 0
  void _testClearAllClearsVehicles();
  //   1 mensagem de v1 e 1 de v2; QVERIFY(!v1->formattedMessages().isEmpty()); clearAll(): count 0;
  //   v1->formattedMessages() e v2->formattedMessages() vazios
  void _testClearVehicleClearsOnlyThatVehicle();
  //   1 mensagem de v1 e 1 de v2; clearVehicle(v1->id()): count 1, linha 0 de v2; v1->formattedMessages() vazio;
  //   v2->formattedMessages() não vazio; QSignalSpy de vehicleSummariesChanged recebeu ≥ 1
  void _testResetKeepsVehicleListsAndShowsAll();
  //   1 mensagem de v1; FleetMessageFilterModel f; f.setVehicleShown(v2->id(), false); reset(): count 0;
  //   f.hiddenVehicleIds() vazio; v1->formattedMessages() não vazio
  void _testHtmlIsEscaped();   // Review Focus 5
  //   _link(v1)->sendStatusTextMessage(MAV_SEVERITY_WARNING, "<b>x</b> & y"); QTRY count == 1
  //   text da linha 0 == "&lt;b&gt;x&lt;/b&gt; &amp; y"; plainText da linha 0 == "<b>x</b> & y"
  void _testKeepsMessagesOfRemovedVehicle();
  //   v1 e v2; 1 mensagem de v1; _link(v1)->disconnect(); QTRY vehicles()->count() == 1; count continua 1;
  //   knownVehicleIds() ainda contém v1->id()
  void _testCapsAtMaxMessages();
  //   sem veículos: appendForTest(7, MAV_SEVERITY_INFO, "m1") ... "m2001" (2001 chamadas, em ordem)
  //   count == kMaxMessages; text da linha 0 == "m2001"; text da última linha == "m2"
  ```

  Registrar: `UT_REGISTER_TEST(FleetMessageModelTest, TestLabel::Integration, TestLabel::Vehicle)` no `.cc`; em
  `test/Vehicle/CMakeLists.txt`, os dois arquivos no `target_sources` (ordem alfabética) e
  `add_qgc_test(FleetMessageModelTest LABELS Integration Vehicle)` junto dos outros.

- [ ] **Step 2: Build e ver falhar** — comandos do B1, Step 2, com `-R FleetMessageModelTest`. Esperado: compila;
  falham.
- [ ] **Step 3: Implementar M1–M9** — os dois `emit` em `Vehicle.cc`, o modelo e o filtro.
- [ ] **Step 4: Ver passar** — Esperado: PASS. Regressão: `-R "FleetMessageModelTest|VehicleAudioMuteTest|StatusText"`
  → PASS.
- [ ] **Step 5: Lint e commit** — mensagem `feat(fleet): collect and filter the messages of every vehicle`.

### Task B3 (agente B): FORCE ARM escolhido, motivos de não armar e firmware 4.7+

**Files:**

- Modify: `src/FirmwarePlugin/APM/APMFirmwarePlugin.h` e `.cc`, `src/Vehicle/Vehicle.cc` (motivos, `runPrearmChecks`,
  `firmwareLabel`, construtor), `src/Vehicle/FleetCommandController.h` (privado) e `.cc`,
  `src/Comms/MockLink/MockLink.cc`, `test/Vehicle/FleetCommandControllerTest.h` e `.cc`, `test/Vehicle/CMakeLists.txt`
- Create: `test/Vehicle/VehiclePrearmReasonsTest.h`, `test/Vehicle/VehiclePrearmReasonsTest.cc`

**Interfaces:**

- Consumes: Contrato; `Vehicle::{forceArm, armedChanged, setFirmwareVersion, sendMavCommand}`;
  `MockLink::{setPrearmCheck, sendStatusTextMessage, receivedMavCommandCount, clearReceivedMavCommandCounts}`.
- Produces: regras F1–F6, PR1–PR6 e FW1–FW3; overrides `APMFirmwarePlugin::fleetFirmwareSupported` e
  `fleetFirmwareName` (públicos, perto dos outros overrides que recebem `const Vehicle*`).

Nos testes com link mudo, o force arm não é respondido: chamar `_ignoreUnansweredCommandNoise()` e também
`ignoreLogMessage("Vehicle.MavCommandQueue", QtWarningMsg, QRegularExpression("Giving up sending command after max retries: MAV_CMD_COMPONENT_ARM_DISARM"))`
e `ignoreLogMessage("API.QGCApplication.AppMessage", QtDebugMsg, QRegularExpression("Vehicle did not respond to command"))`.
Se aparecer outra mensagem não prevista, tratar com o texto exato e anotar no relatório. Todos os testes desta task com
ArduCopter e `QSKIP` sem ArduPilot (os helpers de `FleetCommandControllerTest` conectam ArduPilot pelo autopiloto que
recebem; se não houver, usar o mesmo caminho de `FleetTestBase::_connectVehicle`).

- [ ] **Step 1: Escrever os testes**

  Em `FleetCommandControllerTest` (declarar em `private slots:` do `.h`, depois de `_testRebootFailsWithoutAck`):

  ```cpp
  void _testForceArmChosenVehicles();
  //   ArduCopter a (armado), b e c (desarmados); clearReceivedMavCommandCounts() nos três; QSignalSpy finished
  //   forceArmVehicles({a->id(), b->id()}); activeCommand == ForceArm
  //   a: Skipped, attempt 0; b: QTRY Succeeded (kForceArmTimeoutMs + TestTimeout::shortMs()), b->armed()
  //   c: sem entrada em vehicleStatus(); !c->armed()
  //   COMPONENT_ARM_DISARM: 1 no link de b, 0 nos de a e c; !busy(); finished 1x com Command::ForceArm
  void _testForceArmWithoutChosenVehicleDoesNothing();
  //   ArduCopter desarmado; forceArmVehicles({}): activeCommand == None, !busy()
  //   forceArmVehicles({250}): idem; receivedMavCommandCount(COMPONENT_ARM_DISARM) == 0
  void _testForceArmFailsWhenNotArmed();
  //   ArduCopter desarmado; ruídos acima; expectLogMessage("Vehicle.FleetCommandController", QtWarningMsg,
  //   QRegularExpression("vehicle: <id> command: .*ForceArm failed: not armed after 5000 ms"))
  //   _setCommLost(link, true); forceArmVehicles({id}); QTRY Failed (kForceArmTimeoutMs + shortMs);
  //   verifyExpectedLogMessage(); !vehicle->armed()
  void _testLandReachesVehicleBeingForceArmed();   // F5
  //   _setAttempts(3); ArduCopter desarmado; ruídos acima; _setCommLost(link, true); forceArmVehicles({id});
  //   _state == Pending; landAll(); _state == Pending (não Skipped); _setCommLost(link, false)
  //   QTRY Land Succeeded (4 * _intervalMs() + TestTimeout::longMs()); flightMode() == landFlightMode()
  ```

  Novo `VehiclePrearmReasonsTest : public FleetTestBase` (ArduCopter `v`, `link = _link(v)`):

  ```cpp
  void _testCollectsReasonsWithoutPrefix();
  //   link->sendStatusTextMessage(MAV_SEVERITY_CRITICAL, "PreArm: Compass not calibrated");
  //   link->sendStatusTextMessage(MAV_SEVERITY_CRITICAL, "PreArm: GPS 1: Bad fix")
  //   QTRY prearmReasons() == {"Compass not calibrated", "GPS 1: Bad fix"}; prearmReasonsTime().isValid()
  //   QSignalSpy spy(prearmReasonsChanged); o 1º de novo: QTRY spy.count() == 1; prearmReasons().size() == 2
  void _testReasonsExpire();   // Review Focus 4
  //   v->setPrearmReasonTimeoutForTest(1500); 1 motivo; QTRY prearmReasons() vazio (TestTimeout::longMs());
  //   !prearmReasonsTime().isValid()
  void _testReasonsClearedWhenArmed();   // Review Focus 4
  //   1 motivo; v->setArmed(true, false); QTRY v->armed(); QTRY prearmReasons() vazio
  void _testRunPrearmChecksAsksTheVehicle();   // Review Focus 4
  //   link->setPrearmCheck(true, false); motivo "PreArm: Old"; QTRY 1 motivo; link->clearReceivedMavCommandCounts()
  //   v->runPrearmChecks(): prearmReasons() vazio na hora
  //   QTRY link->receivedMavCommandCount(MAV_CMD_RUN_PREARM_CHECKS) == 1; QTRY prearmReasons() == {"Mock check failed"}
  void _testFleetFirmwareSupport();
  //   v: fleetFirmwareSupported(); firmwareLabel() == "ArduCopter 4.7.0"
  //   QSignalSpy spy(firmwareLabelChanged); v->setFirmwareVersion(4, 6, 2): !fleetFirmwareSupported();
  //   firmwareLabel() == "ArduCopter 4.6.2"; spy.count() >= 1
  //   v->setFirmwareVersion(4, 7, 1): fleetFirmwareSupported(); v->setFirmwareVersion(5, 0, 0): fleetFirmwareSupported()
  //   ArduPlane p (_connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA, false, MAV_TYPE_FIXED_WING)):
  //   p->firmwareLabel().startsWith("ArduPlane ")
  //   PX4 x: !x->fleetFirmwareSupported(); x->firmwareLabel() == x->firmwareTypeString() + " 1.17.0"
  ```

  Registrar `VehiclePrearmReasonsTest` como em B1 (`add_qgc_test(VehiclePrearmReasonsTest LABELS Integration Vehicle)`).

- [ ] **Step 2: Build e ver falhar** — `-R "FleetCommandControllerTest|VehiclePrearmReasonsTest"`. Esperado: compila;
  os novos falham.
- [ ] **Step 3: Implementar F1–F6, PR1–PR6 e FW1–FW3** — plugin APM, `MockLink.cc`, `Vehicle.cc` e o controlador (pode
  renomear o membro privado `takeoffConnections` para `connections`, já que passa a servir ao ForceArm também).
- [ ] **Step 4: Ver passar** — Esperado: todos PASS (os antigos inclusive). Regressão:
  `-R "FirmwarePluginTest|VehicleReadiness|MultiVehicleManagerTest|StatusText"` → PASS.
- [ ] **Step 5: Lint e commit** — mensagem `feat(fleet): force arm chosen vehicles and report pre-arm reasons`.

### Task B4 (agente B): parâmetro em vários veículos

**Files:**

- Modify: `src/QmlControls/FleetParameterController.h` (privado) e `.cc`, `test/Vehicle/CMakeLists.txt`
- Create: `test/Vehicle/FleetParameterControllerTest.h`, `test/Vehicle/FleetParameterControllerTest.cc`

**Interfaces:**

- Consumes: `FleetTestBase`; `ParameterManager::{parameterExists, getParameter, parametersReady, _paramSetSuccess,
  _paramSetFailure}`; `FactMetaData::{convertAndValidateRaw, convertAndValidateCooked, cookedTranslator}`;
  `Vehicle::{firmwareType, vehicleClass, firmwareLabel, firmwareMajorVersion, firmwarePlugin, defaultComponentId}`.
- Produces: regras P1–P13; `checkTarget` e `mismatchReason`, usados por B6.

Parâmetros do ArduCopter do MockLink (4.7.0, arquivo `Copter.OfflineEditing.params`): `WP_SPD` (float, 10.0),
`PSC_NE_VEL_P` (antes `PSC_VELXY_P`), `WP_ACC` (antes `WPNAV_ACCEL`). Ler valores com
`vehicle->parameterManager()->getParameter(ParameterManager::defaultComponentId, "WP_SPD")->rawValue().toDouble()`.
Mensagens do app: `expectAppMessage(QRegularExpression(...))` antes e `verifyExpectedLogMessage()` depois. Nos
comentários abaixo, `aliases(...)` = `FleetParameterController::parameterNameAliases(...)`, `resolve(...)` =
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
  //   prepare(a, fato WP_SPD de a): targets()->count() == 3, na ordem de vehicles(); nenhum selected; selectedCount() == 0
  //   b: applicable, parameterName "WP_SPD", reason "", valueText começa com "10"; c: reason "Different autopilot";
  //   d: reason "Different vehicle type"
  //   checkTarget(a, WP_SPD de a, c, &f) == Mismatch::DifferentAutopilot e f == nullptr
  void _testApplyToSelectedOnly();
  //   ArduCopter a, b, c; prepare(a, WP_SPD de a); só b selected; selectedCount() == 1; QSignalSpy finished
  //   expectAppMessage("^WP_SPD set on 1 of 1 vehicles\\.$"); applyRawValue(12.5)
  //   QTRY b Succeeded; WP_SPD de b == 12.5; WP_SPD de c == 10.0; finished 1x com (1, 0); verifyExpectedLogMessage()
  void _testInvalidValueFails();
  //   a, b; prepare; b selected; expectAppMessage("^WP_SPD set on 0 of 1 vehicles\\.\\nVehicle \\d+: .+$")
  //   applyRawValue(QStringLiteral("not a number")): b Failed, reason não vazio; WP_SPD de b == 10.0
  void _testSameValueSucceedsWithoutSending();
  //   a, b; expectAppMessage("^WP_SPD set on 1 of 1 vehicles\\.$"); applyRawValue(10.0): b Succeeded na hora
  //   (sem esperar), finished (1, 0)
  void _testPrepareAllIncludesSourceAndSelectsCompatible();
  //   ArduCopter a, b; PX4 c; prepareAll(a, WP_SPD de a): targets 3 (a, b, c nessa ordem); a e b applicable e selected;
  //   c não; selectedCount() == 2; selectNone(): selectedCount() == 0; selectAllApplicable(): 2
  void _testApplyCookedTextSetsAll();
  //   a, b; prepareAll(a, WP_SPD de a); expectAppMessage("^WP_SPD set on 2 of 2 vehicles\\.$")
  //   applyCookedText("7.5") == ""; QTRY WP_SPD de a == 7.5 e de b == 7.5; verifyExpectedLogMessage()
  void _testApplyCookedTextRejectsInvalid();
  //   a, b; prepareAll; applyCookedText("abc") não vazio; WP_SPD de a e de b == 10.0; nenhum alvo saiu de Idle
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
- [ ] **Step 3: Implementar P1–P13.**
- [ ] **Step 4: Ver passar** — Esperado: PASS. Regressão: `-R "ParameterEditorControllerTest|ParameterManagerTest"` →
  sem falha nova (`ParameterManagerTest` tem um caso que já falha no `master` nesta máquina; comparar).
- [ ] **Step 5: Lint e commit** — mensagem `feat(fleet): set a parameter on several vehicles across firmware renames`.

### Task B5 (agente B): Restart All

**Files:**

- Modify: `src/Vehicle/FleetRestartController.h` (privado) e `.cc`, `test/Vehicle/CMakeLists.txt`
- Create: `test/Vehicle/FleetRestartControllerTest.h`, `test/Vehicle/FleetRestartControllerTest.cc`

**Interfaces:**

- Consumes: `LinkManager::{links, setConnectionsSuspended, setConnectionsAllowed, connectionsSuspended, disconnectAll,
  createConnectedLink, addConfiguration, removeConfiguration}`, `MultiVehicleManager::{vehicles, clearVehicleAudioMutes,
  fleetMessages}`, `FleetMessageModel::reset()`.
- Produces: regras R1–R8.

Mensagem esperada em todos os testes (`expectAppMessage` antes, `verifyExpectedLogMessage()` depois):
`"^All vehicles forgotten\\. Vehicles that are still transmitting will show up again by themselves\\.$"` (chamada de
`FORGOTTEN` abaixo).

- [ ] **Step 1: Escrever os testes** (`FleetRestartControllerTest : public FleetTestBase`)

  ```cpp
  void _testRestartClearsEverything();
  //   ArduCopter v1 e v2 (MockLink dinâmicos); v1->setAudioMuted(true); fleetMessages()->appendForTest(v1->id(), 6, "x")
  //   FleetMessageFilterModel f; f.setVehicleShown(v2->id(), false)
  //   FleetRestartController c; QSignalSpy started, finished; expectAppMessage(FORGOTTEN); c.restartAll()
  //   c.restarting(); started.count() == 1
  //   QTRY !c.restarting() (kVehicleRemovalTimeoutMs + TestTimeout::longMs()); finished 1x com 0
  //   vehicles()->count() == 0; !vehicleAudioMuted(id de v1); fleetMessages()->count() == 0;
  //   f.hiddenVehicleIds() vazio; !LinkManager::instance()->connectionsSuspended(); verifyExpectedLogMessage()
  void _testRestartReconnectsStaticLink();
  //   auto* mock = new MockConfiguration(QStringLiteral("Fleet restart test")); setFirmwareType(MAV_AUTOPILOT_ARDUPILOTMEGA);
  //   setVehicleType(MAV_TYPE_QUADROTOR); SharedLinkConfigurationPtr cfg = LinkManager::instance()->addConfiguration(mock)
  //   qScopeGuard de limpeza: desconectar o link de cfg (se houver), QTest::qWaitFor 0 veículos,
  //   LinkManager::instance()->removeConfiguration(cfg.get())
  //   QVERIFY(LinkManager::instance()->createConnectedLink(cfg)); QTRY 1 veículo com initial connect completo
  //   QSignalSpy added(MultiVehicleManager::instance(), &MultiVehicleManager::vehicleAdded)
  //   expectAppMessage(FORGOTTEN); c.restartAll()
  //   QTRY finished 1x com 1; QTRY added.count() == 1; QTRY vehicles()->count() == 1; verifyExpectedLogMessage()
  void _testSecondCallIgnoredWhileRestarting();
  //   ArduCopter v1; expectAppMessage(FORGOTTEN); restartAll(); restartAll()
  //   started.count() == 1; QTRY finished 1x
  ```

  Registrar com `add_qgc_test(FleetRestartControllerTest LABELS Integration Vehicle TIMEOUT 240)`.

- [ ] **Step 2: Build e ver falhar** — `-R FleetRestartControllerTest`.
- [ ] **Step 3: Implementar R1–R8.**
- [ ] **Step 4: Ver passar** — Esperado: PASS.
- [ ] **Step 5: Lint e commit** — mensagem `feat(fleet): forget every vehicle without closing the app`.

### Task B6 (agente B): comparação de parâmetros entre veículos

**Files:**

- Modify: `src/QmlControls/FleetParameterCompareModel.h` (privado) e `.cc`, `test/Vehicle/CMakeLists.txt`
- Create: `test/Vehicle/FleetParameterCompareModelTest.h`, `test/Vehicle/FleetParameterCompareModelTest.cc`

**Interfaces:**

- Consumes: `FleetParameterController::{checkTarget, mismatchReason}` (B4); `ParameterManager::{parameterNames,
  parametersReady, parametersReadyChanged}`; `MultiVehicleManager::{vehicles, vehicleAdded, vehicleRemoved}`.
- Produces: regras CP1–CP7.

Nos comentários, `m(a, "X")` = `FleetParameterCompareModel m; m.setSourceVehicle(a); m.setSearchText("X");` seguido de
`QTRY m.count() > 0` (o modelo refaz depois de `kRefreshDelayMs`); `cells(r)` =
`m.data(m.index(r, 0), FleetParameterCompareModel::CellsRole).toList()`; o estado de uma célula é
`cell.toMap()["state"].toInt()` comparado com `int(FleetParameterCompareModel::CellState::...)`.

- [ ] **Step 1: Escrever os testes** (`FleetParameterCompareModelTest : public FleetTestBase`)

  ```cpp
  void _testRowsFollowSearch();
  //   ArduCopter a, b; m(a, "WP_SP"); todo name contém "WP_SP" (sem diferenciar maiúsculas), em ordem crescente
  //   m.columns() tem 1 mapa: vehicleId == b->id(), label == "Vehicle <b>"
  //   m.setSearchText("NO_SUCH_PARAM"): QTRY m.count() == 0
  void _testMarksDifferences();
  //   a, b; fato WP_SPD de b ← setRawValue(12.0), QTRY confirmado no veículo (rawValue 12.0)
  //   m(a, "WP_SPD"); linha com name "WP_SPD": cells[0] Different, valueText começa com "12"
  //   m.setOnlyDifferences(true): QTRY m.count() == 1
  //   WP_SPD de b ← 10.0: QTRY cells[0] da linha WP_SPD == Same (refaz por rawValueChanged)
  void _testNotComparableCells();
  //   ArduCopter a, PX4 c, ArduPlane d; m(a, "WP_SPD"); células na ordem de columns():
  //   c: NotComparable, note "different autopilot", valueText vazio; d: NotComparable, note "different vehicle type"
  void _testFactForCell();
  //   a, b; m(a, "WP_SPD"); r = linha de WP_SPD; m.fact(r, a->id()) == fato WP_SPD de a;
  //   m.fact(r, b->id()) == fato WP_SPD de b; m.fact(r, 999) == nullptr; m.fact(m.count(), a->id()) == nullptr
  void _testColumnsFollowVehicles();
  //   a, b; m(a, "WP_SPD"); columns() 1; conecta ArduCopter e; QTRY columns() 2; desconecta b (_link(b)->disconnect());
  //   QTRY columns() 1 e é o de e
  ```

  Registrar com `add_qgc_test(FleetParameterCompareModelTest LABELS Integration Vehicle TIMEOUT 240)`.

- [ ] **Step 2: Build e ver falhar** — `-R FleetParameterCompareModelTest`.
- [ ] **Step 3: Implementar CP1–CP7.**
- [ ] **Step 4: Ver passar** — Esperado: PASS. Regressão de tudo que B tocou:
  `-R "VehicleAudioMuteTest|FleetMessageModelTest|FleetCommandControllerTest|VehiclePrearmReasonsTest|FleetParameterControllerTest|FleetRestartControllerTest|FleetParameterCompareModelTest|MultiVehicleManagerTest|VehicleLinkManagerTest|FirmwarePluginTest"`
  → PASS.
- [ ] **Step 5: Lint e commit** — mensagem `feat(fleet): compare the parameters of every vehicle`.

### Task C1 (agente C): painel de frota, balão de motivo e FORCE ARM

**Files:**

- Modify: `src/FlyView/FlyViewFleetPanel.qml`, `src/FlyView/FleetConfirmOverlay.qml`, `src/FlyView/CMakeLists.txt`
  (`FleetArmReasonPopup.qml` na lista `QML_FILES`, logo depois de `FleetConfirmOverlay.qml`)
- Create: `src/FlyView/FleetArmReasonPopup.qml`

**Interfaces:**

- Consumes: Contrato (C++ e as seções "QML — painel de frota", "QML — aviso central com lista de veículos" e "QML —
  balão de motivo"). As regras de C++ ainda são stubs nesta onda: validar build, lint e ausência de avisos de QML no
  log do build.
- Produces: `objectName`s e propriedades dessas seções, usados por D1.

- [ ] **Step 1: Escala** — `contentScale`, `baseFontPointSize` e todos os tamanhos da seção "Escala".
- [ ] **Step 2: Cabeçalho** — `fleetArmedCountLabel`, `fleetMuteAllButton` (com `allMuted` calculado sobre todos os
  veículos), `fleetMessagesButton`, `fleetMixedFirmwareLabel`.
- [ ] **Step 3: Linha do veículo** — as cinco linhas da seção, com `_armableStatus()`, `_armableColor()`, etiquetas,
  botão de som e avisos de firmware. Clicar nas etiquetas e no botão de som não pode trocar o veículo ativo.
- [ ] **Step 4: Ordem dos botões** — `fleetRtlRow`, `fleetTakeoffLandRow`, `fleetForceArmRow` e `fleetResendRow` por
  último, mantendo `fleetSummary`/`fleetStopButton` acima dos botões.
- [ ] **Step 5: Balão** — `FleetArmReasonPopup.qml` conforme o Contrato e a instância `armReasonPopup` no painel.
- [ ] **Step 6: FORCE ARM** — lista de veículos no `FleetConfirmOverlay.qml`, `_confirmForceArm()` com as linhas e as 2
  etapas, status por veículo e `_commandName()`. Atualizar o comentário `///` do topo dos dois arquivos com o que eles
  passam a ter.
- [ ] **Step 7: Restart** — `Connections` com `FleetRestartController` (cancela comando, balão e aviso).
- [ ] **Step 8: Build** — PS-ENV + `cmake --build C:\gits\qgroundcontrol\build\Windows` (background). Esperado: código
  0, sem aviso de QML novo no log.
- [ ] **Step 9: Lint e commit** — LINT-ENV + prek nos 4 arquivos; mensagem
  `feat(flyview): rework the fleet panel for readiness, mute and force arm`.

### Task C2 (agente C): janela de mensagens

**Files:**

- Create: `src/FlyView/FleetMessagesWindow.qml`
- Modify: `src/FlyView/CMakeLists.txt` (`FleetMessagesWindow.qml` logo depois de `FleetArmReasonPopup.qml`),
  `src/MainWindow/MainWindow.qml`, `src/Toolbar/MainStatusIndicator.qml`

**Interfaces:**

- Consumes: `FleetMessageModel`/`FleetMessageFilterModel` (stubs), Contrato "QML — janela de mensagens".
- Produces: `mainWindow.showFleetMessages(vehicleId)` (`-1` = todos), usado por C1 e D2.

- [ ] **Step 1: Janela** — `FleetMessagesWindow.qml` conforme o Contrato (estrutura do `CODING_STYLE.md`;
  `_geometryKey: "FleetMessagesWindowGeometry"`, `_tabKey: "FleetMessagesWindowTab"`).
- [ ] **Step 2: Instância e função** em `MainWindow.qml`.
- [ ] **Step 3: Aba Vehicle Messages** em `MainStatusIndicator.qml` (visibilidade dos botões atuais preservada).
- [ ] **Step 4: Build e lint** — como no C1, nos 4 arquivos. Esperado: código 0 e `Passed`/`Skipped`.
- [ ] **Step 5: Commit** — mensagem `feat(flyview): show the messages of every vehicle in a window of their own`.

### Task C3 (agente C): Restart All no menu principal

**Files:**

- Create: `src/Toolbar/RestartAllDialog.qml`
- Modify: `src/Toolbar/SelectViewDropdown.qml`, `src/Toolbar/CMakeLists.txt` (`RestartAllDialog.qml` em ordem
  alfabética), `src/MainWindow/MainWindow.qml` (`showRestartAllDialog`)

- [ ] **Step 1: Diálogo, função e botão** — conforme "QML — Restart All".
- [ ] **Step 2: Build e lint** — como no C1, nos 4 arquivos. Esperado: código 0 e `Passed`/`Skipped`.
- [ ] **Step 3: Commit** — mensagem `feat(toolbar): forget every vehicle from the main menu`.

### Task C4 (agente C): parâmetros por veículo, comparação e "Set on all"

**Files:**

- Create: `src/QmlControls/FleetParameterCompare.qml`, `src/QmlControls/FleetSetOnAllDialog.qml`
- Modify: `src/QmlControls/ParameterEditor.qml`, `src/QmlControls/ParameterEditorDialog.qml`,
  `src/QmlControls/CMakeLists.txt` (os dois `.qml` novos na lista `QML_FILES`, em ordem alfabética),
  `src/Vehicle/VehicleSetup/VehicleConfigView.qml`

**Interfaces:**

- Consumes: `FleetParameterController`/`FleetParameterTarget`/`FleetParameterCompareModel` (stubs),
  `vehicle.firmwareLabel`, Contrato "QML — parâmetros".
- Produces: `parameterEditor.{editParameter(paramName), openSetOnAll(fact), vehicleId}` e os `objectName`s da seção,
  usados por D2.

- [ ] **Step 1: ParameterEditor** — `objectName`, `vehicleId`, combo de veículo, as duas instâncias de
  `FleetParameterController`, `_openEditorFor`, `_openEditor`, `editParameter`, `openSetOnAll`, passagem ao diálogo,
  aba "Compare vehicles" e `objectName` do campo de busca.
- [ ] **Step 2: FleetParameterCompare e FleetSetOnAllDialog** — conforme o Contrato.
- [ ] **Step 3: ParameterEditorDialog** — propriedade, seção "Also apply to other vehicles", `objectName` do
  `valueField`, chamada a `applyRawValue` em `onAccepted`.
- [ ] **Step 4: VehicleConfigView** — `_parametersPanelPending`.
- [ ] **Step 5: Build e lint** — como no C1, nos 6 arquivos.
- [ ] **Step 6: Commit** — mensagem `feat(params): choose, compare and set parameters across vehicles`.

### Task D1 (agente D): testes de UI do painel

**Files:**

- Modify: `test/QmlUITests/FlyViewFleetPanelUITest.h`, `test/QmlUITests/FlyViewFleetPanelUITest.cc`,
  `test/QmlUITests/CMakeLists.txt` (só `TIMEOUT 300`, se precisar)

**Interfaces:**

- Consumes: `objectName`s, textos e propriedades das seções "QML — painel de frota", "QML — aviso central com lista de
  veículos" e "QML — balão de motivo"; `MockLink::setPrearmCheck(bool enabled, bool passed)` (ArduCopter: sem
  libevents, a prontidão vem do bit de pre-arm do `SYS_STATUS`); `MockLink::sendStatusTextMessage`;
  `Vehicle::setFirmwareVersion`.

Veículos: o 1º ArduCopter com `connectMockLinkAndWaitReady([] { return MockLink::startAPMArduCopterMockLink(); },
vehicle)` (`QSKIP` sem ArduPilot); o 2º como em `_testFleetPanelLayoutWithMultiVehiclePanel`
(`expectAppMessage("Connected to Vehicle ...")`, `qScopeGuard` que desconecta e espera voltar a 1 veículo), trocando
`MockLink::startPX4MockLink()` por `MockLink::startAPMArduCopterMockLink()`. Os testes que já existem continuam com o
veículo que usam hoje. Atualizar o comentário `///` da classe.

- [ ] **Step 1: Ajustar os existentes**

  ```cpp
  // _testActionButtonsStayPutWhileRetrying: medir também fleetForceArmAllButton antes/depois
  // _testPanelListsVehiclesAndCollapses: fleetForceArmAllButton some com o painel recolhido e volta ao expandir
  ```

- [ ] **Step 2: Escrever os novos**

  ```cpp
  void _testPanelIsScaledUp();
  //   ArduCopter; painel = findVisibleItem("flyViewFleetPanel"); contentScale == 1.5
  //   qFuzzyCompare(fleetRtlAllButton.pointSize, baseFontPointSize * 1.5)
  void _testButtonRowsOrder();
  //   ArduCopter; y (mapToItem(nullptr)) de fleetRtlAllButton < y de fleetTakeoffAllButton == y de fleetLandAllButton
  //   < y de fleetForceArmAllButton == y de fleetRebootAllButton < y de fleetResendRow
  //   largura de fleetRtlAllButton >= largura de fleetTakeoffAllButton + largura de fleetLandAllButton
  void _testArmablePillFollowsReadiness();
  //   ArduCopter; pill = fleetArmableButton_<id>; dot = fleetArmableDot_<id>; text = fleetArmableText_<id>
  //   setPrearmCheck(true, false): QTRY dot.armableStatus == "notReady", text "Not ready"
  //   setPrearmCheck(true, true): QTRY "ready", "Ready"; vehicle->setArmed(true, false): QTRY "armed", "Armed"
  void _testArmReasonBalloon();
  //   ArduCopter; setPrearmCheck(true, false); link->sendStatusTextMessage(MAV_SEVERITY_CRITICAL,
  //   "PreArm: Compass not calibrated"); QTRY vehicle->prearmReasons().size() == 1
  //   clicar fleetArmableButton_<id>; QTRY fleetArmReasonPopup visível; fleetArmReasonTitle ==
  //   "Vehicle <id> · Not ready to arm"; algum QGCLabel filho de fleetArmReasonList tem "• Compass not calibrated"
  //   x do balão + largura (mapToItem(nullptr)) <= x do painel (o balão fica à esquerda)
  //   link->clearReceivedMavCommandCounts(); clicar fleetArmReasonCheckAgain →
  //   QTRY link->receivedMavCommandCount(MAV_CMD_RUN_PREARM_CHECKS) == 1
  //   clicar fleetArmReasonMessages → QTRY balão fechado e janela "fleetMessagesWindow" visível; fechar a janela
  //   (QQuickWindow::close) no fim
  void _testMuteButtonsMuteChosenVehicles();
  //   ArduCopter v1 + v2; clicar fleetMuteButton_<v1>: v1->audioMuted(), !v2->audioMuted(), botão muted == true e
  //   texto "Muted"; clicar fleetMuteAllButton: os dois mudos, allMuted == true; clicar de novo: nenhum mudo, texto
  //   "Sound"; clicar no botão de mudo não muda activeVehicle()
  void _testFirmwareLabelsAndWarnings();
  //   ArduCopter v1: fleetFirmwareText_<v1> == "ArduCopter 4.7.0"; fleetIncompatibleText_<v1> e fleetMixedFirmwareLabel
  //   não visíveis; + ArduCopter v2; v2->setFirmwareVersion(4, 6, 2): QTRY fleetIncompatibleText_<v2> visível com
  //   "Not compatible: needs ArduPilot 4.7 or newer"; fleetMixedFirmwareLabel visível
  void _testForceArmChoosesVehicles();
  //   ArduCopter a + ArduCopter b (desarmados); setPrearmCheck(true, false) no link de a; QTRY !a->readiness()->canArm()
  //   clicar fleetForceArmAllButton; título "FORCE ARM VEHICLES"; fleetConfirmStep == "Step 1 of 2"
  //   fleetConfirmVehicle_<a> e fleetConfirmVehicle_<b> marcados; texto do aceitar "FORCE ARM 2"
  //   desmarcar fleetConfirmVehicle_<b> (setProperty checked false + clicked): aceitar "FORCE ARM 1";
  //   fleetConfirmSelectedCount == "1 of 2 disarmed vehicles selected"
  //   aceitar → título "CONFIRM FORCE ARM", mensagem "Second confirmation: force arm 1 vehicles now?", aceitar
  //   desabilitado; QTRY aceitar habilitado (1500 + shortMs); aceitar
  //   QTRY a->armed(); QTRY fleetCommandStatus_<a> == "Force arm: armed"; !b->armed()
  ```

- [ ] **Step 3: Commit (sem build nesta onda)** — `git add` dos arquivos; mensagem
  `test(flyview): cover the reworked fleet panel`.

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
TestLabel::Integration)`. Veículos ArduCopter como em D1 (PX4 só onde o teste pede outro autopiloto). A janela de
mensagens é outra janela: achá-la em `QGuiApplication::topLevelWindows()` pelo `objectName` `"fleetMessagesWindow"` e
procurar os itens em `qobject_cast<QQuickWindow*>(w)->contentItem()`. Botões dessa janela:
`QMetaObject::invokeMethod(item, "clicked")`; checkbox: `setProperty("checked", false)` e depois
`invokeMethod(item, "clicked")`; campo de texto: `setProperty("text", ...)`. As chaves `FleetMessagesWindowGeometry` e
`FleetMessagesWindowTab` ficam no mesmo grupo `QSettings` que `FlyViewFleetPanelUITest` usa para o painel (`"QGCQml"`);
salvar os valores antes e restaurar no fim de cada teste.

- [ ] **Step 1: Escrever os testes**

  ```cpp
  void _testMessagesWindowListTab();
  //   v1 + v2; clicar fleetMessagesButton; QTRY janela visível; clicar fleetMessagesTabList
  //   lista = fleetMessagesList; c0 = count; link1->sendStatusTextMessage(MAV_SEVERITY_WARNING, "fleet ui one");
  //   link2->sendStatusTextMessage(MAV_SEVERITY_ERROR, "fleet ui two"); QTRY count == c0 + 2
  //   QTRY fleetMessagesErrors_<v2> visível
  //   desmarcar fleetMessagesFilter_<v1>: QTRY count == c0 + 1; fleetMessagesShowAllButton: QTRY count == c0 + 2
  //   fleetMessagesOnly_<v2>: QTRY toda linha visível é de v2; fleetMessagesShowAllButton
  //   fleetMessagesSeverityErrors: QTRY toda linha tem severity <= 3 e "fleet ui one" some; fleetMessagesSeverityAll
  //   fleetMessagesTextFilter text "ui one": QTRY count == 1; text ""
  //   fleetMessagesClearAllButton: QTRY count == 0; fleetMessagesEmptyLabel visível; v1->formattedMessages() vazio
  void _testMessagesWindowColumnsTab();
  //   v1 + v2, 1 mensagem cada (depois de clearAll()); abrir a janela; clicar fleetMessagesTabColumns
  //   fleetMessagesColumn_<v1> e fleetMessagesColumn_<v2> visíveis; QTRY fleetMessagesColumnList_<v1> count == 1
  //   fleetMessagesColumnClear_<v1>: QTRY lista de v1 count == 0 e de v2 count == 1; v1->formattedMessages() vazio
  //   fechar a janela e clicar fleetMessagesButton de novo: QTRY fleetMessagesColumn_<v2> visível (aba lembrada)
  void _testMessagesWindowIgnoresOffscreenGeometry();   // Review Focus 3
  //   salvar "-30000,-30000,800,600" na chave de geometria; v1; clicar fleetMessagesButton
  //   QTRY janela visível; algum QScreen de QGuiApplication::screens() tem geometry().contains(window->position())
  void _testVehicleMessagesTabOpensFleetWindow();
  //   v1; clicar toolbar_mainStatusIndicator (como ToolbarIndicatorUITest); clickButton("mainStatusMessagesTab");
  //   clickButton("vehicleMessagesAllVehiclesButton"); QTRY janela visível
  void _testRestartAllFromMenu();   // Review Focus 2
  //   ArduCopter v1 via connectMockLinkAndWaitReady; armar (setArmed + QTRY armed); link->setCommLost(true)
  //   controlador do painel: findVisibleItem("flyViewFleetPanel")->property("controller"); rtlAll(); busy()
  //   clicar fleetLandAllButton → fleetConfirmOverlay visível
  //   clickToolSelectDropdownButton("toolbar_restartAll"); waitForDialog("Restart All")
  //   restartAllArmedWarning visível, texto começa com "Vehicle <id> is ARMED"
  //   expectAppMessage("^All vehicles forgotten\\. Vehicles that are still transmitting will show up again by themselves\\.$")
  //   acceptDialog(); QTRY vehicles()->count() == 0; !controller->busy(); overlay currentStep == 0;
  //   verifyExpectedLogMessage()
  void _testParameterEditorSwitchesVehicle();
  //   ArduCopter a + b; navigateToConfigureView(); clickSidebarButton("vehicleConfig_parametersButton");
  //   combo parameterEditor_vehicleCombo visível, count == 2; índice de b em vehicles();
  //   QMetaObject::invokeMethod(combo, "activated", Q_ARG(int, índice))
  //   QTRY activeVehicle() == b; QTRY findVisibleItem("parameterEditor")->property("vehicleId") == b->id()
  void _testParameterAppliedToChosenVehicles();
  //   ArduCopter a (ativo) + ArduCopter b + PX4 c; ir a Parameters
  //   invokeMethod(parameterEditor, "editParameter", Q_RETURN_ARG(QVariant, ok), Q_ARG(QVariant, "WP_SPD")); ok
  //   parameterEditor_fleetSection visível; fleetTarget_<b> habilitado e desmarcado; fleetTarget_<c> desabilitado;
  //   fleetTargetInfo_<c> == "Different autopilot"
  //   marcar fleetTarget_<b>; parameterEditor_valueField text = "11.5"
  //   expectAppMessage("^WP_SPD set on 1 of 1 vehicles\\.$"); acceptDialog()
  //   QTRY WP_SPD de a == 11.5 e de b == 11.5; verifyExpectedLogMessage()
  void _testCompareTabAndSetOnAll();
  //   ArduCopter a (ativo) + b; fato WP_SPD de b ← 12.0 (QTRY confirmado); ir a Parameters
  //   parameterEditor_searchField text "WP_SPD"; clicar parameterEditor_compareTab
  //   QTRY parameterEditor_compareCell_WP_SPD_<b> visível com cellState == int(CellState::Different)
  //   clicar parameterEditor_setOnAll_WP_SPD; waitForDialog("Set WP_SPD on all vehicles")
  //   parameterEditor_setOnAllTarget_<a> e _<b> marcados; parameterEditor_setOnAllCount == "Saves on 2 vehicles"
  //   parameterEditor_setOnAllValue text "8.5"; expectAppMessage("^WP_SPD set on 2 of 2 vehicles\\.$"); acceptDialog()
  //   QTRY WP_SPD de a == 8.5 e de b == 8.5; QTRY a célula de b com cellState == int(CellState::Same);
  //   verifyExpectedLogMessage()
  ```

- [ ] **Step 2: Commit (sem build nesta onda)** — mensagem
  `test(fleet): cover fleet messages, restart all and parameters`. D é retomado na Task 2, Step 4.

---

## Onda 2 — integração da fase 1

### Task 2: Integração (coordenador; retoma D no Step 4)

- [ ] **Step 1: Esperar** os commits de B1–B6, C1–C4 e D1–D2 (bloco ESTADO).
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
    `ctest --test-dir $b -C Debug -R "VehicleAudioMuteTest|FleetMessageModelTest|FleetCommandControllerTest|VehiclePrearmReasonsTest|FleetParameterControllerTest|FleetRestartControllerTest|FleetParameterCompareModelTest|MultiVehicleManagerTest|VehicleLinkManagerTest|VehicleReadiness|FirmwarePluginTest|ParameterEditorControllerTest" --output-on-failure`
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
  execução); Application Settings → Mock Link → 2 veículos ArduCopter e 1 PX4 (o PX4 deve mostrar o aviso de
  incompatível); verificar os itens do checklist da Task 4.

---

## Fase 2 — SBC, cores, Go/No-Go, perfil de parâmetros, opções de segurança, cerca e rally, pós-voo

A fase 2 começa depois da Task 2 (fase 1 integrada em `feat/fleet-multivehicle`) e usa os mesmos agentes, worktrees,
blocos e regras da fase 1. Branches: B continua em `feat/fleet-multivehicle-core` e D em
`feat/fleet-multivehicle-uitests`, os dois recriados a partir da integração no Step 5 da Task 5.

## Contrato da fase 2 (criado na Onda 3, usado por todos)

Regras gerais do contrato da fase 2:

- Os headers abaixo listam a API **pública**. Includes, categoria de log e membros privados ficam a critério de quem
  implementa, desde que sigam o `CODING_STYLE.md`.
- Singletons usados por C++ e QML seguem um padrão só: `static T* instance()` (objeto único, filho de
  `qApp`) e, para o QML, `QML_ELEMENT` + `QML_SINGLETON` + `static T* create(QQmlEngine*, QJSEngine*)` que devolve
  `instance()` depois de `QJSEngine::setObjectOwnership(instance(), QJSEngine::CppOwnership)`.
- Stubs da Onda 3: getters devolvem o padrão da tabela ou vazio, setters guardam e emitem, invocáveis com
  `qCDebug(<categoria>) << "not implemented";`. Categorias novas: `BeSwarmFleetSettingsLog`
  (`"Vehicle.BeSwarmFleetSettings"`), `VehicleSbcLog` (`"Vehicle.VehicleSbc"`), `FleetDuplicateIdLog`
  (`"Vehicle.FleetDuplicateIdDetector"`), `FleetGoNoGoLog` (`"Vehicle.FleetGoNoGoModel"`), `FleetProfilesLog`
  (`"QmlControls.FleetParameterProfiles"`), `FleetRtlLayersLog` (`"Vehicle.FleetRtlLayers"`), `FleetGeoLog`
  (`"MissionManager.FleetGeoController"`), `FleetLogDownloaderLog` (`"AnalyzeView.FleetLogDownloader"`),
  `FleetOperatorLogLog` (`"Vehicle.FleetOperatorLog"`).

### C++ — `BeSwarmFleetSettings` (novo, `src/Vehicle/BeSwarmFleetSettings.h`; singleton)

Guarda as preferências da frota entre execuções no grupo `QSettings` `"BeSwarmFleet"` (sem Facts). Cada propriedade
`Q_PROPERTY(<tipo> <nome> READ <nome> WRITE set<Nome> NOTIFY <sinal>)`, chave `QSettings` = nome da propriedade:

| Propriedade | Tipo | Padrão | Sinal |
| --- | --- | --- | --- |
| `autoColors` | `bool` | `true` | `colorsChanged` |
| `sbcLogUrlTemplate` | `QString` | `"http://{hostname}.local:25000/"` | `sbcChanged` |
| `sbcTemperatureWarnC` | `double` | `80` | `thresholdsChanged` |
| `linkLossWarnPct` / `linkLossFailPct` | `double` | `5` / `20` | `thresholdsChanged` |
| `minSatellites` / `warnSatellites` | `int` | `10` / `6` | `thresholdsChanged` |
| `maxHdop` / `failHdop` | `double` | `1.5` / `2.5` | `thresholdsChanged` |
| `batteryWarnPct` / `batteryFailPct` | `int` | `80` / `50` | `thresholdsChanged` |
| `target` | `QString` | `"all"` (`"A"`, `"B"`, `"C"`, `"selected"`) | `optionsChanged` |
| `returnMode` | `QString` | `"same"` (`"layers"`) | `optionsChanged` |
| `layerBaseM` / `layerStepM` | `double` | `20` / `5` | `optionsChanged` |
| `takeoffLandMode` | `QString` | `"together"` (`"oneByOne"`) | `optionsChanged` |
| `staggerIntervalSec` | `int` | `3` | `optionsChanged` |
| `rallySpacingM` | `double` | `2` | `rallyChanged` |
| `rallyLayout` | `QString` | `"line"` (`"grid"`) | `rallyChanged` |
| `rallyDirectionDeg` / `rallyAltitudeM` | `double` | `90` / `15` | `rallyChanged` |
| `currentProfile` | `QString` | `""` | `profilesChanged` |
| `profileExclusions` | `QStringList` | lista da regra PF6 | `profilesChanged` |

Mais:

```cpp
Q_PROPERTY(QVariantList colorEntries READ colorEntries NOTIFY colorsChanged)  // [{sysId, color}], ascending sysId
Q_INVOKABLE QColor vehicleColor(int sysId) const;
Q_INVOKABLE void setVehicleColor(int sysId, const QColor& color);
Q_INVOKABLE void removeVehicleColor(int sysId);
Q_INVOKABLE QString vehicleGroup(int sysId) const;                  // "A", "B", "C" or ""
Q_INVOKABLE void setVehicleGroup(int sysId, const QString& group);  // emits groupsChanged()
Q_INVOKABLE QString sbcLogUrl(int sysId, const QString& hostname) const;
Q_INVOKABLE QString sbcLogUrlOverride(int sysId) const;
Q_INVOKABLE void setSbcLogUrlOverride(int sysId, const QString& url);  // empty removes; emits sbcChanged()
double rtlOriginalAltitude(int sysId) const;                       // NaN when none is stored
void setRtlOriginalAltitude(int sysId, double meters);
void clearRtlOriginalAltitude(int sysId);
static QList<QColor> autoPalette();
```

Sinais: os da tabela mais `groupsChanged()`. Chaves das listas por id: `colors/<sysId>`, `groups/<sysId>`,
`sbcLogUrl/<sysId>`, `rtlOriginal/<sysId>`. Paleta automática (12 cores, nesta ordem): `#ff4d4d`, `#4da6ff`,
`#ffd24d`, `#b36bff`, `#7ddc5a`, `#ff9f40`, `#2ecfa8`, `#ff6fcf`, `#536dff`, `#ffffff`, `#9aa0a6`, `#c98b5a`.

### C++ — `VehicleSbc` (novo, `src/Vehicle/VehicleSbc.h`) e o acesso pelo `Vehicle`

```cpp
/// The single-board computer (SBC) of a vehicle: MAVLink component 191 on the vehicle's system id
class VehicleSbc : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Owned by Vehicle")
    Q_PROPERTY(State state READ state NOTIFY stateChanged)
    Q_PROPERTY(double cpuTemperatureC READ cpuTemperatureC NOTIFY statusChanged)  // NaN when unknown
    Q_PROPERTY(int cpuLoadPct READ cpuLoadPct NOTIFY statusChanged)               // -1 when unknown
    Q_PROPERTY(int ramUsedMiB READ ramUsedMiB NOTIFY statusChanged)               // -1 when unknown
    Q_PROPERTY(int ramTotalMiB READ ramTotalMiB NOTIFY statusChanged)             // -1 when unknown
    Q_PROPERTY(int diskUsedPct READ diskUsedPct NOTIFY statusChanged)             // -1 when unknown
    Q_PROPERTY(int uptimeSec READ uptimeSec NOTIFY statusChanged)                 // -1 when unknown
    Q_PROPERTY(QString softwareVersion READ softwareVersion NOTIFY infoChanged)
    Q_PROPERTY(QString hostname READ hostname NOTIFY infoChanged)
    Q_PROPERTY(QString serialNumber READ serialNumber NOTIFY infoChanged)
    Q_PROPERTY(QString logUrl READ logUrl NOTIFY infoChanged)
    Q_PROPERTY(QString lastMessage READ lastMessage NOTIFY lastMessageChanged)

public:
    enum class State { None, Idle, Running, Error, Lost };
    Q_ENUM(State)

    explicit VehicleSbc(Vehicle* vehicle);

    /// Messages whose source component is MAV_COMP_ID_ONBOARD_COMPUTER
    void handleMessage(const mavlink_message_t& message);
    void setLastMessage(const QString& text);

    Q_INVOKABLE void startScript();
    Q_INVOKABLE void stopScript();
    Q_INVOKABLE void restartScript();
    Q_INVOKABLE void reboot();

    static constexpr int kLostTimeoutMs = 5000;

signals:
    void stateChanged();
    void statusChanged();
    void infoChanged();
    void lastMessageChanged();
    void commandFinished(const QString& command, bool accepted);
};
```

`Vehicle.h`: `Q_PROPERTY(VehicleSbc* sbc READ sbc CONSTANT)`, `VehicleSbc* sbc() const { return _sbc; }`, membro
`VehicleSbc* _sbc = nullptr;` criado no construtor principal (`new VehicleSbc(this)`); `Q_MOC_INCLUDE("VehicleSbc.h")`.
No construtor do veículo offline fica `nullptr` (o QML testa antes de usar).

### C++ — `FleetDuplicateIdDetector` (novo, `src/Vehicle/FleetDuplicateIdDetector.h`)

```cpp
/// Finds two vehicles that use the same MAV_SYSID, on one link or across links
class FleetDuplicateIdDetector : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Owned by MultiVehicleManager")
    Q_PROPERTY(QList<int> duplicateIds READ duplicateIds NOTIFY duplicateIdsChanged)

public:
    explicit FleetDuplicateIdDetector(QObject* parent);

    QList<int> duplicateIds() const;   // ascending
    Q_INVOKABLE bool isDuplicate(int sysId) const;

    /// Distinct-sequence heartbeat counter of one (link, system id), testable without links
    class HeartbeatCounter
    {
    public:
        /// Returns true when the last kWindowMs held at least kDistinctThreshold distinct sequence numbers
        bool add(quint8 sequence, qint64 msecs);
    private:
        QList<QPair<qint64, quint8>> _seen;
    };

    static constexpr int kWindowMs = 5000;
    static constexpr int kDistinctThreshold = 8;
    static constexpr int kClearAfterMs = 10000;

signals:
    void duplicateIdsChanged();
};
```

`MultiVehicleManager.h`: `Q_PROPERTY(FleetDuplicateIdDetector* duplicateDetector READ duplicateDetector CONSTANT)`,
getter e membro criado no construtor, como o `_fleetMessages` da fase 1.

### C++ — `FleetGoNoGoModel` (novo, `src/Vehicle/FleetGoNoGoModel.h`)

```cpp
/// Pre-flight checks of every connected vehicle, one row per vehicle in MultiVehicleManager order
class FleetGoNoGoModel : public QAbstractListModel
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(Result fleetResult READ fleetResult NOTIFY resultsChanged)
    Q_PROPERTY(int goCount READ goCount NOTIFY resultsChanged)
    Q_PROPERTY(int checkCount READ checkCount NOTIFY resultsChanged)
    Q_PROPERTY(int noGoCount READ noGoCount NOTIFY resultsChanged)
    Q_PROPERTY(int inFlightCount READ inFlightCount NOTIFY resultsChanged)
    Q_PROPERTY(QStringList checkKeys READ checkKeys CONSTANT)
    Q_PROPERTY(QDateTime updated READ updated NOTIFY resultsChanged)

public:
    enum class Result { Go, Check, NoGo, InFlight };
    Q_ENUM(Result)
    enum class CheckState { Ok, Warn, Fail, Unknown };
    Q_ENUM(CheckState)
    enum Roles { VehicleIdRole = Qt::UserRole + 1, ColorRole, ResultRole, ChecksRole };

    explicit FleetGoNoGoModel(QObject* parent = nullptr);
    // rowCount/data/roleNames, getters of the properties
    Q_INVOKABLE void refresh();

    static constexpr int kRefreshIntervalMs = 1000;

signals:
    void resultsChanged();
};
```

Roles QML: `vehicleId`, `color`, `result`, `checks` (lista de mapas `{ key, state, text, detail }` na ordem de
`checkKeys`). `checkKeys` = `["link", "id", "firmware", "sbc", "gps", "battery", "sensors", "arming", "home",
"params", "fence", "rally"]`.

### C++ — perfis de parâmetros (novos, `src/QmlControls/`)

```cpp
/// Named sets of parameter values for the fleet, kept as JSON files (singleton)
class FleetParameterProfiles : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(QStringList profiles READ profiles NOTIFY profilesChanged)  // ascending

public:
    struct Entry { int componentId = 1; QString name; QVariant rawValue; int mavType = 0; QString rawUnits; };

    static FleetParameterProfiles* instance();
    static FleetParameterProfiles* create(QQmlEngine*, QJSEngine*);

    /// Each returns an empty string on success, else the user visible error
    Q_INVOKABLE QString createFromVehicle(const QString& name, Vehicle* vehicle);
    Q_INVOKABLE QString importParamsFile(const QString& name, const QString& path);
    Q_INVOKABLE QString exportParamsFile(const QString& name, const QString& path) const;
    Q_INVOKABLE QString rename(const QString& from, const QString& to);
    Q_INVOKABLE void remove(const QString& name);
    /// { firmware, vehicleClass, created, source, autopilotCount, sbcCount }
    Q_INVOKABLE QVariantMap info(const QString& name) const;
    Q_INVOKABLE bool isExcluded(const QString& parameterName) const;
    /// Parameters of vehicle (component 1 and 191) that differ from the profile and can be changed
    Q_INVOKABLE int differenceCount(const QString& name, Vehicle* vehicle) const;

    QList<Entry> entries(const QString& name, int componentId) const;  // componentId 1 = autopilot, 191 = SBC
    QString profileDirectory() const;

signals:
    void profilesChanged();
};

/// One vehicle in "Apply profile"
class FleetProfileApplyVehicle : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Created by FleetProfileApplyController")
    Q_PROPERTY(int vehicleId READ vehicleId CONSTANT)
    Q_PROPERTY(QString vehicleLabel READ vehicleLabel CONSTANT)
    Q_PROPERTY(QVariantList changes READ changes CONSTANT)          // [{componentId, name, currentText, newText}]
    Q_PROPERTY(QVariantList notApplicable READ notApplicable CONSTANT)  // [{name, reason}]
    Q_PROPERTY(bool selected READ selected WRITE setSelected NOTIFY selectedChanged)
    Q_PROPERTY(int succeeded READ succeeded NOTIFY progressChanged)
    Q_PROPERTY(int failed READ failed NOTIFY progressChanged)
    // getters, setSelected; signals selectedChanged(), progressChanged()
};

/// Writes a profile to the vehicles the user selected
class FleetProfileApplyController : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QmlObjectListModel* vehicles READ vehicles CONSTANT)
    Q_PROPERTY(int selectedChanges READ selectedChanges NOTIFY selectionChanged)
    Q_PROPERTY(int selectedVehicles READ selectedVehicles NOTIFY selectionChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)

public:
    Q_INVOKABLE void prepare(const QString& profileName);
    Q_INVOKABLE void apply();
    static constexpr int kApplyTimeoutMs = 5000;

signals:
    void selectionChanged();
    void busyChanged();
    void finished(int succeeded, int failed);
};
```

`FleetParameterCompareModel` (fase 1) ganha `Q_PROPERTY(QString profileName ...)` (vazio = compara com o veículo da
tela, como na fase 1) e `Q_PROPERTY(int componentId ...)` (padrão `1` = componente padrão do piloto automático; `191`
= SBC), os dois com `WRITE` e sinal; cada mapa de `columns` ganha `differences` (int).

### C++ — opções de segurança

`FleetCommandController` ganha:

```cpp
/// Vehicle ids the fleet commands go to; empty = every connected vehicle
Q_PROPERTY(QVariantList targetVehicleIds READ targetVehicleIds WRITE setTargetVehicleIds NOTIFY targetVehicleIdsChanged)
/// Delay between vehicles for Takeoff and Land; 0 = all together
Q_PROPERTY(int staggerIntervalMs READ staggerIntervalMs WRITE setStaggerIntervalMs NOTIFY staggerIntervalMsChanged)
```

Novo `src/Vehicle/FleetRtlLayers.h` (singleton):

```cpp
/// Gives every vehicle its own RTL altitude (RTL_ALT_M) and puts the old values back when turned off
class FleetRtlLayers : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(bool enabled READ enabled NOTIFY enabledChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)

public:
    static FleetRtlLayers* instance();
    static FleetRtlLayers* create(QQmlEngine*, QJSEngine*);

    Q_INVOKABLE void enable(double baseM, double stepM);
    Q_INVOKABLE void disable();
    /// Layer altitude of the vehicle in metres; NaN when it has none
    Q_INVOKABLE double layerFor(int sysId) const;

    static constexpr int kWriteTimeoutMs = 5000;

signals:
    void enabledChanged();
    void busyChanged();
    void layersChanged();
    void finished(int succeeded, int failed);
};
```

### C++ — `FleetGeoController` (novo, `src/MissionManager/FleetGeoController.h`)

```cpp
/// Sends the plan's fence and one rally point per vehicle (spaced on a line or grid) to every connected vehicle
class FleetGeoController : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    Q_MOC_INCLUDE("PlanMasterController.h")
    Q_PROPERTY(QmlObjectListModel* results READ results CONSTANT)  // FleetGeoResult objects
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)

public:
    explicit FleetGeoController(QObject* parent = nullptr);

    /// Slot coordinates for count vehicles around center, from the BeSwarmFleetSettings rally values
    Q_INVOKABLE QVariantList rallySlots(const QGeoCoordinate& center, int count) const;
    Q_INVOKABLE void sendToFleet(PlanMasterController* plan, bool enableFence);
    Q_INVOKABLE void retry(int vehicleId);

    static QList<QGeoCoordinate> slotCoordinates(const QGeoCoordinate& center, int count, double spacingM, bool grid,
                                                 double directionDeg, double altitudeM);
    /// Rally point sent to sysId in this session; invalid when none
    static QGeoCoordinate expectedRallySlot(int sysId);
    /// Outcome of the last fence sent to sysId in this session: -1 none, 0 failed, 1 sent
    static int fenceSentState(int sysId);

    static constexpr int kSendTimeoutMs = 15000;

signals:
    void busyChanged();
    void finished(int succeeded, int failed);
};

/// One vehicle in the outcome of sendToFleet
class FleetGeoResult : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Created by FleetGeoController")
    Q_PROPERTY(int vehicleId READ vehicleId CONSTANT)
    Q_PROPERTY(int slot READ slot CONSTANT)                       // 1-based
    Q_PROPERTY(State fenceState READ fenceState NOTIFY changed)
    Q_PROPERTY(State rallyState READ rallyState NOTIFY changed)
    Q_PROPERTY(QString detail READ detail NOTIFY changed)

public:
    enum class State { Waiting, Sending, Done, Failed };
    Q_ENUM(State)
    // getters; signal changed()
};
```

### C++ — pós-voo

`OnboardLogController` ganha, público e não invocável: `void setVehicle(Vehicle* vehicle);` (deixa de seguir o veículo
ativo e passa a usar `vehicle`). `MAVLinkProtocol` ganha, público (B13, sem stub na Onda 3):
`bool copyCurrentLog(const QString& destination, QString* errorString) const;` (regra LG6).

Novo `src/AnalyzeView/OnboardLogs/FleetLogDownloader.h`:

```cpp
/// Downloads the latest flight of every connected vehicle: autopilot log over MAVLink, SBC files over HTTP
class FleetLogDownloader : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QmlObjectListModel* vehicles READ vehicles CONSTANT)  // FleetLogVehicle objects
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(QString folder READ folder NOTIFY folderChanged)
    Q_PROPERTY(QString tlogText READ tlogText NOTIFY tlogChanged)  // e.g. "telemetry.tlog · 12 MB" or the reason
    Q_PROPERTY(bool tlogDone READ tlogDone NOTIFY tlogChanged)

public:
    explicit FleetLogDownloader(QObject* parent = nullptr);
    Q_INVOKABLE void downloadLatestFlight();
    Q_INVOKABLE void cancel();

    static constexpr int kHttpTimeoutMs = 10000;

signals:
    void busyChanged();
    void folderChanged();
    void tlogChanged();
    void finished();
};

/// One vehicle in FleetLogDownloader
class FleetLogVehicle : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Created by FleetLogDownloader")
    Q_PROPERTY(int vehicleId READ vehicleId CONSTANT)
    Q_PROPERTY(QString autopilotText READ autopilotText NOTIFY changed)  // e.g. "#12 · 14:31 · 34 MB"
    Q_PROPERTY(State autopilotState READ autopilotState NOTIFY changed)
    Q_PROPERTY(double autopilotProgress READ autopilotProgress NOTIFY changed)  // 0..1
    Q_PROPERTY(QString sbcText READ sbcText NOTIFY changed)
    Q_PROPERTY(State sbcState READ sbcState NOTIFY changed)
    Q_PROPERTY(double sbcProgress READ sbcProgress NOTIFY changed)

public:
    enum class State { Waiting, Listing, Downloading, Done, Failed, Skipped };
    Q_ENUM(State)
    // getters; signal changed()
};
```

Novo `src/Vehicle/FleetOperatorLog.h` (singleton, também modelo de lista):

```cpp
/// What the operator did to the fleet, written to a CSV file as it happens
class FleetOperatorLog : public QAbstractListModel
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(QString filePath READ filePath CONSTANT)
    Q_PROPERTY(int count READ count NOTIFY countChanged)

public:
    enum Roles { TimeRole = Qt::UserRole + 1, ActionRole, VehiclesRole, ResultRole };

    static FleetOperatorLog* instance();
    static FleetOperatorLog* create(QQmlEngine*, QJSEngine*);

    void record(const QString& action, const QList<int>& vehicleIds, const QString& result);
    Q_INVOKABLE void recordFromQml(const QString& action, const QVariantList& vehicleIds, const QString& result);
    /// Copies today's file to path; returns the error or an empty string
    Q_INVOKABLE QString exportCsv(const QString& path) const;

signals:
    void countChanged();
};
```

Roles QML: `time` (`"hh:mm:ss"`), `action`, `vehicles` (`"1, 2, 3"` ou `qsTr("fleet")` sem ids), `result`.

### Regras de comportamento da fase 2 (B implementa, C exibe, D testa a UI)

Configurações (B8):

- **K1** `BeSwarmFleetSettings` lê tudo de `QSettings` no construtor e grava a cada setter (só quando o valor muda).
  `vehicleColor(id)`: cor gravada em `colors/<id>`; sem cor e `autoColors` → `autoPalette()[(id - 1) % 12]`
  (id ≤ 0 → índice 0); sem cor e sem `autoColors` → `QColor()` (inválida; o QML usa a cor normal).
- **K2** `sbcLogUrl(id, hostname)`: override de `sbcLogUrl/<id>` se houver; senão `sbcLogUrlTemplate` com `{hostname}`
  trocado por `hostname` e `{sysid}` por `id`; template que usa `{hostname}` com `hostname` vazio → `QString()`.
- **K3** `colorEntries`: um mapa `{ sysId, color }` por id com cor gravada, em ordem crescente.

SBC (B7):

- **S1** `Vehicle::_mavlinkMessageReceived`: mensagem com `message.compid == MAV_COMP_ID_ONBOARD_COMPUTER` e `_sbc` não
  nulo → `_sbc->handleMessage(message)`, antes do tratamento de hoje (que continua igual). Em
  `Vehicle::_textMessageReceived`, `componentid == MAV_COMP_ID_ONBOARD_COMPUTER` → `_sbc->setLastMessage(text)`.
- **S2** `HEARTBEAT` do componente 191: `system_status` `MAV_STATE_ACTIVE` → `Running`; `MAV_STATE_CRITICAL`,
  `MAV_STATE_EMERGENCY`, `MAV_STATE_FLIGHT_TERMINATION` → `Error`; qualquer outro → `Idle`. Reinicia o timer de perda
  (`kLostTimeoutMs`, single shot). Tempo esgotado → `Lost`. Antes do 1º heartbeat → `None`. `stateChanged` só quando
  muda.
- **S3** `ONBOARD_COMPUTER_STATUS`: `cpuTemperatureC` = maior `temperature_core[i]` válido (≠ `INT8_MAX`) ou, sem
  nenhum, `temperature_board` se ≠ `INT8_MAX`, senão NaN; `cpuLoadPct` = média dos `cpu_cores[i]` válidos (≠
  `UINT8_MAX`), senão -1; `ramUsedMiB`/`ramTotalMiB` = `ram_usage`/`ram_total` (0 total → -1 nos dois);
  `diskUsedPct` = `storage_usage[0] * 100 / storage_total[0]` arredondado (total 0 → -1); `uptimeSec` = `uptime / 1000`.
  Emite `statusChanged()`.
- **S4** `COMPONENT_INFORMATION_BASIC`: `softwareVersion`, `hostname` (de `model_name`) e `serialNumber` lidos como
  texto terminado em zero (`QString::fromLatin1(campo, qstrnlen(campo, sizeof(campo)))`). Emite `infoChanged()`.
  `logUrl()` = `BeSwarmFleetSettings::instance()->sbcLogUrl(vehicle->id(), hostname)`; também emite `infoChanged()`
  quando `BeSwarmFleetSettings::sbcChanged` dispara.
- **S5** Comandos, todos com `vehicle->sendMavCommandWithHandler(&info, MAV_COMP_ID_ONBOARD_COMPUTER, ...)`:
  `startScript` → `MAV_CMD_USER_1`; `stopScript` → `MAV_CMD_USER_2`; `restartScript` → `MAV_CMD_USER_3`; `reboot` →
  `MAV_CMD_PREFLIGHT_REBOOT_SHUTDOWN` com `param1 = 0`, `param2 = 0`, `param3 = 1`. O resultado emite
  `commandFinished(nome, aceito)` (nomes `"start"`, `"stop"`, `"restart"`, `"reboot"`), grava no registro do operador
  (`"SBC: <nome> script"` ou `"SBC: reboot"`, o id, `"accepted"`/`"failed"`) e, se falhou,
  `QGC::showAppMessage(tr("Vehicle %1 SBC did not accept: %2").arg(id).arg(nome))`.

IDs repetidos (B8):

- **DUP1** O detector liga `MAVLinkProtocol::messageReceived`. Para `HEARTBEAT` com `autopilot != MAV_AUTOPILOT_INVALID`
  e `compid == MAV_COMP_ID_AUTOPILOT1`, alimenta um `HeartbeatCounter` por `(link, sysid)` com `message.seq` e
  `QDateTime::currentMSecsSinceEpoch()`. `add()` descarta o que tem mais de `kWindowMs` e retorna se sobraram ao menos
  `kDistinctThreshold` números de sequência distintos (um piloto automático manda 1 heartbeat por segundo; dois com o
  mesmo id mandam o dobro; o mesmo pacote repetido conta uma vez só). Verdadeiro → id marcado como repetido.
- **DUP2** `VehicleLinkManager::_addLink(link)` passa a emitir o sinal novo `linkAdded(LinkInterface* link)` depois de
  incluir o link (B edita `VehicleLinkManager.h`/`.cc`). O detector liga esse sinal de cada veículo novo
  (`MultiVehicleManager::vehicleAdded`). Se o veículo já tinha outro link: manda `MAV_CMD_REQUEST_MESSAGE`
  (`param1 = MAVLINK_MSG_ID_AUTOPILOT_VERSION`) só por esse link novo (`COMMAND_LONG` montado e enviado com
  `link->writeBytesThreadSafe`) e compara o `uid` (e o `uid2`, se o `uid` for 0) do `AUTOPILOT_VERSION` que chegar
  **por esse link** com o primeiro recebido daquele id. Diferentes e os dois não nulos → id repetido. O primeiro `uid`
  de cada id é o do primeiro `AUTOPILOT_VERSION` visto do componente 1.
- **DUP3** Id marcado: entra em `duplicateIds`, `duplicateIdsChanged()`, uma vez por marcação
  `QGC::showAppMessage(tr("Two vehicles are using MAV_SYSID %1. Change SYSID_THISMAV on one of them.").arg(id))` e
  `AudioOutput::instance()->say(tr("Warning: two vehicles use ID %1").arg(id))` (fala da frota, não passa pelo mudo do
  veículo). Sai da lista quando nenhuma das duas condições se repete por `kClearAfterMs`.

Go/No-Go (B9):

- **GO1** O modelo liga `MultiVehicleManager::vehicleAdded/vehicleRemoved` (refaz as linhas) e um `QTimer` de
  `kRefreshIntervalMs` que chama `refresh()`; `refresh()` reavalia todas as linhas, emite `dataChanged` e
  `resultsChanged()` e guarda `updated`. Limites de `BeSwarmFleetSettings`.
- **GO2** Verificações por veículo (`text` curto, `detail` com a explicação):

  | key | Fail | Warn | Ok (`text`) |
  | --- | --- | --- | --- |
  | `link` | comunicação perdida (`"lost"`) ou perda ≥ `linkLossFailPct` | perda ≥ `linkLossWarnPct` | `"<perda>%"` |
  | `id` | `duplicateDetector()->isDuplicate(id)` (`"duplicate"`) | — | `"unique"` |
  | `firmware` | `!fleetFirmwareSupported()` | `firmwareLabel` diferente do mais comum na frota | versão |
  | `sbc` | `Lost` (`"SBC lost"`) ou `Error` (`"error"`) | `None` (`"no SBC"`), temperatura ≥ `sbcTemperatureWarnC`, versão diferente da mais comum entre os SBCs | `"running"`/`"idle"` |
  | `gps` | `lock` < 3, satélites < `warnSatellites` ou HDOP > `failHdop` | satélites < `minSatellites` ou HDOP > `maxHdop` | `"<n> sats"` |
  | `battery` | % < `batteryFailPct` ou `chargeState` ≥ `MAV_BATTERY_CHARGE_STATE_CRITICAL` | % < `batteryWarnPct` | `"<n>%"` |
  | `sensors` | sensor presente, habilitado e não saudável (bits do `SYS_STATUS`, menos `MAV_SYS_STATUS_PREARM_CHECK`) | — | `"OK"` |
  | `arming` | readiness `NotReady` (`detail` = `prearmReasons` unidos por "; ") | — | `"ready"` |
  | `home` | `homePosition()` inválida | — | `"set"` |
  | `params` | — | perfil atual e `differenceCount > 0` (`"<n> differ"`) | `"= profile"` ou `"no profile"` |
  | `fence` | — | `FENCE_ENABLE` ≠ 1, nenhum polígono/círculo no `geoFenceManager()` ou `fenceSentState == 0` | `"on"` |
  | `rally` | — | `expectedRallySlot` válido e o veículo sem exatamente 1 rally point a até 0,5 m dele | `"slot <n>"` ou `"not used"` |

  GPS: fatos `lock`, `count` e `hdop` do grupo `gps` do veículo; bateria: fatos `percentRemaining` e `chargeState` da
  1ª bateria (valor desconhecido → `Unknown`, texto `"—"`); nomes de sensores de `QGCMAVLink` para o `detail`.
  Readiness `Unknown`/`Syncing` → `Unknown`. Veículo com comunicação perdida: `link` Fail e o resto `Unknown`.
- **GO3** Resultado: armado → `InFlight` (as verificações continuam visíveis); senão algum `Fail` → `NoGo`; senão algum
  `Warn` ou `Unknown` → `Check`; senão `Go`. `fleetResult` = o pior entre os que não estão em voo (`NoGo` > `Check` >
  `Go`); todos em voo → `InFlight`; sem veículos → `Check`.

Perfis (B10):

- **PF1** Arquivos em `profileDirectory()` = `<savePath do AppSettings>/BeSwarm/Profiles/`, um `<nome>.json` por perfil:
  `{ "version": 1, "firmware": "ArduCopter 4.7.0", "vehicleClass": "MultiRotor", "created": "<ISO 8601>", "source":
  "Vehicle 3", "parameters": [ { "componentId": 1, "name": "WP_SPD", "rawValue": 8, "mavType": 9, "rawUnits": "m/s" } ] }`.
  Nome inválido (vazio, `/`, `\`, `:`) ou já existente → erro `tr("Invalid or existing profile name")`.
- **PF2** `createFromVehicle(nome, v)`: todos os parâmetros do componente padrão (gravados como `componentId` 1) e do
  componente 191 (se o veículo tiver), menos os de `isExcluded`, com `rawValue`, tipo e `rawUnits` do fato.
- **PF3** `importParamsFile`: linhas que começam com `#` ignoradas; formato QGC (`sysid<TAB>compid<TAB>nome<TAB>valor<TAB>tipo`;
  compid 191 vira 191, qualquer outro vira 1) ou formato Mission Planner (`nome,valor`, componente 1, tipo float);
  `rawUnits` vazio. `exportParamsFile`: formato QGC com sysid 1, cabeçalho `# BeSwarm profile <nome>`.
- **PF4** `differenceCount` e as mudanças do "Apply profile": para cada entrada não excluída, o veículo resolve o nome
  com `FleetParameterController::resolveParameterName` (regra P4) no componente da entrada (1 → padrão, 191 → 191).
  Não aplicável: classe de veículo diferente da do perfil (`tr("Different vehicle type")`), nome não encontrado
  (`tr("Not on this vehicle")`), somente leitura, ou `rawUnits` da entrada não vazio e diferente do fato
  (`unitsMismatchReason`). Diferente = mesma comparação da regra CP3.
- **PF5** `FleetParameterCompareModel` com `profileName`: linhas = entradas do perfil no `componentId` escolhido, não
  excluídas e que passam pela busca, em ordem alfabética; `sourceValue` = valor da entrada (P7, com as unidades da
  entrada); colunas = **todos** os veículos conectados; cada célula comparada com a entrada (PF4); `differences` de
  cada coluna = quantas células `Different`. Sem `profileName` e com `componentId` 191: igual à fase 1, nos parâmetros
  do componente 191.
- **PF6** Exclusões padrão (curinga `*`, comparação sem diferenciar maiúsculas): `SYSID_THISMAV`, `SYSID_*`,
  `COMPASS_OFS*`, `COMPASS_DIA*`, `COMPASS_ODI*`, `COMPASS_MOT*`, `COMPASS_DEV_ID*`, `COMPASS_PRIO*`, `INS_ACC*`,
  `INS_GYR*`, `INS_ACCOFFS*`, `INS_ACCSCAL*`, `INS_GYROFFS*`, `RC*_MIN`, `RC*_MAX`, `RC*_TRIM`, `BATT*_AMP_OFFSET`,
  `BATT*_AMP_PERVLT`, `BATT*_VOLT_MULT`, `STAT_*`, `SERIAL*_PROTOCOL`, `SERIAL*_BAUD`, `RTL_ALT_M` (das camadas de
  altitude).
- **PA1** `FleetProfileApplyController::prepare(nome)`: um `FleetProfileApplyVehicle` por veículo conectado, na ordem de
  `vehicles()`, com as mudanças de PF4 (`currentText`/`newText` no formato de P7) e os não aplicáveis; `selected` =
  existe mudança.
- **PA2** `apply()`: para cada veículo selecionado e cada mudança, o mesmo envio com confirmação da regra P8
  (`convertAndValidateRaw`, `setRawValue`, `_paramSetSuccess`/`_paramSetFailure`, `kApplyTimeoutMs`, veículo
  removido). B pode extrair a parte comum de P8 num auxiliar privado usado pelos dois controladores.
- **PA3** No fim: `finished(ok, falhas)`, `QGC::showAppMessage(tr("Profile \"%1\": %2 of %3 values set on %4
  vehicles.").arg(nome).arg(ok).arg(ok + falhas).arg(veículos))` e uma linha `tr("Vehicle %1: %2 (%3)")` por falha
  (`id`, parâmetro, motivo); registro do operador `"Apply profile <nome>"`.

Opções de segurança (B11):

- **T1** `targetVehicleIds` não vazio: a fotografia de veículos de todo comando da frota (G1–G6 e F1) fica limitada a
  esses ids que estão conectados. Vazio = todos (comportamento da fase 1).
- **ST1** `staggerIntervalMs > 0` e comando `Takeoff` ou `Land`: as entradas `Pending` são ordenadas por id e a de
  posição `i` só começa (1º envio, passo Mode do Takeoff) depois de `i * staggerIntervalMs`; até lá o status é
  `qsTr("%1: starts in %2 s")` (`Pending` com `attempt = 0`). Reenvios contam a partir do começo de cada veículo.
  `cancel()` e comando novo cancelam os que não começaram. RTL, Reboot e ForceArm nunca são escalonados.
- **L1** `FleetRtlLayers::enable(base, step)`: veículos conectados ordenados por id; o de posição `i` recebe
  `base + i * step`. Antes de escrever, se `BeSwarmFleetSettings` não tem `rtlOriginal/<id>`, grava o `RTL_ALT_M`
  atual dele. Escreve `RTL_ALT_M` com confirmação (como P8, `kWriteTimeoutMs`); veículo sem `RTL_ALT_M` → falha
  `"RTL_ALT_M not found"`. `enabled = true`; grava `returnMode = "layers"`; `layersChanged()`;
  `finished(ok, falhas)` e mensagem do app só quando houver falha; registro do operador.
- **L2** Veículo que conecta (parâmetros prontos) com `enabled`: recebe a próxima camada livre (maior índice + 1), pelo
  mesmo caminho de L1.
- **L3** `disable()`: para cada veículo conectado com `rtlOriginal/<id>`, escreve o valor guardado e, confirmado,
  apaga a chave. `enabled = false`; `returnMode = "same"`. Veículo que conecta depois, com `returnMode = "same"` e
  `rtlOriginal/<id>` guardado, recebe o valor guardado (assim um reinício do programa não deixa camadas esquecidas).
- **L4** No início do programa com `returnMode = "layers"`: `enabled = true` e cada veículo que conecta segue L2.

Cerca e rally (B12):

- **GF1** `slotCoordinates(centro, n, espaçamento, grade, direção, altitude)`: linha → ponto `k` (0..n-1) a
  `(k - (n - 1) / 2.0) * espaçamento` metros do centro no rumo `direção` (deslocamento negativo = rumo + 180°);
  grade → `colunas = ceil(sqrt(n))`, `linhas = ceil(n / colunas)`, ponto `k` na coluna `k % colunas` e linha
  `k / colunas`, centrados (`(coluna - (colunas - 1) / 2.0) * espaçamento` no rumo `direção` e
  `(linha - (linhas - 1) / 2.0) * espaçamento` no rumo `direção + 90°`). Altitude relativa = `altitude`. Usar
  `QGeoCoordinate::atDistanceAndAzimuth`.
- **GF2** `sendToFleet(plan, enableFence)`: veículos conectados ordenados por id; o de posição `i` recebe o slot
  `i + 1`. Centro = 1º rally point do plano (`plan->rallyPointController()`); sem nenhum → não faz nada e
  `QGC::showAppMessage(tr("Place one rally point in the plan as the centre of the fleet rally points."))`. Para cada
  veículo: `geoFenceManager()->sendToVehicle(breachReturn, polígonos, círculos)` com os do `geoFenceController()` do
  plano; se `enableFence`, `FENCE_ENABLE = 1` com confirmação (P8); `rallyPointManager()->sendToVehicle({ RallyPointData
  { slot } })`. Estado de cada parte por `sendComplete(bool error)` do gerenciador, com `kSendTimeoutMs`. Guarda
  `expectedRallySlot` e `fenceSentState` por id (memória da sessão).
- **GF3** No fim: `finished(ok, falhas)` (um veículo conta como ok se cerca e rally deram certo), mensagem do app com
  `tr("Fence and rally: %1 of %2 vehicles.").arg(ok).arg(total)` e registro do operador. `retry(id)` reenvia só para
  aquele veículo, no mesmo slot.

Pós-voo (B13):

- **LG1** `downloadLatestFlight()`: pasta = `<savePath>/BeSwarm/Flights/<yyyy-MM-dd_HHmm>/` (hora do início do log mais
  recente entre os veículos; sem hora conhecida, a hora atual). Um `FleetLogVehicle` por veículo conectado; cada
  veículo em paralelo, em `Vehicle_<id>/autopilot/` e `Vehicle_<id>/sbc/`.
- **LG2** Lista do piloto automático: um `OnboardLogController` por veículo com `setVehicle(v)` e `refresh()`; quando
  `requestingList` volta a `false`, a entrada de maior `id` é "o último voo" (hora = `time` dela, se válida). Veículo
  armado → `Skipped` com texto `tr("armed: land first")` (e nada do SBC é baixado).
- **LG3** Lista do SBC, em paralelo com LG2: sem `sbc()->logUrl()` → parte do SBC `Skipped`
  (`tr("no SBC log address")`). Senão `GET` da URL (página de listagem do `python -m http.server`), links `href="..."`
  que não terminam em `/` nem começam com `?`, `#` ou `..`; `HEAD` de cada um para `Last-Modified`. Cada pedido com
  `kHttpTimeoutMs`; erro → parte do SBC `Failed` com o motivo.
- **LG4** Escolha do `.bin`: com as duas listas prontas, se o SBC tem arquivos `.bin` (sem diferenciar maiúsculas)
  modificados a partir de 5 min antes da hora do último voo (sem essa hora: o `.bin` mais recente do SBC), eles são
  baixados por HTTP para `autopilot/`, o `autopilotText` termina em `tr(" · via SBC")` e o download por MAVLink **não**
  acontece. Senão, `download(<pasta autopilot>)` só da entrada do último voo (progresso pelo `status` das entradas).
- **LG5** Arquivos do SBC: os outros arquivos (não `.bin`) modificados a partir de 5 min antes da hora do último voo
  (sem essa hora, todos) vão para `sbc/`.
- **LG6** tlog: depois que todos os veículos terminam, `MAVLinkProtocol::instance()->copyCurrentLog(<pasta do
  voo>/telemetry.tlog, &erro)`. Esse método novo (público, B13) faz `flush()` do log temporário aberto e copia o que
  já foi gravado (um arquivo só, com todos os drones; o original continua aberto e será salvo como hoje); sem log aberto
  retorna `false` com `tr("no telemetry log is being recorded")`. `tlogText` = `tr("telemetry.tlog · %1 MB")` ou o erro;
  `tlogDone` = sucesso.
- **LG7** No fim: `finished()`, registro do operador `"Fleet logs"` com `tr("%1 of %2 vehicles").arg(ok).arg(total)`.
- **OL1** `FleetOperatorLog`: arquivo `<savePath>/BeSwarm/OperatorLog/<yyyy-MM-dd>.csv`, uma linha por `record()`
  (`hora ISO;ação;ids separados por espaço;resultado`, com aspas quando houver `;`), aberto e fechado a cada linha
  (nada se perde se o programa fechar). O modelo guarda as linhas desta execução, a mais nova no fim.
- **OL2** Quem grava (ação, resultado): `FleetCommandController` ao terminar (ação `"RTL"`, `"Land"`,
  `"Takeoff <altitude> m"`, `"Reboot"` ou `"Force arm"`, mais `" (one by one, <n> s)"` quando escalonado; veículos =
  os da fotografia; resultado = `tr("%1 of %2 confirmed")` com os `Succeeded` e os que não ficaram `Skipped`);
  `FleetParameterController::finished` (`"Set <nome> = <valor>"`); `FleetProfileApplyController` (PA3);
  `FleetRestartController::restartFinished` (`"Restart All"`, `"all vehicles forgotten"`); `FleetGeoController`
  (GF3); `VehicleSbc` (S5); `FleetRtlLayers` (L1/L3: `"RTL layers on"`/`"RTL layers off"`); a janela Go/No-Go ao
  abrir (`"Go/No-Go"`, `"GO"`/`"CHECK"`/`"NO-GO"` e os veículos NO-GO); `FleetLogDownloader` (LG7).

### QML da fase 2 (C implementa, D testa)

Painel de frota (`FlyViewFleetPanel.qml`, C5 e C8):

- **Etiqueta SBC** (C5): na 2ª linha do veículo, logo depois de `fleetArmableButton_<id>`, `fleetSbcButton_<id>`: o mesmo
  desenho de etiqueta, com a bolinha `fleetSbcDot_<id>` (`property string sbcStatus`), o texto `qsTr("SBC")` e a seta
  "▾". `sbcStatus` e cor: sem `vehicle.sbc` ou `None` → `"none"`, `qgcPal.colorGrey`; `Lost` → `"lost"`,
  `qgcPal.colorRed`; `Error`, temperatura ≥ `BeSwarmFleetSettings.sbcTemperatureWarnC` ou `softwareVersion` diferente da
  mais comum entre os SBCs da frota → `"warning"`, `qgcPal.colorOrange`; `Idle` → `"idle"`, `qgcPal.colorBlue`;
  `Running` → `"running"`, `qgcPal.colorGreen`. Clique → `sbcPopup.openFor(vehicle, fleetSbcButton_<id>)`.
- **Balão do SBC** (C5): `src/FlyView/FleetSbcPopup.qml`, mesmo esqueleto, posição, largura, escala e fechamento do
  `FleetArmReasonPopup` (`objectName: "fleetSbcPopup"`, `openFor(vehicle, anchorItem)`). Conteúdo: bolinha + título
  `fleetSbcTitle` `qsTr("Vehicle %1 · SBC").arg(id)` + fechar; `GridLayout` de 2 colunas `fleetSbcDetails` com as
  linhas `qsTr("Script")` (estado: `qsTr("running")`, `qsTr("idle")`, `qsTr("error")`, `qsTr("lost")`,
  `qsTr("no SBC")`), `qsTr("Last message")` (`lastMessage`), `qsTr("Script version")` (`softwareVersion`, mais
  `qsTr(" · fleet uses %1")` quando difere, em `qgcPal.warningText`), `qsTr("Host")` (`hostname` · `serialNumber`),
  `qsTr("CPU")` (`"%1% · %2 °C"`, em `qgcPal.errorText` a partir do limite), `qsTr("Memory")`
  (`qsTr("%1 of %2 MB")`), `qsTr("Disk")` (`qsTr("%1% used")`), `qsTr("Up for")` (`"%1 h %2 min"`); valores
  desconhecidos como `"—"`. Botões `fleetSbcStart` `qsTr("Start script")`, `fleetSbcStop` `qsTr("Stop script")`,
  `fleetSbcRestart` `qsTr("Restart script")`, `fleetSbcReboot` `qsTr("Reboot SBC…")` (abre
  `QGroundControl.showMessageDialog(mainWindow, qsTr("Reboot SBC"), qsTr("Reboot the SBC of Vehicle %1? Its script
  stops until the SBC is back."), Dialog.Cancel | Dialog.Ok, () => vehicle.sbc.reboot())`) e `fleetSbcMessages`
  `qsTr("Messages of Vehicle %1")` → `close()` e `mainWindow.showFleetMessages(id)`. Os quatro primeiros desabilitados
  com `sbcStatus` `"none"` ou `"lost"`.
- **Cor do veículo** (C5): cor = `BeSwarmFleetSettings.vehicleColor(id)`; inválida (sem cor) → nada muda. Linha do
  veículo: faixa `fleetColorStripe_<id>` (`Rectangle` na borda esquerda, largura `ScreenTools.defaultFontPixelWidth *
  0.6 * contentScale`, cantos do cartão) e o conteúdo deslocado para a direita da faixa. Mapa:
  `src/FlightMap/MapItems/VehicleMapItem.qml` aplica `MultiEffect` (`QtQuick.Effects`) sobre o ícone, com
  `colorization: 0.9` e `colorizationColor` = a cor, só quando há cor válida.
- **ID repetido** (C5): veículo em `QGroundControl.multiVehicleManager.duplicateDetector.duplicateIds` → borda
  `qgcPal.colorRed` de `2` px no cartão e a linha `fleetDuplicateText_<id>` (`qgcPal.errorText`, negrito, ícone de aviso)
  `qsTr("Two vehicles use MAV_SYSID %1").arg(id)`. Faixa `fleetDuplicateBanner` em `FlyViewWidgetLayer.qml`, no topo e
  centro do Fly View, fundo `qgcPal.colorRed`, texto branco: `qsTr("Two drones are using MAV_SYSID %1. The ground
  station sees them as one vehicle and mixes their data. Land one of them, change its SYSID_THISMAV and reboot it.")`
  com os ids unidos por ", "; visível com a lista não vazia.
- **Botão Go/No-Go** (C6): `fleetGoNoGoButton` no cabeçalho, antes de `fleetMessagesButton`, ícone de lista de
  verificação de `/InstrumentValueIcons/` (procurar `checklist`/`clipboard`; sem ícone, o texto `"✓"`), clique →
  `mainWindow.showFleetGoNoGo()`.
- **Opções** (C8): `RowLayout` `fleetOptionsRow` logo acima de `fleetRtlRow`, três botões iguais em largura
  (`fleetTargetChip`, `fleetReturnChip`, `fleetTakeoffChip`), cada um com um rótulo pequeno (`qsTr("Target")`,
  `qsTr("Return")`, `qsTr("Takeoff / land")`) e o valor com "▾". Valor diferente do padrão → borda e fundo
  `qgcPal.colorBlue` (fundo com `opacity` 0,22) e negrito. Valores: Target `qsTr("All")`, `qsTr("Group %1")`,
  `qsTr("Selected")`; Return `qsTr("Same altitude")`, `qsTr("Layers +%1 m").arg(layerStepM)`; Takeoff/land
  `qsTr("Together")`, `qsTr("Every %1 s").arg(staggerIntervalSec)`. Clique abre um `QGCMenu` (ou `Popup` com a mesma
  aparência) com as opções e as explicações do mockup; Target tem também `qsTr("Edit groups…")` →
  `fleetGroupsDialogFactory.open()`; Return com "Layers" tem dois `QGCTextField` (base e passo) e a nota
  `qsTr("Writes RTL_ALT_M on every drone now; \"Same altitude\" puts the old values back.")`.
- **Efeito das opções** (C8): `fleetController.targetVehicleIds` = `[]` (All), os ids conectados com
  `BeSwarmFleetSettings.vehicleGroup(id) === g` (Group g) ou os ids de
  `QGroundControl.multiVehicleManager.selectedVehicles` (Selected), recalculado quando veículos, grupos ou seleção
  mudam; `fleetController.staggerIntervalMs` = `takeoffLandMode === "oneByOne" ? staggerIntervalSec * 1000 : 0`;
  escolher "Layers" → `FleetRtlLayers.enable(base, passo)`; "Same altitude" → `FleetRtlLayers.disable()`. Texto dos
  botões de comando: `"ALL"` vira `qsTr("GROUP %1")` ou `qsTr("SELECTED")` (`fleetRtlAllButton` mostra
  `qsTr("RTL %1")` etc.; os `objectName` não mudam). Linha `fleetLayerText_<id>` (`qgcPal.colorBlue` claro) com
  `qsTr("RTL %1 m").arg(FleetRtlLayers.layerFor(id))` quando há camada e `qsTr("Group %1")` quando o veículo tem grupo,
  unidos por " · ". O aviso de FORCE ARM lista só os veículos do alvo.
- **Grupos** (C8): `src/FlyView/FleetGroupsDialog.qml`, `QGCPopupDialog` `fleetGroupsDialog`, título
  `qsTr("Fleet groups")`, `Dialog.Close`; uma linha por id conectado ou com cor gravada (ordem crescente): faixa da cor,
  `qsTr("Vehicle %1")` e quatro botões exclusivos `fleetGroup_<id>_A`, `_B`, `_C`, `_none` (`"—"`) →
  `BeSwarmFleetSettings.setVehicleGroup(id, g)`; nota `qsTr("Kept by MAV_SYSID between runs. A drone in no group only
  gets commands with Target = All.")`.

Janelas e menu (C6 e C10), todas como a janela de mensagens (janela do sistema, instância única em `MainWindow.qml`,
posição e tamanho salvos numa chave global própria, reabertura centralizada se a posição salva estiver fora das
telas):

- `src/FlyView/FleetGoNoGoWindow.qml` (C6): `objectName: "fleetGoNoGoWindow"`, título
  `qsTr("Go / No-Go - %1").arg(QGroundControl.appName)`, chave `FleetGoNoGoWindowGeometry`, função
  `mainWindow.showFleetGoNoGo()`. Ao abrir, grava no registro do operador (OL2). Conteúdo: `FleetGoNoGoModel`; faixa de
  resumo `fleetGoNoGoSummary` (`qsTr("Fleet")`, chip do `fleetResult`, `qsTr("%1 GO")`, `qsTr("%1 CHECK")`,
  `qsTr("%1 NO-GO")`, `qsTr("%1 in flight")` quando > 0, `qsTr("updated %1")` e `QGCButton`
  `fleetGoNoGoThresholdsButton` `qsTr("Thresholds…")`); tabela `fleetGoNoGoTable` com as colunas `qsTr("Drone")`,
  `qsTr("Result")` e uma por chave (`qsTr("Link")`, `qsTr("ID")`, `qsTr("Firmware")`, `qsTr("SBC")`, `qsTr("GPS")`,
  `qsTr("Battery")`, `qsTr("Sensors")`, `qsTr("Arming")`, `qsTr("Home")`, `qsTr("Params")`, `qsTr("Fence")`,
  `qsTr("Rally")`); linha `fleetGoNoGoRow_<id>` com faixa de cor e `qsTr("V%1")`; chip `fleetGoNoGoResult_<id>`
  (`"GO"` verde, `"CHECK"` laranja, `"NO-GO"` vermelho, `qsTr("In flight")` azul); célula
  `fleetGoNoGoCell_<id>_<key>` (`property int checkState`) com "✓" verde, "!" laranja, "✕" vermelho ou "—" cinza e o
  `text`; clique numa célula abre um `Popup` `fleetGoNoGoDetail` com `qsTr("Vehicle %1 · %2").arg(id).arg(coluna)`, o
  estado e o `detail`. Legenda embaixo:
  `qsTr("✓ GO · ! CHECK (look before flying) · ✕ NO-GO (do not fly). Click a cell for details.")`. "Thresholds…" abre
  `QGCPopupDialog` `fleetGoNoGoThresholdsDialog` com um `QGCTextField` por limite de `BeSwarmFleetSettings`
  (`objectName` = nome da propriedade + `"Field"`), validação numérica e `Dialog.Save | Dialog.Cancel`.
- `src/FlyView/FleetLogsWindow.qml` (C10): `objectName: "fleetLogsWindow"`, título
  `qsTr("Fleet logs - %1")`, chave `FleetLogsWindowGeometry`, função `mainWindow.showFleetLogs()`. `FleetLogDownloader`;
  botões `fleetLogsDownloadButton` `qsTr("Download the latest flight from every drone")` (desabilitado com `busy`),
  `fleetLogsCancelButton` `qsTr("Cancel")` (visível com `busy`) e `fleetLogsOpenFolderButton` `qsTr("Open folder")`
  (`Qt.openUrlExternally("file:///" + folder)`, visível com `folder`); tabela com `qsTr("Drone")`,
  `qsTr("Autopilot log")`, estado/progresso, `qsTr("SBC logs")`, estado/progresso por `FleetLogVehicle`
  (`fleetLogsRow_<id>`; o texto do piloto automático mostra " · via SBC" quando o `.bin` veio do SBC); abaixo da
  tabela, a linha `fleetLogsTlogRow`: `qsTr("Ground station telemetry (all drones)")`, `tlogText` e "✓" quando
  `tlogDone`; rodapé `qsTr("Saved to %1").arg(folder)`.
- `src/FlyView/FleetOperatorLogWindow.qml` (C10): `objectName: "fleetOperatorLogWindow"`, título
  `qsTr("Operator log - %1")`, chave `FleetOperatorLogWindowGeometry`, função `mainWindow.showOperatorLog()`. Tabela
  `fleetOperatorLogList` sobre `FleetOperatorLog` (`qsTr("Time")`, `qsTr("Action")`, `qsTr("Drones")`,
  `qsTr("Result")`), rolando para a última linha quando chega uma nova; `QGCButton` `fleetOperatorLogExportButton`
  `qsTr("Export CSV…")` (diálogo de arquivo do QGC, depois `exportCsv(caminho)`; erro → `showMessageDialog`); rodapé
  `qsTr("Written as it happens to %1").arg(FleetOperatorLog.filePath)`.
- `SelectViewDropdown.qml` (C10): depois de `toolbar_restartAll`, `SubMenuButton` `toolbar_fleetLogs`
  (`qsTr("Fleet Logs")`, `"/InstrumentValueIcons/download.svg"` ou o ícone de download que existir) e
  `toolbar_operatorLog` (`qsTr("Operator Log")`, ícone de lista que existir), cada um com
  `mainWindow.closeIndicatorDrawer()` e a função `show...` da janela.

Configurações (C5): `src/AppSettings/FleetSettingsPage.qml` (novo) e entrada em
`src/AppSettings/pages/SettingsPages.json` logo depois de "Fly View": `{ "name": "BeSwarm Fleet", "qml":
"FleetSettingsPage.qml", "icon": "qrc:/InstrumentValueIcons/navigation-more.svg" }` (ou outro ícone que exista), sem
`pageDefinition`. Conteúdo:

- `qsTr("Drone colors by MAV_SYSID")` e a explicação do mockup; tabela `fleetColorTable`: uma linha
  `fleetColorRow_<id>` por id em `colorEntries` ∪ ids conectados, com o id, o quadrado da cor (clique abre a paleta
  `fleetColorPalette`: as 12 cores de `autoPalette()` em grade de 6 colunas, a atual com borda branca; escolher →
  `setVehicleColor`), `qsTr("connected")`/`qsTr("not connected")` e `QGCButton` `qsTr("Remove")` →
  `removeVehicleColor`; `QGCButton` `fleetColorAddButton` `qsTr("+ Add MAV_SYSID")` (pede o número num
  `QGCTextField`, 1–255); `QGCCheckBox` `fleetAutoColorsCheck` `qsTr("Give unlisted ids an automatic color")`;
  nota em `qgcPal.warningText` `qsTr("Warn when two drones use the same MAV_SYSID (always on)")`.
- `qsTr("SBC logs")`: `QGCTextField` `fleetSbcLogTemplateField` com `sbcLogUrlTemplate` e a nota
  `qsTr("{hostname} is the host name the SBC reports; {sysid} is the MAV_SYSID.")`; por id, um campo de override
  (`fleetSbcLogOverride_<id>`) com placeholder = a URL que o template gera.

Perfis de parâmetros (C7), na aba "Compare vehicles" (`FleetParameterCompare.qml`):

- Linha de cima ganha: `QGCLabel` `qsTr("Compare with")` e `QGCComboBox` `parameterEditor_compareWith` (itens:
  `qsTr("Vehicle %1 (this)").arg(id)` e um `qsTr("Profile \"%1\"").arg(nome)` por perfil); escolher um perfil →
  `compareModel.profileName = nome` e `BeSwarmFleetSettings.currentProfile = nome`; botões exclusivos
  `parameterEditor_componentAutopilot` `qsTr("Autopilot")` e `parameterEditor_componentSbc` `qsTr("SBC")` →
  `compareModel.componentId` 1 ou 191; `QGCButton` `parameterEditor_manageProfiles` `qsTr("Manage profiles…")` e
  `QGCButton` `parameterEditor_applyProfile` `qsTr("Apply profile…")` (visível com perfil escolhido).
- Com perfil: a 2ª coluna vira `qsTr("Profile \"%1\"").arg(nome)` em `qgcPal.colorBlue` claro, todos os veículos viram
  colunas (com a faixa de cor), e uma linha `parameterEditor_compareDifferences` logo abaixo do cabeçalho mostra
  `differences` de cada coluna (`0` em verde, > 0 em laranja). "Set on all…" continua, usando o veículo da tela como
  origem.
- `src/QmlControls/FleetProfilesDialog.qml` (novo): `QGCPopupDialog` `parameterEditor_profilesDialog`, título
  `qsTr("Fleet parameter profiles")`, `Dialog.Close`. Esquerda: lista `parameterEditor_profileList` (nome e
  `info(nome)` resumido) e botões `qsTr("New from vehicle")` (menu com os veículos conectados; pede o nome),
  `qsTr("Load .params file…")`, `qsTr("Save as file…")`, `qsTr("Rename")`, `qsTr("Delete")` (com confirmação); erros
  em `showMessageDialog`. Direita: `qsTr("Never copied between drones")`, a nota do mockup e uma `QGCTextArea`
  `parameterEditor_profileExclusions` com `profileExclusions` uma por linha (salva ao fechar).
- `src/QmlControls/FleetProfileApplyDialog.qml` (novo): `QGCPopupDialog` `parameterEditor_profileApplyDialog`, título
  `qsTr("Apply profile \"%1\"").arg(nome)`, `Dialog.Save | Dialog.Cancel`, `FleetProfileApplyController` criado no
  `ParameterEditor.qml` (para sobreviver ao diálogo) com `prepare(nome)` ao abrir. Texto
  `qsTr("Autopilot and SBC parameters that differ from the profile. Calibration and ids are never copied.")`; por
  veículo: `QGCCheckBox` `parameterEditor_profileApplyVehicle_<id>` (desabilitado sem mudanças), faixa de cor,
  `qsTr("%1 changes").arg(n)` ou `qsTr("already equal (0 changes)")`, `qsTr("%1 not applicable").arg(n)` em
  `qgcPal.warningText`, e uma lista que abre com clique (`nome`, `atual → novo`). Embaixo
  `parameterEditor_profileApplyCount` `qsTr("Saves %1 values on %2 vehicles").arg(selectedChanges).arg(selectedVehicles)`
  e o aviso de voo. `acceptButtonEnabled: selectedChanges > 0`; `onAccepted: apply()`.

Cerca e rally (C9), na tela Plan:

- `PlanView.qml`: botão `planView_fleetGeoButton` `qsTr("Fleet fence & rally")` junto dos botões de arquivo/envio do
  Plan, visível com 2+ veículos, que abre/fecha o painel lateral `fleetGeoPanel` (`src/PlanView/FleetGeoPanel.qml`,
  novo) à direita do mapa, largura `ScreenTools.defaultFontPixelWidth * 40`.
- `FleetGeoPanel.qml`: `FleetGeoController { id: geo }`; título `qsTr("Fleet fence and rally")`; seção
  `qsTr("Fence")` com `qsTr("The fence of this plan (%1 polygons, %2 circles) goes to every drone.")` e
  `QGCCheckBox` `fleetGeoEnableFence` `qsTr("Enable the fence on every drone (FENCE_ENABLE = 1)")` (marcado);
  seção `qsTr("Rally points, one per drone")` com: centro (`qsTr("Centre")` = coordenada do 1º rally point do plano, ou
  `qsTr("place one rally point in the plan")` em `qgcPal.warningText`), `fleetGeoSpacing` (metros, mínimo 1),
  `fleetGeoLayoutLine`/`fleetGeoLayoutGrid` (exclusivos), `fleetGeoDirection` (graus), `fleetGeoAltitude` (metros),
  `qsTr("Order")` `qsTr("by MAV_SYSID")` — todos ligados a `BeSwarmFleetSettings` — e uma linha por veículo conectado
  (faixa de cor, `qsTr("Vehicle %1")`, `qsTr("slot %1")`); botão `fleetGeoSendButton`
  `qsTr("Send fence and rally to %1 drones").arg(n)` (desabilitado sem centro ou com `busy`) →
  `geo.sendToFleet(_planMasterController, fleetGeoEnableFence.checked)`.
- Prévia no mapa do Plan, com o painel aberto: um `MapQuickItem` por `geo.rallySlots(centro, n)` (círculo na cor do
  veículo do slot e o id dentro).
- Resultado: ao terminar, `QGCPopupDialog` `fleetGeoResultDialog`, título
  `qsTr("Fence and rally: %1 of %2 drones").arg(ok).arg(total)`, uma linha por `FleetGeoResult` (`fleetGeoResult_<id>`:
  faixa de cor, `qsTr("Vehicle %1")`, `"✓ fence"`/`"✕ fence"`, `"✓ rally slot %1"`/`"✕ rally"`, `detail`) e
  `QGCButton` `qsTr("Retry Vehicle %1")` por falha → `geo.retry(id)`.

## Onda 3 — coordenador (contrato da fase 2)

### Task 5: Contrato da fase 2

**Files:**

- Modify: `src/Vehicle/Vehicle.h` e `.cc` (`sbc`), `src/Vehicle/MultiVehicleManager.h` e `.cc` (`duplicateDetector`),
  `src/Vehicle/FleetCommandController.h` e `.cc` (duas propriedades, stub), `src/QmlControls/FleetParameterCompareModel.h`
  e `.cc` (duas propriedades, stub), `src/AnalyzeView/OnboardLogs/OnboardLogController.h` e `.cc` (`setVehicle`, stub),
  `src/Vehicle/CMakeLists.txt`, `src/QmlControls/CMakeLists.txt`, `src/MissionManager/CMakeLists.txt`,
  `src/AnalyzeView/OnboardLogs/CMakeLists.txt` (ou o `CMakeLists.txt` que lista `OnboardLogController.cc`)
- Create (`.h` e `.cc` de cada): `src/Vehicle/BeSwarmFleetSettings`, `src/Vehicle/VehicleSbc`,
  `src/Vehicle/FleetDuplicateIdDetector`, `src/Vehicle/FleetGoNoGoModel`, `src/Vehicle/FleetRtlLayers`,
  `src/Vehicle/FleetOperatorLog`, `src/QmlControls/FleetParameterProfiles` (com `FleetProfileApplyVehicle` e
  `FleetProfileApplyController` no mesmo par de arquivos), `src/MissionManager/FleetGeoController` (com
  `FleetGeoResult`), `src/AnalyzeView/OnboardLogs/FleetLogDownloader` (com `FleetLogVehicle`)

**Interfaces:**

- Produces: tudo da seção "Contrato da fase 2".

- [ ] **Step 1: Esperar** a Task 2 terminada (todos os commits da fase 1 em `feat/fleet-multivehicle`, testes e lint
  passando).
- [ ] **Step 2: Classes e propriedades** — aplicar o contrato com os stubs descritos nele. Corpos finais já nesta task:
  `Vehicle::sbc()`, `MultiVehicleManager::duplicateDetector()`, os `instance()`/`create()` dos singletons e os getters
  de `BeSwarmFleetSettings` com os padrões da tabela (sem ler `QSettings` ainda).
- [ ] **Step 3: CMake** — cada `.cc`/`.h` novo na lista de fontes do seu diretório, em ordem alfabética.
- [ ] **Step 4: Build, lint e commit** — PS-ENV + `cmake --build C:\gits\qgroundcontrol\build\Windows` (background),
  LINT-ENV + prek nos arquivos da task; mensagem `feat(fleet): add the phase 2 fleet interfaces`.
- [ ] **Step 5: Branches dos agentes** —
  `git -C C:\gits\qgroundcontrol\.claude\worktrees\fleet-core switch -C feat/fleet-multivehicle-core feat/fleet-multivehicle`
  e
  `git -C C:\gits\qgroundcontrol\.claude\worktrees\fleet-extras switch -C feat/fleet-multivehicle-uitests feat/fleet-multivehicle`
  (os commits antigos desses branches já estão na integração). Disparar B, C e D com os Briefs da fase 2, em
  background.

## Onda 4 — três agentes em paralelo (fase 2)

Mesmas regras da Onda 1: B em TDD no build Debug do worktree `fleet-core`; C no checkout principal com o build Release
(sem testes); D só escreve e commita os testes de UI (roda na Onda 5) e escreve o módulo Python do SBC (que tem lint e
pytest próprios). Testes novos com ArduCopter e `QSKIP` sem ArduPilot. A base `FleetTestBase` (B1) continua valendo e
pode ganhar helpers protegidos.

### Task B7 (agente B): SBC de cada veículo

**Files:**

- Modify: `src/Vehicle/VehicleSbc.cc` (e privados do `.h`), `src/Vehicle/Vehicle.cc` (S1),
  `src/Comms/MockLink/MockLink.h` e `.cc`, `test/Vehicle/CMakeLists.txt`
- Create: `test/Vehicle/VehicleSbcTest.h`, `test/Vehicle/VehicleSbcTest.cc`

**Interfaces:**

- Consumes: Contrato da fase 2; `Vehicle::sendMavCommandWithHandler`; `MockLink` com `OptionCompanionParams` (já manda
  o heartbeat do componente 191).
- Produces: regras S1–S5; no `MockLink`, públicos e só de teste: `setSbcSystemStatus(MAV_STATE)`,
  `setSbcSilent(bool)`, `sendSbcStatus(int cpuTemperatureC, int cpuLoadPct)`, `sendSbcInfo(const QString& version,
  const QString& hostname, const QString& serial)` e `sendSbcStatusText(const QString& text)`; comandos com
  `target_component == MAV_COMP_ID_ONBOARD_COMPUTER` (com o SBC ligado) vão para um `_handleSbcCommand` novo que
  responde `COMMAND_ACK` **pelo componente 191**: `MAV_CMD_USER_1` → aceito e status `ACTIVE`; `USER_2` → aceito e
  `STANDBY`; `USER_3` → aceito e `ACTIVE`; `PREFLIGHT_REBOOT_SHUTDOWN` com `param3 == 1` → aceito e 2 s em silêncio;
  outros → `MAV_RESULT_UNSUPPORTED`. O heartbeat do 191 passa a usar o status guardado e a respeitar `setSbcSilent`.

- [ ] **Step 1: Escrever os testes** (`VehicleSbcTest : public FleetTestBase`; o veículo ArduCopter com
  `OptionCompanionParams`, acrescentando ao `FleetTestBase` um helper `_connectVehicleWithSbc()`)

  ```cpp
  void _testStateFollowsHeartbeat();
  //   sbc = v->sbc(); QTRY state == Running; link->setSbcSystemStatus(MAV_STATE_STANDBY): QTRY Idle;
  //   MAV_STATE_CRITICAL: QTRY Error
  void _testLostAndBack();
  //   QTRY Running; link->setSbcSilent(true): QTRY Lost (kLostTimeoutMs + TestTimeout::longMs());
  //   setSbcSilent(false): QTRY Running
  void _testNoSbc();
  //   veículo sem OptionCompanionParams: QSignalSpy spy(sbc, &VehicleSbc::stateChanged); QVERIFY(!spy.wait(3000));
  //   state == None
  void _testStatusAndInfo();
  //   link->sendSbcStatus(81, 97): QTRY cpuTemperatureC == 81 e cpuLoadPct == 97
  //   link->sendSbcInfo("1.4.2", "bsw-pi-03", "10000000a3f2"): QTRY softwareVersion == "1.4.2", hostname, serialNumber
  //   logUrl() == "http://bsw-pi-03.local:25000/"
  void _testLastMessage();
  //   link->sendSbcStatusText("mission.py stopped"): QTRY lastMessage() == "mission.py stopped"
  void _testCommandsGoToTheSbc();
  //   link->clearReceivedMavCommandCounts(); QSignalSpy done(commandFinished)
  //   startScript(): QTRY receivedMavCommandCount(MAV_CMD_USER_1, MAV_COMP_ID_ONBOARD_COMPUTER) == 1;
  //   QTRY done.count() == 1 com ("start", true); QTRY state == Running
  //   stopScript(): USER_2, QTRY Idle; restartScript(): USER_3; reboot(): PREFLIGHT_REBOOT_SHUTDOWN com
  //   comp 191 == 1 e QTRY ("reboot", true)
  ```

  Registrar com `add_qgc_test(VehicleSbcTest LABELS Integration Vehicle TIMEOUT 240)`.

- [ ] **Step 2: Build e ver falhar** — `-R VehicleSbcTest`.
- [ ] **Step 3: Implementar S1–S5 e o MockLink.**
- [ ] **Step 4: Ver passar** — Esperado: PASS. Regressão: `-R "MockLink|ParameterManagerTest|ComponentInformation"` →
  sem falha nova.
- [ ] **Step 5: Lint e commit** — mensagem `feat(fleet): track the onboard SBC of every vehicle`.

### Task B8 (agente B): cores por MAV_SYSID, configurações e IDs repetidos

**Files:**

- Modify: `src/Vehicle/BeSwarmFleetSettings.cc`, `src/Vehicle/FleetDuplicateIdDetector.cc` (e privados dos `.h`),
  `src/Vehicle/VehicleLinkManager.h` e `.cc` (sinal `linkAdded`), `src/Comms/MockLink/MockConfiguration.h` e `.cc`,
  `src/Comms/MockLink/MockLink.cc` (uid), `test/Vehicle/CMakeLists.txt`
- Create: `test/Vehicle/BeSwarmFleetSettingsTest.h`/`.cc`, `test/Vehicle/FleetDuplicateIdDetectorTest.h`/`.cc`

**Interfaces:**

- Produces: regras K1–K3 e DUP1–DUP3; `MockConfiguration::setBoardUid(quint64)` / `boardUid()` (só teste), enviado no
  campo `uid` do `AUTOPILOT_VERSION` do MockLink.

Nos testes de configuração, isolar o `QSettings`: guardar o grupo `"BeSwarmFleet"` no `init()` e restaurar no
`cleanup()` (o mesmo cuidado de `FlyViewFleetPanelUITest` com a chave do painel).

- [ ] **Step 1: Escrever os testes**

  ```cpp
  // BeSwarmFleetSettingsTest : public UnitTest
  void _testDefaults();
  //   grupo vazio: autoColors, target "all", returnMode "same", layerBaseM 20, layerStepM 5, staggerIntervalSec 3,
  //   rallySpacingM 2, rallyLayout "line", minSatellites 10, batteryWarnPct 80, profileExclusions contém "SYSID_THISMAV"
  void _testColorsPersist();
  //   setVehicleColor(3, QColor("#ffd24d")); colorEntries == [{sysId 3, color #ffd24d}];
  //   uma 2ª instância (construtor privado acessível por friend de teste, ou reload()) lê a mesma cor
  //   removeVehicleColor(3): vehicleColor(3) == autoPalette()[2]; setAutoColors(false): vehicleColor(3) inválida
  void _testSbcLogUrl();
  //   sbcLogUrl(3, "bsw-pi-03") == "http://bsw-pi-03.local:25000/"; sbcLogUrl(3, "") == ""
  //   setSbcLogUrlOverride(3, "http://10.0.0.13:25000/logs/"): sbcLogUrl(3, "x") == override
  //   setSbcLogUrlTemplate("http://10.0.0.{sysid}:25000/"): sbcLogUrl(4, "") == "http://10.0.0.4:25000/"
  void _testGroupsAndRtlOriginals();
  //   setVehicleGroup(2, "A"): vehicleGroup(2) == "A"; setVehicleGroup(2, ""): ""
  //   setRtlOriginalAltitude(2, 15.0): 15.0; clearRtlOriginalAltitude(2): NaN

  // FleetDuplicateIdDetectorTest : public FleetTestBase
  void _testCounterOneVehicle();
  //   HeartbeatCounter c; seq 0..9 a cada 1000 ms: add() sempre false
  void _testCounterTwoVehicles();
  //   seq alternando de duas fontes (10, 200, 11, 201, ...) a cada 500 ms: add() verdadeiro antes de 5 s
  void _testCounterRepeatedPackets();
  //   cada seq entregue duas vezes no mesmo instante, 1 por segundo: sempre false
  void _testSameIdAcrossLinks();
  //   ArduCopter A com setBoardUid(0x1111); 2º MockLink com o mesmo sysid e setBoardUid(0x2222)
  //   (MockConfiguration::setSystemId como o outro); expectAppMessage("Two vehicles are using MAV_SYSID")
  //   QTRY isDuplicate(id) (TestTimeout::longMs()); duplicateIds() == {id}; verifyExpectedLogMessage()
  void _testRedundantLinkIsNotDuplicate();
  //   os dois MockLinks com o mesmo uid 0x1111: 10 s depois do 2º link (QSignalSpy(duplicateIdsChanged).wait(10000)
  //   == false): !isDuplicate(id)
  ```

  Registrar os dois (`LABELS Integration Vehicle`, o do detector com `TIMEOUT 240`).

- [ ] **Step 2: Build e ver falhar.**
- [ ] **Step 3: Implementar K1–K3 e DUP1–DUP3.** Se dois MockLinks com o mesmo sysid não chegarem ao mesmo `Vehicle`
  (o `MultiVehicleManager` pode recusar), anotar o comportamento real no relatório e testar DUP2 chamando o caminho do
  detector com os dois links (helper `#ifdef QGC_UNITTEST_BUILD`), sem mudar a regra.
- [ ] **Step 4: Ver passar** — Regressão: `-R "VehicleLinkManagerTest|MultiVehicleManagerTest"` → PASS.
- [ ] **Step 5: Lint e commit** — mensagem `feat(fleet): color vehicles by MAV_SYSID and warn about duplicate ids`.

### Task B9 (agente B): Go/No-Go

**Files:**

- Modify: `src/Vehicle/FleetGoNoGoModel.cc` (e privados do `.h`), `test/Vehicle/CMakeLists.txt`
- Create: `test/Vehicle/FleetGoNoGoModelTest.h`, `test/Vehicle/FleetGoNoGoModelTest.cc`

**Interfaces:**

- Consumes: B7, B8, `FleetParameterProfiles::differenceCount` (stub até B10: retorna 0), `FleetGeoController` estáticos
  (stub até B12: inválido / -1).
- Produces: regras GO1–GO3.

Nos comentários, `cell(m, v, key)` = mapa da célula `key` na linha do veículo `v` (`ChecksRole`).

- [ ] **Step 1: Escrever os testes** (`FleetGoNoGoModelTest : public FleetTestBase`)

  ```cpp
  void _testOneRowPerVehicle();
  //   ArduCopter a, b; FleetGoNoGoModel m; m.refresh(); rowCount == 2 na ordem de vehicles(); checkKeys tem 12 chaves
  void _testNotReadyIsNoGo();
  //   a; _link(a)->setPrearmCheck(true, false); _link(a)->sendStatusTextMessage(CRITICAL, "PreArm: Compass not calibrated")
  //   QTRY cell(m, a, "arming").state == Fail e detail contém "Compass not calibrated"; resultado da linha == NoGo;
  //   fleetResult == NoGo; noGoCount == 1
  void _testCommLostIsNoGoWithUnknowns();
  //   a; _setCommLost(a, true); QTRY cell link Fail com text "lost"; cell gps Unknown; resultado NoGo
  void _testArmedIsInFlight();
  //   a (armado); m.refresh(): resultado da linha == InFlight; inFlightCount == 1; fleetResult == InFlight
  void _testThresholdsComeFromSettings();
  //   a; BeSwarmFleetSettings::instance()->setMinSatellites(99) (restaurar no fim): QTRY cell gps Warn ou Fail
  void _testSbcAndFirmware();
  //   a com SBC (OptionCompanionParams); link->setSbcSystemStatus(MAV_STATE_CRITICAL): QTRY cell sbc Fail "error"
  //   a->setFirmwareVersion(4, 6, 2): QTRY cell firmware Fail
  void _testDuplicateIdIsNoGo();
  //   como _testSameIdAcrossLinks do B8 (com expectAppMessage); QTRY cell id Fail "duplicate"
  ```

  Registrar com `add_qgc_test(FleetGoNoGoModelTest LABELS Integration Vehicle TIMEOUT 240)`.

- [ ] **Step 2: Build e ver falhar.**
- [ ] **Step 3: Implementar GO1–GO3.**
- [ ] **Step 4: Ver passar.**
- [ ] **Step 5: Lint e commit** — mensagem `feat(fleet): evaluate go/no-go checks for every vehicle`.

### Task B10 (agente B): perfis de parâmetros

**Files:**

- Modify: `src/QmlControls/FleetParameterProfiles.cc`, `src/QmlControls/FleetParameterCompareModel.cc`,
  `src/QmlControls/FleetParameterController.cc` (auxiliar comum de P8, se extrair) e privados dos `.h`,
  `test/Vehicle/CMakeLists.txt`
- Create: `test/Vehicle/FleetParameterProfilesTest.h`, `test/Vehicle/FleetParameterProfilesTest.cc`

**Interfaces:**

- Produces: regras PF1–PF6 e PA1–PA3. Nos testes, `profileDirectory()` aponta para um `QTemporaryDir` (setter
  `#ifdef QGC_UNITTEST_BUILD setProfileDirectoryForTest(const QString&)`).

- [ ] **Step 1: Escrever os testes** (`FleetParameterProfilesTest : public FleetTestBase`)

  ```cpp
  void _testCreateFromVehicleSkipsExclusions();
  //   ArduCopter a; createFromVehicle("Survey", a) == ""; profiles() == {"Survey"}; o JSON existe
  //   entries("Survey", 1) contém WP_SPD (rawValue 10, rawUnits "m/s") e não contém SYSID_THISMAV nem COMPASS_OFS_X
  //   info("Survey")["firmware"] == "ArduCopter 4.7.0"; createFromVehicle("Survey", a) != "" (já existe)
  void _testImportAndExportParams();
  //   arquivo QGC com 2 linhas (WP_SPD 8, compid 1; BSW_MODE 2, compid 191) e uma linha "# comentário":
  //   importParamsFile("Imp", caminho) == ""; entries("Imp", 1) == [WP_SPD 8]; entries("Imp", 191) == [BSW_MODE 2]
  //   arquivo Mission Planner "WP_SPD,7.5": entries tem WP_SPD 7.5 no componente 1
  //   exportParamsFile("Imp", outro) == "" e o arquivo tem uma linha com "WP_SPD"
  void _testDifferenceCount();
  //   a, b; createFromVehicle("P", a); differenceCount("P", b) == 0; WP_SPD de b ← 12 (QTRY confirmado):
  //   differenceCount("P", b) == 1
  void _testApplyProfile();
  //   a, b; createFromVehicle("P", a); WP_SPD de b ← 12 e WP_ACC de b ← 3 (QTRY confirmados)
  //   FleetProfileApplyController c; c.prepare("P"): vehicles 2; a sem mudanças e não selecionado; b com 2 mudanças,
  //   selecionado; selectedChanges == 2; expectAppMessage("^Profile \"P\": 2 of 2 values set on 1 vehicles\\.$")
  //   c.apply(); QTRY WP_SPD de b == 10 e WP_ACC de b == 2.5; finished (2, 0); verifyExpectedLogMessage()
  void _testCompareWithProfile();
  //   a, b; createFromVehicle("P", a); WP_SPD de b ← 12; FleetParameterCompareModel m; setSourceVehicle(a);
  //   setProfileName("P"); setSearchText("WP_SPD"); QTRY count == 1; columns() tem a e b; differences de b == 1
  //   e de a == 0; célula de b Different
  ```

  Registrar com `add_qgc_test(FleetParameterProfilesTest LABELS Integration Vehicle TIMEOUT 240)`.

- [ ] **Step 2: Build e ver falhar.**
- [ ] **Step 3: Implementar PF1–PF6 e PA1–PA3.**
- [ ] **Step 4: Ver passar** — Regressão: `-R "FleetParameterControllerTest|FleetParameterCompareModelTest"` → PASS.
- [ ] **Step 5: Lint e commit** — mensagem `feat(fleet): keep fleet parameter profiles and apply them`.

### Task B11 (agente B): alvo, decolagem escalonada e camadas de RTL

**Files:**

- Modify: `src/Vehicle/FleetCommandController.cc` (e privados do `.h`), `src/Vehicle/FleetRtlLayers.cc` (e privados),
  `test/Vehicle/FleetCommandControllerTest.h` e `.cc`, `test/Vehicle/CMakeLists.txt`
- Create: `test/Vehicle/FleetRtlLayersTest.h`, `test/Vehicle/FleetRtlLayersTest.cc`

**Interfaces:**

- Produces: regras T1, ST1 e L1–L4.

- [ ] **Step 1: Escrever os testes**

  ```cpp
  // FleetCommandControllerTest
  void _testTargetLimitsTheCommand();
  //   ArduCopter a, b, c armados; setTargetVehicleIds({a->id(), c->id()}); rtlAll()
  //   vehicleStatus tem a e c, não b; QTRY a e c em RTL; b continua no modo de antes
  void _testStaggeredTakeoff();
  //   a, b desarmados; setStaggerIntervalMs(3000); takeoffAll()
  //   logo depois: entrada do de menor id Pending com attempt ≥ 1; a do outro Pending com attempt 0
  //   QTRY os dois Succeeded (2 * TestTimeout::longMs()); o 2º armou ≥ 3 s depois do 1º (QElapsedTimer nos armedChanged)
  void _testRtlIsNeverStaggered();
  //   a, b armados; setStaggerIntervalMs(3000); rtlAll(): as duas entradas com attempt ≥ 1 na hora

  // FleetRtlLayersTest : public FleetTestBase (restaurar BeSwarmFleetSettings no fim)
  void _testEnableWritesLayersAndKeepsOriginals();
  //   a, b (ids crescentes); RTL_ALT_M original de a = x, de b = y; enable(20, 5)
  //   QTRY RTL_ALT_M de a == 20 e de b == 25; layerFor(a) == 20; rtlOriginalAltitude(a) == x; enabled()
  void _testDisableRestores();
  //   enable(20, 5); QTRY; disable(): QTRY RTL_ALT_M de a == x e de b == y; rtlOriginalAltitude(a) NaN; !enabled()
  void _testNewVehicleGetsNextLayer();
  //   a, b; enable(20, 5); conecta c: QTRY RTL_ALT_M de c == 30
  void _testRestoreAfterRestartOfTheApp();
  //   setRtlOriginalAltitude(id de a, 15) com returnMode "same" antes de conectar a; conecta a: QTRY RTL_ALT_M == 15;
  //   rtlOriginalAltitude NaN
  ```

  Registrar `FleetRtlLayersTest` com `TIMEOUT 240`.

- [ ] **Step 2: Build e ver falhar.**
- [ ] **Step 3: Implementar T1, ST1 e L1–L4.**
- [ ] **Step 4: Ver passar** — `FleetCommandControllerTest` inteiro (antigos inclusive) → PASS.
- [ ] **Step 5: Lint e commit** — mensagem `feat(fleet): add fleet targets, staggered takeoff and RTL altitude layers`.

### Task B12 (agente B): cerca e rally da frota

**Files:**

- Modify: `src/MissionManager/FleetGeoController.cc` (e privados do `.h`), `test/MissionManager/CMakeLists.txt` (ou
  o `CMakeLists.txt` de testes onde ficam os de `MissionManager`)
- Create: `test/MissionManager/FleetGeoControllerTest.h`, `test/MissionManager/FleetGeoControllerTest.cc`

**Interfaces:**

- Consumes: `PlanMasterController` (`geoFenceController`, `rallyPointController`), `GeoFenceManager::sendToVehicle`,
  `RallyPointManager::sendToVehicle`, `sendComplete`.
- Produces: regras GF1–GF3.

- [ ] **Step 1: Escrever os testes** (`FleetGeoControllerTest`; base com veículos ArduCopter — herdar de
  `FleetTestBase` incluindo o header de `test/Vehicle` no CMake de testes, ou copiar os helpers necessários)

  ```cpp
  void _testLineSlots();
  //   slotCoordinates(c, 4, 2.0, false, 90.0, 15.0): 4 pontos; distância entre vizinhos == 2.0 m (±0.01);
  //   o centro fica no meio (distância de c ao 2º e ao 3º == 1.0 m); altitude 15
  void _testGridSlots();
  //   slotCoordinates(c, 4, 2.0, true, 0.0, 15.0): 2 x 2; vizinhos na linha e na coluna a 2.0 m
  void _testSendsFenceAndOneRallyPerVehicle();
  //   ArduCopter a, b; PlanMasterController offline com 1 polígono de cerca e 1 rally point (o centro)
  //   FleetGeoController g; QSignalSpy finished; g.sendToFleet(&plan, true)
  //   QTRY finished (1 vez) com (2, 0); a->rallyPointManager() tem 1 ponto == slot 1; b o slot 2;
  //   a->geoFenceManager()->polygons().count() == 1; FENCE_ENABLE de a == 1;
  //   expectedRallySlot(a->id()) válido; fenceSentState(a->id()) == 1
  void _testNoCentreDoesNothing();
  //   plano sem rally point: expectAppMessage("Place one rally point"); sendToFleet: nenhum envio; !busy()
  ```

  Registrar com `LABELS Integration TIMEOUT 240` (mesmo padrão dos testes de `MissionManager`).

- [ ] **Step 2: Build e ver falhar.**
- [ ] **Step 3: Implementar GF1–GF3.**
- [ ] **Step 4: Ver passar** — Regressão: `-R "GeoFence|RallyPoint|PlanMasterController"` → sem falha nova.
- [ ] **Step 5: Lint e commit** — mensagem `feat(fleet): send the fence and spaced rally points to every vehicle`.

### Task B13 (agente B): logs da frota e registro do operador

**Files:**

- Modify: `src/AnalyzeView/OnboardLogs/FleetLogDownloader.cc`, `src/AnalyzeView/OnboardLogs/OnboardLogController.cc`
  (`setVehicle`), `src/Comms/MAVLinkProtocol.h` e `.cc` (`copyCurrentLog`), `src/Vehicle/FleetOperatorLog.cc` (e privados dos `.h`), as chamadas de OL2 em
  `FleetCommandController.cc`, `FleetParameterController.cc`, `FleetRestartController.cc`, `FleetGeoController.cc`,
  `VehicleSbc.cc`, `FleetRtlLayers.cc` e `FleetParameterProfiles.cc`, `test/Vehicle/CMakeLists.txt`
- Create: `test/Vehicle/FleetOperatorLogTest.h`/`.cc`, `test/Vehicle/FleetLogDownloaderTest.h`/`.cc`

**Interfaces:**

- Produces: regras LG1–LG7, OL1 e OL2; `MAVLinkProtocol::copyCurrentLog`. Nos testes: `#ifdef QGC_UNITTEST_BUILD
  FleetOperatorLog::setDirectoryForTest(const QString&)` e `FleetLogDownloader::setRootForTest(const QString&)`.

- [ ] **Step 1: Escrever os testes**

  ```cpp
  // FleetOperatorLogTest : public FleetTestBase
  void _testRecordWritesCsv();
  //   QTemporaryDir; record("RTL", {1, 2}, "2 of 2 confirmed"): count == 1; o arquivo do dia tem uma linha com
  //   ";RTL;1 2;2 of 2 confirmed"; record("Set X = a;b", {}, "ok"): campo com ";" entre aspas
  void _testFleetCommandIsRecorded();
  //   ArduCopter a armado; c = count; rtlAll(); QTRY finished; count == c + 1; última ação == "RTL"

  // FleetLogDownloaderTest : public FleetTestBase
  void _testSbcFilesOverHttp();
  //   QTcpServer local que responde a "GET /" com a página de listagem (dois links: "a.log", "sub/") e a "HEAD"/"GET
  //   /a.log" com Last-Modified atual e corpo "x"; override de URL do veículo para esse servidor
  //   MockLink ArduCopter com SBC e sendSbcInfo(...); downloadLatestFlight(); QTRY sbcState == Done;
  //   o arquivo a.log existe em <raiz>/.../Vehicle_<id>/sbc/ com "x"; "sub/" não foi baixado
  void _testNoSbcAddressIsSkipped();
  //   veículo sem SBC: QTRY sbcState == Skipped
  void _testBinFromSbcSkipsMavlinkDownload();
  //   o mesmo servidor local listando "00012.BIN" (Last-Modified atual, corpo "bin") e "a.log"
  //   QTRY autopilotState == Done; autopilotText termina com " · via SBC"; 00012.BIN em autopilot/ e a.log em sbc/;
  //   nenhuma entrada do OnboardLogController do veículo foi baixada (status de todas diferente de "Downloaded")
  void _testTlogWithoutRecording();
  //   nos testes o MAVLinkProtocol não grava tlog: QTRY finished; !tlogDone; tlogText == "no telemetry log is being
  //   recorded"
  ```

  O download do log do piloto automático depende do MockLink responder `LOG_REQUEST_LIST` (já testado em
  `OnboardLogDownloadTest`); aqui basta conferir que `autopilotState` sai de `Waiting` (Listing ou além) e anotar no
  relatório se o MockLink não tiver logs.

- [ ] **Step 2: Build e ver falhar.**
- [ ] **Step 3: Implementar LG1–LG7, OL1 e OL2.**
- [ ] **Step 4: Ver passar** — Regressão de tudo que B tocou na fase 2:
  `-R "VehicleSbcTest|BeSwarmFleetSettingsTest|FleetDuplicateIdDetectorTest|FleetGoNoGoModelTest|FleetParameterProfilesTest|FleetRtlLayersTest|FleetGeoControllerTest|FleetOperatorLogTest|FleetLogDownloaderTest|FleetCommandControllerTest|FleetParameterControllerTest|FleetRestartControllerTest|OnboardLog"`
  → PASS.
- [ ] **Step 5: Lint e commit** — mensagem `feat(fleet): download the logs of every vehicle and record operator actions`.

### Task C5 (agente C): SBC, cores e ID repetido

**Files:**

- Create: `src/FlyView/FleetSbcPopup.qml`, `src/AppSettings/FleetSettingsPage.qml`
- Modify: `src/FlyView/FlyViewFleetPanel.qml`, `src/FlyView/FlyViewWidgetLayer.qml` (faixa de ID repetido),
  `src/FlightMap/MapItems/VehicleMapItem.qml`, `src/FlyView/CMakeLists.txt`, `src/AppSettings/CMakeLists.txt`,
  `src/AppSettings/pages/SettingsPages.json`

- [ ] **Step 1:** etiqueta SBC, balão do SBC e instância `sbcPopup` no painel (fechar no Restart All, como o balão de
  motivo).
- [ ] **Step 2:** faixa de cor na linha, cor no ícone do mapa, borda e texto de ID repetido, faixa
  `fleetDuplicateBanner`.
- [ ] **Step 3:** página "BeSwarm Fleet" nas configurações.
- [ ] **Step 4: Build e lint** — como no C1. **Step 5: Commit** — mensagem
  `feat(flyview): show the SBC, vehicle colors and duplicate ids`.

### Task C6 (agente C): janela Go/No-Go

**Files:**

- Create: `src/FlyView/FleetGoNoGoWindow.qml`
- Modify: `src/FlyView/FlyViewFleetPanel.qml` (`fleetGoNoGoButton`), `src/MainWindow/MainWindow.qml`,
  `src/FlyView/CMakeLists.txt`

- [ ] **Step 1:** janela, tabela, detalhe e limites conforme o contrato. **Step 2:** instância e
  `showFleetGoNoGo()`. **Step 3: Build e lint.** **Step 4: Commit** — mensagem
  `feat(flyview): add the fleet go/no-go board`.

### Task C7 (agente C): perfis na tela de parâmetros

**Files:**

- Create: `src/QmlControls/FleetProfilesDialog.qml`, `src/QmlControls/FleetProfileApplyDialog.qml`
- Modify: `src/QmlControls/FleetParameterCompare.qml`, `src/QmlControls/ParameterEditor.qml` (instância de
  `FleetProfileApplyController` e as duas fábricas de diálogo), `src/QmlControls/CMakeLists.txt`

- [ ] **Step 1:** "Compare with", componente, botões e linha de diferenças. **Step 2:** os dois diálogos. **Step 3:
  Build e lint.** **Step 4: Commit** — mensagem `feat(params): compare and apply fleet parameter profiles`.

### Task C8 (agente C): opções de segurança no painel

**Files:**

- Create: `src/FlyView/FleetGroupsDialog.qml`
- Modify: `src/FlyView/FlyViewFleetPanel.qml`, `src/FlyView/FleetConfirmOverlay.qml` (só se a lista do FORCE ARM
  precisar), `src/FlyView/CMakeLists.txt`

- [ ] **Step 1:** `fleetOptionsRow` e os três menus. **Step 2:** efeitos (alvo, escalonamento, camadas, textos dos
  botões, `fleetLayerText_<id>`). **Step 3:** diálogo de grupos. **Step 4: Build e lint.** **Step 5: Commit** —
  mensagem `feat(flyview): add fleet targets, staggered takeoff and RTL layers to the panel`.

### Task C9 (agente C): cerca e rally no Plan

**Files:**

- Create: `src/PlanView/FleetGeoPanel.qml`
- Modify: `src/PlanView/PlanView.qml`, `src/PlanView/CMakeLists.txt`

- [ ] **Step 1:** botão, painel e prévia no mapa. **Step 2:** diálogo de resultado com "Retry". **Step 3: Build e
  lint.** **Step 4: Commit** — mensagem `feat(plan): send the fleet fence and rally points from Plan`.

### Task C10 (agente C): logs e registro do operador

**Files:**

- Create: `src/FlyView/FleetLogsWindow.qml`, `src/FlyView/FleetOperatorLogWindow.qml`
- Modify: `src/MainWindow/MainWindow.qml`, `src/Toolbar/SelectViewDropdown.qml`, `src/FlyView/CMakeLists.txt`

- [ ] **Step 1:** as duas janelas, instâncias e funções. **Step 2:** itens do menu principal. **Step 3: Build e
  lint.** **Step 4: Commit** — mensagem `feat(flyview): add the fleet logs and operator log windows`.

### Task D3 (agente D): testes de UI — SBC, cores, ID repetido e opções

**Files:**

- Create: `test/QmlUITests/FleetSbcColorsUITest.h` e `.cc`
- Modify: `test/QmlUITests/CMakeLists.txt` (`add_qgc_test(FleetSbcColorsUITest LABELS Integration NoSanitizer TIMEOUT 300)`)

Salvar e restaurar o grupo `QSettings` `"BeSwarmFleet"` em cada teste.

- [ ] **Step 1: Escrever os testes**

  ```cpp
  void _testSbcLabelAndBalloon();
  //   ArduCopter com SBC; QTRY fleetSbcDot_<id>.sbcStatus == "running"; link->setSbcSystemStatus(CRITICAL):
  //   QTRY "warning"; clicar fleetSbcButton_<id>: QTRY fleetSbcPopup visível; fleetSbcTitle == "Vehicle <id> · SBC"
  //   link->clearReceivedMavCommandCounts(); clicar fleetSbcRestart: QTRY receivedMavCommandCount(MAV_CMD_USER_3, 191) == 1
  //   link->setSbcSilent(true): QTRY sbcStatus == "lost" e fleetSbcRestart desabilitado
  void _testVehicleColor();
  //   BeSwarmFleetSettings.setVehicleColor(id, "#ffd24d"): fleetColorStripe_<id>.color == #ffd24d
  void _testDuplicateBanner();
  //   dois MockLinks com o mesmo sysid e uids diferentes (como no B8); expectAppMessage(...)
  //   QTRY fleetDuplicateBanner visível; fleetDuplicateText_<id> visível
  void _testTargetGroupAndLayers();
  //   ArduCopter a, b; setVehicleGroup(a, "A"); abrir fleetTargetChip e escolher "Group A":
  //   controller.targetVehicleIds == [a]; texto de fleetRtlAllButton == "RTL GROUP A"
  //   escolher Return "Layers": QTRY FleetRtlLayers.enabled; fleetLayerText_<a> contém "RTL 20 m"
  //   escolher "Same altitude": QTRY !enabled
  void _testFleetSettingsPage();
  //   abrir Application Settings → "BeSwarm Fleet" (como os outros testes de settings); fleetColorTable visível;
  //   fleetAutoColorsCheck marcado
  ```

- [ ] **Step 2: Commit (sem build nesta onda)** — mensagem
  `test(fleet): cover the SBC label, colors, duplicate ids and fleet options`.

### Task D4 (agente D): testes de UI — Go/No-Go, perfis, cerca/rally e logs

**Files:**

- Create: `test/QmlUITests/FleetToolsUITest.h` e `.cc`
- Modify: `test/QmlUITests/CMakeLists.txt` (`add_qgc_test(FleetToolsUITest LABELS Integration NoSanitizer TIMEOUT 300)`)

- [ ] **Step 1: Escrever os testes**

  ```cpp
  void _testGoNoGoWindow();
  //   ArduCopter a, b; setPrearmCheck(true, false) em a; clicar fleetGoNoGoButton; QTRY fleetGoNoGoWindow visível
  //   QTRY fleetGoNoGoResult_<a> com texto "NO-GO"; clicar fleetGoNoGoCell_<a>_arming: fleetGoNoGoDetail visível
  //   a última linha de FleetOperatorLog tem ação "Go/No-Go"
  void _testProfileCompareAndApply();
  //   a (ativo), b; WP_SPD de b ← 12; ir a Parameters → Compare vehicles; Manage profiles → New from vehicle a, nome "T"
  //   escolher "Profile \"T\"" em parameterEditor_compareWith; QTRY a linha de diferenças mostra 1 para b
  //   Apply profile…; parameterEditor_profileApplyVehicle_<b> marcado; parameterEditor_profileApplyCount ==
  //   "Saves 1 values on 1 vehicles"; expectAppMessage("^Profile \"T\""); acceptDialog(); QTRY WP_SPD de b == 10
  void _testFleetGeoFromPlan();
  //   a, b; ir ao Plan; desenhar cerca e 1 rally point pela API do PlanMasterController da tela; clicar
  //   planView_fleetGeoButton; fleetGeoSendButton habilitado com texto "Send fence and rally to 2 drones"; clicar
  //   QTRY fleetGeoResultDialog visível com título "Fence and rally: 2 of 2 drones"
  void _testFleetLogsWindow();
  //   a; clickToolSelectDropdownButton("toolbar_fleetLogs"); QTRY fleetLogsWindow visível; fleetLogsRow_<a> visível
  //   clickToolSelectDropdownButton("toolbar_operatorLog"); QTRY fleetOperatorLogWindow visível
  ```

- [ ] **Step 2: Commit (sem build nesta onda)** — mensagem
  `test(fleet): cover go/no-go, profiles, fence and rally, and fleet logs`.

### Task D5 (agente D): módulo Python do SBC

**Files:**

- Create: `deploy/beswarm/sbc/beswarm_sbc.py`, `deploy/beswarm/sbc/README.md`, `tools/tests/test_beswarm_sbc.py`

**Interfaces:**

- Produces: o módulo que o script do SBC importa, com `pymavlink` importado dentro das funções que o usam (os testes
  rodam sem `pymavlink`):

  ```python
  class BeSwarmSbc:
      def __init__(
          self,
          gcs_address: str,
          sysid: int,
          version: str,
          *,
          hostname: str | None = None,
          serial: str | None = None,
          port: int = 14550,
      ) -> None: ...

      # state: "idle", "running" or "error"
      def set_state(self, state: str) -> None: ...

      def send_text(self, text: str, severity: int = 6) -> None: ...

      def on_commands(
          self, start: Callable[[], bool], stop: Callable[[], bool], restart: Callable[[], bool]
      ) -> None: ...

      # Background thread: heartbeat 1 Hz, status every 2 s, info every 10 s, commands
      def start(self) -> None: ...

      def stop(self) -> None: ...


  # http.server in a daemon thread
  def serve_logs(folder: str, port: int = 25000) -> threading.Thread: ...


  def read_cpu_temperature(path: str = "/sys/class/thermal/thermal_zone0/temp") -> int | None: ...


  # (idle, total) pairs from /proc/stat
  def cpu_load_percent(previous: tuple[int, int], current: tuple[int, int]) -> int: ...


  # idle 3 (STANDBY), running 4 (ACTIVE), error 5 (CRITICAL)
  def state_to_mav_state(state: str) -> int: ...
  ```

  Conexão `udpout:<gcs_address>:<port>` com `source_system=sysid`, `source_component=191`; heartbeat com
  `MAV_TYPE_ONBOARD_CONTROLLER`, `MAV_AUTOPILOT_INVALID` e o estado; `ONBOARD_COMPUTER_STATUS` com uptime, temperatura,
  carga, RAM (`/proc/meminfo`) e disco (`shutil.disk_usage("/")`), campos sem valor no "inválido" do MAVLink;
  `COMPONENT_INFORMATION_BASIC` com `software_version`, `model_name` = hostname e `serial_number` (lido de
  `/proc/cpuinfo` quando não informado); comandos para o componente 191: `USER_1/2/3` chamam os callbacks e respondem
  `ACCEPTED`/`FAILED`; `PREFLIGHT_REBOOT_SHUTDOWN` com `param3 == 1` responde `ACCEPTED` e roda `sudo reboot`;
  `REQUEST_MESSAGE` de `COMPONENT_INFORMATION_BASIC` (para o componente 191 ou 0) responde na hora; outros comandos
  para o 191 → `UNSUPPORTED`. Mensagens para outro componente (o QGC manda pelo mesmo endereço tudo o que é para o
  veículo, inclusive o que é do piloto automático) são ignoradas, sem resposta.

  Papéis na rede (vão no `README.md`):

  | Canal | Servidor (porta fixa, espera) | Cliente (começa a conversa) | Transporte |
  | --- | --- | --- | --- |
  | Estado e comandos do SBC | estação: o link UDP do QGC na porta 14550 | `BeSwarmSbc` no SBC (`udpout`); a estação responde para o endereço de onde o 1º pacote veio | MAVLink sobre UDP |
  | Logs do SBC | `serve_logs` no SBC, porta **25000** | `FleetLogDownloader` na estação, só quando o operador pede | HTTP sobre TCP |

  `serve_logs(pasta, 25000)`: `http.server.ThreadingHTTPServer(("0.0.0.0", porta), handler)` com
  `SimpleHTTPRequestHandler` limitado a `pasta` (`functools.partial(..., directory=pasta)`), numa thread daemon. Só
  leitura: `GET /` devolve a listagem HTML da pasta, `GET /<arquivo>` devolve o arquivo, `HEAD` devolve
  `Last-Modified` e `Content-Length`; não aceita envio nem apagamento; fora da pasta → 404. Sem senha: qualquer máquina
  da rede lê os logs (o `README.md` diz isso e recomenda rede isolada). Os acessos vão para o log do script (não para a
  tela). Se a porta estiver ocupada, `serve_logs` levanta `OSError` com a mensagem do sistema.

- [ ] **Step 1: Testes** (`tools/tests/test_beswarm_sbc.py`, importando o módulo por caminho): `read_cpu_temperature` de
  um arquivo temporário com `"54321\n"` → `54`; arquivo ausente → `None`; `cpu_load_percent((100, 1000), (150, 1100))`
  → `50`; `state_to_mav_state` dos três estados e `ValueError` para outro.
- [ ] **Step 2: Implementar** o módulo e o `README.md` (como instalar `pymavlink`, exemplo de uso com o script, como
  servir os logs, o que a estação mostra e a seção "Gravar o .bin no SBC durante o voo" abaixo).

  Seção "Gravar o .bin no SBC durante o voo" do `README.md` (documentação; o módulo não grava o `.bin`):

  1. Em cada drone, `LOG_BACKEND_TYPE = 3` (cartão SD + MAVLink), o que pode ir no perfil de parâmetros da frota.
  2. No Raspberry Pi, um gravador do protocolo de log remoto do ArduPilot (`REMOTE_LOG_DATA_BLOCK` /
     `REMOTE_LOG_BLOCK_STATUS`) ligado à serial do piloto automático e gravando **direto na pasta servida na porta
     25000** (sem subpastas): o `mavlink-router` com `Log=<pasta>` na seção `[General]`, ou o módulo
     `dataflash_logger` do MAVProxy. O README avisa que isso não foi testado neste projeto e deve ser conferido com as
     versões do ArduPilot e do gravador em uso.
  3. Custo: o log ocupa parte da serial entre o piloto automático e o Raspberry durante o voo; com 921600 baud
     costuma sobrar banda, com 57600 não.
  4. Resultado: ao pousar, o `.bin` já está no SBC e a estação o baixa por HTTP em segundos ("via SBC"); sem ele, a
     estação baixa pelo MAVLink, mais devagar (por volta de 90 KB/s numa serial de 921600).
- [ ] **Step 3: Testar e lint** — `uv run --frozen --project tools --group dev pytest tools/tests/test_beswarm_sbc.py`
  → PASS; LINT-ENV + prek nos 3 arquivos (se o `pyright` reclamar do `pymavlink` ausente, o import fica dentro da função
  com `# type: ignore[import-not-found]`).
- [ ] **Step 4: Commit** — mensagem `feat(sbc): add the pymavlink helper for the onboard SBC`.

## Onda 5 — integração da fase 2

### Task 6: Integração da fase 2 (coordenador; retoma D no Step 4)

- [ ] **Step 1: Esperar** B7–B13, C5–C10 e D3–D5 (bloco ESTADO).
- [ ] **Step 2: Histórico linear** — os mesmos dois `git cherry-pick` da Task 2, Step 2 (B e depois D).
- [ ] **Step 3: Build Debug integrado** — como na Task 2, Step 3.
- [ ] **Step 4: Testes direcionados** — o `ctest` da Task 2, Step 4 mais
  `VehicleSbcTest|BeSwarmFleetSettingsTest|FleetDuplicateIdDetectorTest|FleetGoNoGoModelTest|FleetParameterProfilesTest|FleetRtlLayersTest|FleetGeoControllerTest|FleetOperatorLogTest|FleetLogDownloaderTest|OnboardLog`;
  RUN-UITEST para `FlyViewFleetPanelUITest`, `FleetMultiVehicleUITest`, `FleetSbcColorsUITest` e `FleetToolsUITest`;
  `uv run --frozen --project tools --group dev pytest tools/tests/test_beswarm_sbc.py`. Falhas: como na Task 2, Step 4.
- [ ] **Step 5: Lint** — como na Task 2, Step 5 (correções no mesmo tipo de commit `style: ...`).
- [ ] **Step 6: Suíte completa** — como na Task 2, Step 6.
- [ ] **Step 7: Conferência visual com MockLink** — como na Task 2, Step 7, com os itens da fase 2 do checklist da Task 4.

---

## Fim — distribuição e entrega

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

- [ ] **Step 1:** `git log --oneline master..feat/fleet-multivehicle` (esperado: Onda 0, B1–B6, C1–C4, D1–D2, Task 5,
  B7–B13, C5–C10, D3–D5 e os `fix`/`style`, se houver) e `git status --short` limpo.
- [ ] **Step 2:** relatar artefatos, hashes, testes executados (e o que não foi executado) e o checklist manual:
  1. Painel de frota visivelmente maior (fontes e botões 1,5×). De cima para baixo, com o painel expandido: cabeçalho
     ("Fleet (3)", "N armed", mudo geral, mensagens, recolher), aviso "Mixed firmware…" (há PX4 e ArduPilot), lista,
     RTL ALL na largura toda, TAKEOFF ALL | LAND ALL, FORCE ARM ALL | REBOOT ALL e, por último, "Send [3] times, every
     [2 s]".
  2. Cada veículo: "Vehicle N" e o modo · armado; embaixo as etiquetas "● Link"/"● Lost", "● Ready"/"● Not
     ready"/"● Armed"/"● Unknown" ▾ e o botão "Sound"/"Muted"; depois link · firmware ("ArduCopter 4.7.0"). O PX4
     mostra o firmware em laranja e "Not compatible: needs ArduPilot 4.7 or newer".
  3. Clicar na etiqueta de prontidão de um veículo "Not ready" abre o balão à esquerda do painel, com os motivos
     ("Compass not calibrated"…), "Reported by the vehicle N s ago", "Check again" e "Messages"; clicar fora fecha.
     "Messages" abre a janela de mensagens só com aquele veículo.
  4. "Sound"/"Muted" de um veículo: só ele para de falar (trocar o modo dele e de outro para ouvir a diferença). Mudo
     geral cala todos; clicar de novo devolve a fala.
  5. FORCE ARM ALL: aviso vermelho com a lista dos veículos (armados sem caixa, desarmados marcados, o estado e o que
     acontece com cada um) e o botão "FORCE ARM N"; desmarcar um muda o número; a 2ª etapa mostra "Wait" por 1,5 s; ao
     confirmar, só os marcados armam e a linha mostra "Force arm: armed".
  6. Botão de mensagens do painel: abre a janela "Vehicle Messages - BeSwarm Vehicle GS". Aba "All messages": veículos
     à esquerda com contadores vermelho/laranja, "Only" e "Show all"; filtros "All"/"Warnings and errors"/"Errors" e a
     busca por texto funcionam nas duas abas. Aba "By vehicle": uma coluna por veículo, cada uma com o próprio "Clear".
     "Clear all vehicles" limpa a janela e a aba Vehicle Messages de cada veículo. Arrastar a janela para o outro
     monitor, fechar e abrir de novo: volta no mesmo lugar e na mesma aba. Na aba Vehicle Messages, "All vehicles…" abre
     a mesma janela.
  7. Configure → Parameters com 2+ veículos: o combo "Vehicle" troca o veículo e a tela continua em Parameters. Editar
     `WP_SPD`: "Also apply to other vehicles" lista os outros (o PX4 desabilitado com "Different autopilot"). Aba
     "Compare vehicles": diferenças em laranja, "as …" nos nomes antigos, "Only differences"; "Set on all…" no
     `WP_SPD` abre o diálogo com todos os ArduCopter marcados e "Saves on N vehicles"; salvar muda em todos e sai
     "WP_SPD set on N of N vehicles."
  8. Menu principal (ícone do app) → "Restart All": o diálogo mostra o que esquece e o que guarda e avisa do veículo
     armado; ao confirmar, todos os veículos somem, a janela de mensagens fica vazia, os mudos somem, sai "All vehicles
     forgotten. Vehicles that are still transmitting will show up again by themselves." e os veículos que ainda
     transmitem voltam sozinhos (UDP automático volta; MockLink não volta, por ser dinâmico).
  9. AppImage: `wsl.exe -d Ubuntu-26.04 -- /mnt/c/gits/qgc-dist/BeSwarmVehicleGS-linux-x86_64.AppImage --appimage-extract-and-run`
     abre a janela "BeSwarm Vehicle GS" com o painel novo.
  Fase 2 (MockLink com a opção de SBC ligada; no campo, com os Raspberry Pi rodando `beswarm_sbc.py`):
  10. Etiqueta "● SBC" em cada drone: verde com o script rodando, azul parado, laranja com erro; desligar o Python →
      vermelha em até 5 s. O balão mostra versão, host, CPU, temperatura, memória e disco; Restart script funciona;
      "Reboot SBC…" pede confirmação.
  11. Configurações → "BeSwarm Fleet": dar a cada MAV_SYSID a cor pintada no drone; a faixa da linha e o ícone do mapa
      mudam. Dois drones com o mesmo MAV_SYSID: faixa vermelha no Fly View, aviso falado uma vez, NO-GO no quadro.
  12. Botão de verificação do painel → janela Go/No-Go com as 12 colunas; um drone "Not ready" fica NO-GO; clicar na
      célula mostra o motivo; "Thresholds…" muda os limites; um drone armado aparece "In flight".
  13. Parameters → Compare vehicles → Manage profiles → "New from vehicle"; "Compare with" o perfil mostra as
      diferenças de cada drone; "Apply profile…" lista as mudanças e salva; `SYSID_THISMAV` e calibração não mudam.
  14. Painel: Target "Group A" faz os botões virarem "RTL GROUP A" e só o grupo recebe; Return "Layers +5 m" grava 20,
      25, 30… m em `RTL_ALT_M` e "Same altitude" devolve; Takeoff/land "Every 3 s" decola um por vez. Fechar e abrir o
      programa mantém as escolhas.
  15. Plan com cerca e 1 rally point → "Fleet fence & rally" → enviar: cada drone recebe a cerca e o seu rally point, a
      2 m do vizinho (conferir no mapa e na aba Rally de cada drone).
  16. Menu principal → "Fleet Logs" → baixar: aparece a pasta do voo com o `.bin` de cada drone (" · via SBC" quando o
      SBC gravou o `.bin`), os arquivos do SBC e `telemetry.tlog` (todos os drones);
      "Operator Log" mostra as ações feitas nos itens acima, e o CSV do dia existe.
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

- **B — C++:** "Execute as Tasks B1, B2, B3, B4, B5 e B6 do plano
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

Briefs da fase 2 (Onda 4, depois da Task 5), com as mesmas regras gerais acima:

- **B — C++ (fase 2):** "Execute as Tasks B7, B8, B9, B10, B11, B12 e B13 do plano
  `docs/superpowers/plans/2026-11-30-beswarm-frota-multiveiculo.md`, nessa ordem, no worktree
  `C:\gits\qgroundcontrol\.claude\worktrees\fleet-core` (branch `feat/fleet-multivehicle-core`), em TDD, um commit por
  task. Leia o Contrato da fase 2 e as regras K, S, DUP, GO, PF, PA, T, ST, L, GF, LG e OL. Se o branch já tiver
  commits de tasks suas da fase 2, continue da primeira que falta."
- **C — QML (fase 2):** "Execute as Tasks C5, C6, C7, C8, C9 e C10, nessa ordem, no checkout `C:\gits\qgroundcontrol`
  (branch `feat/fleet-multivehicle`), conforme a seção 'QML da fase 2'. As classes C++ novas ainda são stubs: valide
  build, lint e ausência de avisos de QML. Se o branch já tiver commits de tasks suas da fase 2, continue da primeira
  que falta."
- **D — Testes de UI e Python (fase 2):** "Execute as Tasks D3, D4 e D5 no worktree
  `C:\gits\qgroundcontrol\.claude\worktrees\fleet-extras` (branch `feat/fleet-multivehicle-uitests`). Nos testes de
  UI, só escreva e commite (você será retomado na Task 6, Step 4); no D5, rode o pytest e o lint antes do commit."
