# Guia do desenvolvedor do BeSwarm Vehicle GS

Este guia é para quem usa o BeSwarm Vehicle GS para voar e testar a frota e também mexe no código e gera os pacotes.
Ele tem três partes:

1. [O que é o BeSwarm Vehicle GS](#parte-1-o-que-é-o-beswarm-vehicle-gs).
2. [Uso, tela por tela](#parte-2-uso-tela-por-tela): para que serve cada tela ou função que o fork acrescentou, como
   usar, o que cada botão faz, os limites e onde ela mora no código.
3. [Desenvolvimento](#parte-3-desenvolvimento): o mapa do código, os padrões do fork, como compilar, testar com drones
   simulados (MockLink), gerar os pacotes e refazer as capturas deste guia.

O app mostra os textos em inglês; este guia cita telas e botões com o texto exato do app. O guia de merge com o
QGroundControl original, em inglês, é o [`MERGE-GUIDE.md`](MERGE-GUIDE.md).

## Parte 1: o que é o BeSwarm Vehicle GS

O BeSwarm Vehicle GS é um fork do QGroundControl (QGC) para voar uma frota de vários drones ArduPilot ao mesmo tempo.

- **Nome exibido.** O usuário vê "BeSwarm Vehicle GS" e os logos da BeSwarm. Por dentro o app continua sendo o
  QGroundControl: o executável é `QGroundControl.exe`, e as configurações, as pastas de dados e os módulos QML mantêm
  o nome do QGC. Assim as configurações de quem já usava o QGC continuam valendo, e o merge com o QGC original fica
  mais simples.
- **Firmware.** As ferramentas da frota são feitas para ArduPilot 4.7 ou mais novo. Um drone com ArduPilot mais
  antigo aparece no painel com o aviso "Not compatible: needs ArduPilot 4.7 or newer". Enquanto a versão ainda não
  chegou, o drone conta como compatível.
- **Foco em frota.** O fork acrescenta ao QGC:
  - o painel da frota no Fly, com comandos para todos os drones de uma vez;
  - a tela Fleet, que reúne as ferramentas da frota antes, durante e depois do voo;
  - a missão da frota e a cerca e os pontos de reunião da frota no Plan;
  - parâmetros comparados e gravados em vários drones, com perfis;
  - o alerta de proximidade, o estado do computador de bordo (SBC), o aviso de `MAV_SYSID` repetido, os motivos de
    não armar e as cores de cada drone;
  - o resumo de cada voo da frota, o log do operador e o download dos logs de todos os drones.

## Parte 2: uso, tela por tela

### Sobre as capturas

As imagens deste guia vêm do teste `BeSwarmDocsTourUITest` (veja [Refazer as capturas](#refazer-as-capturas)). Ele
abre o app numa janela de 1600×900 (1280×720 numa delas) com dois ArduCopter simulados pelo MockLink, de `MAV_SYSID`
128 e 129, cada um com um SBC simulado. Observe:

- o fundo é o mapa cinza da swisstopo, o órgão federal de cartografia da Suíça: dados abertos que podem ser publicados
  com o crédito "© swisstopo" (os drones simulados ficam em Zurique). No app, o mapa é o que estiver em Settings;
- o simulador informa perda de mensagens alta (por volta de 80 %), 8 satélites e HDOP 3,0;
- o painel multi-veículo do QGC estava desligado (veja [Tamanho do painel](#tamanho-do-painel));
- os caminhos `C:/BeSwarmDocsTour/...` que aparecem em algumas janelas são a pasta de dados que o teste usa; no uso
  normal, os arquivos vão para a pasta de Settings > General > "Application Load/Save Path".

### Identidade e menu principal

O nome "BeSwarm Vehicle GS" aparece no título da janela, no menu principal e nas mensagens do app. O logo da BeSwarm
fica no canto superior esquerdo; um clique nele abre o menu principal, onde o fork acrescentou o item **Fleet** (a tela
Fleet), entre Plan e Analyze.

![Menu principal com Fly, Plan, Fleet, Analyze, Configure, Settings e Close, e a versão do BeSwarm Vehicle GS](imagens/01-menu-principal.png)

**No código:** o nome exibido é `QGC_APP_DISPLAY_NAME` em `cmake/CustomOptions.cmake`, usado por
`src/QGCApplication.cc` (`setApplicationDisplayName`); o QML lê `QGroundControl.appName`. Os logos substituem os
arquivos do QGC no mesmo lugar (`resources/QGCLogo*.svg`, `resources/icons/`, `deploy/`, `android/res/`). O item Fleet
está em `src/Toolbar/SelectViewDropdown.qml`. A lista completa de onde a marca mora está na seção 7 do
[`MERGE-GUIDE.md`](MERGE-GUIDE.md).

### Painel da frota no Fly

O painel **Fleet** fica no canto inferior direito do Fly, acima da bússola, sempre que há pelo menos um drone
conectado (some com o vídeo em tela cheia). É dele que partem os comandos para a frota inteira.

![Fly com o painel da frota em Cards e os cartões dos dois drones no chão, o Vehicle 128 e o 129](imagens/02-painel-solo.png)

Mapas: © swisstopo.

**Cabeçalho.**

- "Fleet (2)" conta os drones conectados; ao lado aparecem "N armed" (verde) e "N lost" (vermelho) quando há drones
  armados ou sem link.
- Ícone de alto-falante: silencia ou devolve a fala de todos os drones (veja [Fala dos drones](#fala-dos-drones)).
- Ícone de prancheta: abre o quadro **Go / No-Go**.
- Ícone de balão: abre a janela de mensagens de todos os drones (**Messages**).
- Setas duplas (ou um clique no cabeçalho): recolhe ou abre o painel. O app lembra a escolha.
- **Cards** e **Table**: mostram os drones como cartões ou como uma tabela compacta (Vehicle, Mode, Alt, Battery,
  Nearest, Link). O app lembra a escolha.
- Ícone de drone: abre a tela Fleet em Flight status.

**Cartão de cada drone (Cards).**

- A faixa colorida à esquerda é a cor do drone (veja [Cores dos drones no mapa](#cores-dos-drones-no-mapa)).
- Primeira linha: "Vehicle 128" e o modo de voo · "Armed" ou "Disarmed". Um clique no cartão torna o drone o veículo
  ativo do QGC.
- **Link**: verde com link; vira "Lost", em vermelho, quando o link cai.
- **Ready / Not ready / Armed / Unknown**: se o drone pode armar. A seta abre o balão com os motivos (veja
  [Motivos de não armar](#motivos-de-não-armar)).
- **SBC**: o estado do computador de bordo. A seta abre o balão do SBC (veja [SBC](#sbc-computador-de-bordo)).
- **Sound / Muted**: silencia só este drone.
- Segunda linha: o nome do link e a perda de mensagens ("Loss 81%", ou "Comm Lost"), e o firmware ("ArduCopter
  4.7.0"), em laranja quando não é compatível.
- Linhas que só aparecem quando valem: a camada de RTL e o grupo ("RTL 20 m · Group A"), "Not compatible: needs
  ArduPilot 4.7 or newer", "Two vehicles use MAV_SYSID N" e o andamento do último comando ("Takeoff: airborne").
- Com firmwares diferentes na frota, o painel avisa "Mixed firmware: check each vehicle before changing parameters".

**No código:** `src/FlyView/FlyViewFleetPanel.qml` (o painel), `src/FlyView/FleetTelemetryTable.qml` (a tabela),
posto no Fly por `src/FlyView/FlyViewWidgetLayer.qml`.

#### Tamanho do painel

Com o painel multi-veículo do QGC ligado, os dois painéis dividem a coluna da direita: o da frota ocupa no máximo
45 % da altura da janela e, acima disso, só cresce o bastante para mostrar um drone inteiro; os outros drones aparecem
rolando a lista dentro do painel. Com o painel multi-veículo desligado, o painel da frota pode usar a coluna inteira,
até os controles de câmera quando eles aparecem: numa janela de 1600×900 cabem os cartões dos dois drones.

Com dois ou mais drones o QGC também mostra o seu painel multi-veículo no canto superior direito, e o painel da frota
só sobe até onde esse painel deixa. Numa janela pequena sobra pouco espaço para a frota. Para dar a altura toda ao
painel da frota, desligue Settings > Fly View > General > "Enable Multi-Vehicle Panel" (o mesmo interruptor aparece na
escolha de veículo da barra de ferramentas). Os drones do alvo **Selected** são marcados nesse painel do QGC: com ele
desligado, não há onde marcá-los.

Quando a janela é baixa, as linhas abaixo de HOLD, RTL e LAND rolam dentro do painel em vez de cobrir o mapa. Em
1280×720, em Table e sem o painel multi-veículo, cabem as linhas dos dois drones e todos os botões:

![Painel da frota em Table numa janela de 1280×720, com os dois drones e todas as linhas de botões](imagens/28-painel-720p.png)

### Alvo, retorno e decolagem ou pouso

As três opções abaixo do cartão valem no painel e na tela Fleet: o alvo vale para todos os comandos da frota, o retorno
para o RTL e a decolagem ou pouso para TAKEOFF ALL e LAND ALL. Um clique abre um balão com as escolhas; uma opção
diferente do padrão fica destacada em azul.

![Balão de Target aberto com All, Group A, Group B, Group C, Selected e Edit groups](imagens/04-painel-opcoes.png)

- **Target**: para quem vão os comandos.
  - **All**: todos os drones conectados (padrão).
  - **Group A**, **Group B**, **Group C**: só os drones do grupo.
  - **Selected**: só os drones marcados no painel multi-veículo do QGC. O balão diz "selected on the map", mas a
    seleção é feita no painel multi-veículo.
  - **Edit groups…** abre a janela dos grupos (abaixo).
  - O nome dos botões acompanha o alvo: "HOLD ALL", "HOLD GROUP A", "HOLD SELECTED". Se o alvo não tem nenhum drone,
    o painel avisa "No vehicle is in the target: the commands are off." e desliga os botões.
- **Return**: como os drones voltam no RTL.
  - **Same altitude**: cada drone volta na altitude de RTL que já tem (padrão).
  - **Layers**: cada drone volta numa altitude própria, uma camada acima da outra, para que não se cruzem. O app grava
    `RTL_ALT_M` em cada drone na hora, em ordem de `MAV_SYSID`: base de 20 m e passo de 5 m, que você muda no próprio
    balão ("Base … m, step … m"). Um drone que chega depois ganha a próxima camada livre. Voltar para "Same altitude"
    devolve a cada drone o valor que ele tinha antes.
- **Takeoff / land**: como a frota decola e pousa.
  - **Together**: todos ao mesmo tempo (padrão).
  - **One by one**: um drone começa depois do anterior, com a espera do campo "One by one: wait … s between drones"
    (padrão 3 s). Vale para TAKEOFF ALL, START MISSION ALL e LAND ALL; o RTL nunca espera.

Os grupos ficam guardados por `MAV_SYSID` entre uma execução e outra. Na janela **Fleet groups**, cada drone tem os
botões A, B, C e "—" (sem grupo). Um drone sem grupo só recebe comandos com Target = All.

![Janela Fleet groups com o Vehicle 128 no grupo A e o 129 no B, e o painel com Return em Layers +5 m](imagens/05-painel-grupos.png)

**No código:** `src/FlyView/FlyViewFleetPanel.qml` (balões), `src/FlyView/FleetGroupsDialog.qml`,
`src/Vehicle/FleetRtlLayers.cc` (camadas de RTL) e `src/Vehicle/BeSwarmFleetSettings.cc` (onde as escolhas ficam
guardadas). O alvo vira a lista de drones em `src/MainWindow/MainWindow.qml` (`fleetTargetIds`, `fleetTargetWord`).

### Comandos para a frota

Os comandos vão para todos os drones do alvo. O andamento de cada drone aparece no seu cartão, e o total acima dos
botões ("Takeoff: 2 of 2 confirmed, 0 failed"). Enquanto um comando está em andamento aparece o botão **Stop**, que
interrompe o que falta mandar. Um comando novo substitui o que está em andamento. Todos ficam registrados no
[Operator log](#operator-log).

| Botão | O que faz | Confirmação |
| --- | --- | --- |
| **HOLD ALL** | Põe cada drone em voo no modo de pausa do firmware; ele para onde está até o próximo comando. Drones no chão ficam de fora. | Uma etapa, com a lista de drones |
| **RTL ALL** | Põe cada drone armado no modo RTL. Drones desarmados ficam de fora ("skipped (disarmed)"). | Nenhuma: sai na hora |
| **LAND ALL** | Põe cada drone armado no modo de pouso, no lugar onde está. | Uma etapa |
| **Mode for ALL** + **SET** | Põe todos no modo escolhido. A lista só tem os modos que todos os drones do alvo com link têm. Drones que já estão nesse modo ficam de fora. | Uma etapa, com a lista de drones |
| **TAKEOFF ALL 5 m** | Põe cada drone no chão no modo de decolagem (Guided no ArduCopter), arma e decola até 5 m. Drones já no ar ficam de fora. | Nenhuma: sai na hora |
| **START MISSION ALL** | Drone no chão com missão: arma, decola e voa a missão. Drone no ar: passa para o modo de missão. | Uma etapa, com a lista de drones |
| **FORCE ARM ALL** | Arma os drones escolhidos **sem** as verificações de segurança antes de armar. Os motores podem girar. | Duas etapas; na primeira você escolhe os drones |
| **REBOOT ALL** | Reinicia a controladora de voo dos drones; os drones perdem o link até voltar. | Duas etapas, com aviso dos drones armados |

Detalhes de cada um:

- **Reenvio.** HOLD ALL, RTL ALL, LAND ALL e Mode for ALL mandam a troca de modo várias vezes, como diz a última linha
  do painel: "Send 3 times, every 2 s" é o padrão (de 1 a 20 vezes, de 1 a 60 s). Em HOLD ALL, RTL ALL e LAND ALL o
  drone recebe todos os envios, mesmo que já esteja no modo. Em Mode for ALL, um drone que já está no modo escolhido
  fica de fora e não recebe nada (na confirmação, "Skipped (already in …)"). No fim, cada drone que recebeu os envios
  conta como "confirmed" se está no modo pedido, ou "failed after N attempts".
  Os mesmos dois valores ficam em Settings > Fly View > Fleet Panel (veja [Fly View](#fly-view-opções-da-frota)).
- **TAKEOFF ALL** manda a troca de modo e o comando de armar uma vez só. Cada etapa espera até 5 s, e a subida até 15 s;
  depois disso o drone conta como "failed". A altura de 5 m é fixa.
- **START MISSION ALL** precisa de uma missão no drone (a casa e pelo menos mais um item): sem ela o drone fica de fora
  ("Skipped (no mission)"). Um drone sem link também fica de fora. Na confirmação, a coluna "Will be" diz o que cada
  drone fará: "Take off and fly it", "Switch to Auto" ou, em One by one, "Take off N s later". Só os drones que a
  confirmação mostrou partem.
- **FORCE ARM ALL** só fica ativo se algum drone do alvo está desarmado. A primeira etapa lista cada drone com o estado
  de agora e o que acontecerá ("Arm WITHOUT checks"); drones já armados não podem ser marcados. A segunda pede "YES,
  FORCE ARM NOW". O comando sai uma vez só.
- **REBOOT ALL** avisa quantos drones do alvo estão armados e pede "YES, REBOOT NOW" na segunda etapa.

A confirmação aparece por cima de qualquer tela, abaixo da barra de ferramentas. A de START MISSION ALL:

![Confirmação de START MISSION ALL com os dois drones em Loiter e "Take off and fly it"](imagens/25-painel-confirmacao.png)

A lista de **Mode for ALL** aberta sobre o painel:

![Lista de modos de voo do Mode for ALL aberta sobre o painel](imagens/29-painel-modo-para-todos.png)

Os dois drones voando em Guided depois de TAKEOFF ALL, em Cards e em Table:

![Painel em Cards com os dois drones armados em Guided e "Takeoff: 2 of 2 confirmed, 0 failed"](imagens/26-painel-voando-cards.png)

![Painel em Table com os drones voando: modo, altitude, bateria, drone mais próximo e link](imagens/27-painel-voando-tabela.png)

**No código:** `src/Vehicle/FleetCommandController.cc` manda os comandos e acompanha cada drone (a altura de decolagem
é `kTakeoffAltitudeMeters` em `FleetCommandController.h`). As confirmações estão em
`src/FlyView/FleetConfirmOverlay.qml` e nas funções `_confirmReboot` e `_confirmForceArm` do painel. Um único
`FleetCommandController` atende o painel e a tela Fleet: `mainWindow.fleetController`, em
`src/MainWindow/MainWindow.qml`.

### SBC (computador de bordo)

O SBC é o computador de bordo de cada drone (um Raspberry Pi), que fala MAVLink como
`MAV_COMP_ID_ONBOARD_COMPUTER` (191) no `MAV_SYSID` do drone. A bolinha do botão **SBC** no cartão mostra o estado:

- verde: o script do drone está rodando;
- azul: o SBC está no ar, mas o script está parado;
- laranja: o SBC acusa falha, a temperatura passou do alerta do Go / No-Go (padrão 80 °C) ou a versão do script
  difere da maioria da frota;
- vermelho: o SBC parou de mandar heartbeat;
- cinza: nenhum SBC.

O balão mostra o script, a última mensagem, a versão do script, o host, a CPU (carga e temperatura), a memória, o disco
e o tempo ligado. Os botões **Start script**, **Stop script** e **Restart script** comandam o serviço do script no SBC;
**Reboot SBC…** pede confirmação e reinicia o SBC; **Messages of Vehicle N** abre as mensagens desse drone. Cada ação
fica no Operator log.

![Balão do SBC do Vehicle 128 com script rodando, versão, host, CPU, memória, disco e os botões](imagens/06-painel-sbc.png)

O SBC só aparece se o serviço `beswarm-sbc-status` está instalado nele: veja
[`deploy/beswarm/sbc/README.md`](../../deploy/beswarm/sbc/README.md).

**No código:** `src/Vehicle/VehicleSbc.cc` (um por drone, `Vehicle::sbc`), `src/FlyView/FleetSbcPopup.qml`.

### Motivos de não armar

Quando o drone não pode armar, o botão mostra "Not ready" em vermelho. A seta abre o balão com os motivos que o drone
mandou (as mensagens "PreArm"), há quanto tempo ele os mandou, e dois botões: **Check again** pede ao drone que refaça
as verificações antes de armar, e **Messages** abre as mensagens dele.

![Balão "Vehicle 128 · Not ready to arm" com o motivo "Compass not calibrated"](imagens/07-painel-motivos-armar.png)

**No código:** `src/FlyView/FleetArmReasonPopup.qml`; os motivos vêm de `Vehicle::prearmReasons` e o botão chama
`Vehicle::runPrearmChecks()` (`src/Vehicle/Vehicle.cc`).

### `MAV_SYSID` repetido

Dois drones com o mesmo `MAV_SYSID` aparecem para a estação como um veículo só, com os dados misturados. O app
percebe isso pelos heartbeats (num link, dois autopilotos de 1 Hz no mesmo id somam heartbeats demais em 5 s, com
números de sequência diferentes) e, quando o id chega por dois links, pela identificação da placa
(`AUTOPILOT_VERSION`) de cada link. Então ele:

- mostra uma faixa vermelha no alto do Fly: pouse um deles, troque o seu `SYSID_THISMAV` e reinicie-o;
- marca o cartão do drone com borda vermelha e "Two vehicles use MAV_SYSID N";
- marca a coluna ID do Go / No-Go como "duplicate".

O aviso não pode ser desligado.

![Faixa vermelha de MAV_SYSID 77 repetido e o cartão "Two vehicles use MAV_SYSID 77"](imagens/10-painel-mavsysid-repetido.png)

**No código:** `src/Vehicle/FleetDuplicateIdDetector.cc` (criado por `MultiVehicleManager`), a faixa em
`src/FlyView/FlyViewWidgetLayer.qml`.

### Cores dos drones no mapa

Cada drone tem uma cor ligada ao seu `MAV_SYSID`, que ele mantém entre uma execução e outra. A cor aparece na faixa do
cartão, nas tabelas, no ícone do mapa, nos caminhos da missão da frota e nos pontos de reunião. No mapa, o ícone é
pintado na cor do drone; o veículo ativo tem contorno branco, os outros contorno preto. As cores são escolhidas em
Settings > BeSwarm Fleet (veja [BeSwarm Fleet](#beswarm-fleet)).

![Ícones dos dois drones no mapa: o 128 rosa com contorno branco (ativo) e o 129 azul](imagens/03-mapa-cores.png)

**No código:** `src/FlightMap/MapItems/VehicleMapItem.qml`; a cor vem de `BeSwarmFleetSettings.vehicleColor()`.

### Fala dos drones

O QGC fala as mensagens de cada drone. Com vários drones isso vira ruído, então o painel permite silenciar:

- **Sound / Muted** no cartão silencia ou devolve a fala de um drone;
- o alto-falante do cabeçalho silencia ou devolve a fala de todos.

O silêncio vale por `MAV_SYSID` até você fechar o app ou usar o Restart All; ele cobre também as falas de link perdido e
recuperado desse drone. A fala do alerta de proximidade não depende desses botões.

**No código:** `Vehicle::audioMuted` e `Vehicle::_say()` (`src/Vehicle/Vehicle.cc`); os ids silenciados ficam em
`MultiVehicleManager`.

### Alerta de proximidade

Quando um drone entra no raio de outro, e pelo menos um dos dois está voando, o app:

- mostra uma faixa vermelha no alto da janela, em qualquer tela: "Vehicle 128 and Vehicle 129 are 13.4 m apart
  (limit 19 m)";
- fala "Vehicle 128 and vehicle 129 too close", repetindo a cada 5 s enquanto o alerta dura;
- desenha no mapa do Fly um círculo vermelho tracejado com a distância.

A distância é medida em 3D a cada 0,5 s. O raio padrão é 2 m (de 0,5 a 100 m), em Settings > BeSwarm Fleet. Na imagem
o raio foi aumentado para 19 m, para que o alerta aparecesse com os drones simulados a 13,4 m um do outro. Drones sem
posição ou sem link ficam fora da conta.

![Faixa vermelha de proximidade e o círculo vermelho no mapa entre os dois drones](imagens/31-proximidade.png)

O GPS comum erra de 1 a 3 m: com um raio pequeno o alerta pode soar com os drones afastados e ficar quieto com
os drones próximos. Para um raio pequeno, use RTK.

**No código:** `src/Vehicle/FleetProximityMonitor.cc`, `src/FlyView/FleetProximityBanner.qml`, e o círculo em
`src/FlyView/FlyViewMap.qml` e `src/FlyView/FlyViewGeoMap.qml`.

### Voo da frota e o aviso de fim de voo

Um voo da frota começa quando o primeiro drone arma e termina quando nenhum drone com link está armado. Se o link de
um drone armado cai, o voo fica aberto pelo tempo de "Wait for a lost link" (padrão 60 s) à espera do link; se ele não
volta, o voo termina na última perda.

No fim, o Fly mostra o aviso **Fleet flight ended** com a duração, quantos pousaram, quantos se perderam e quantos
alertas de proximidade houve. **Open summary** abre o resumo na tela Fleet.

![Aviso "Fleet flight ended 0 min 22 s · 2 landed · 0 lost · 1 proximity alert" com Open summary](imagens/32-fim-de-voo.png)

Cada voo é gravado num arquivo JSON em `BeSwarm/FleetFlights`, dentro da pasta de dados do app. Se o app é fechado
durante um voo, o voo é gravado como incompleto.

**No código:** `src/Vehicle/FleetFlightRecorder.cc` (grava) e `src/Vehicle/FleetFlightLog.cc` (o que aconteceu no
voo), `src/FlyView/FleetFlightEndedNotice.qml` (o aviso).

### Tela Fleet

A tela Fleet abre pelo item Fleet do menu principal ou pelo ícone de drone do painel. O menu lateral segue a ordem do
trabalho:

- **IN FLIGHT**: Flight status e Messages;
- **BEFORE FLIGHT**: Go / No-Go, Fleet mission, Fence & rally, Parameters e Parameter profiles;
- **AFTER FLIGHT**: Flight summary, Fleet logs e Operator log;
- **SETTINGS**: Restart All e Fleet settings.

Só Flight status e Flight summary são páginas da própria tela. Os outros botões do menu abrem uma janela separada
(Messages, Go / No-Go, Fleet logs, Operator log), o Plan (Fleet mission, Fence & rally), a página de parâmetros
(Parameters, Parameter profiles), o Restart All ou as configurações (Fleet settings).

**No código:** `src/FleetView/FleetView.qml` (menu lateral e páginas), módulo QML `QGroundControl.FleetView`.

#### Flight status

A página mostra "N vehicles · N flying · N lost", a lista **Target** e os botões **HOLD ALL**, **RTL ALL**,
**LAND ALL**, **Mode for ALL…** e **START MISSION ALL**, com as mesmas confirmações do painel. Enquanto um
comando está em andamento aparece **Stop**, que interrompe o que falta mandar, como no painel. A tabela tem uma linha
por drone: modo, altitude, velocidade, bateria (% e V), tempo de bateria restante, GPS (satélites e HDOP), waypoint,
perda de mensagens, distância da casa e o drone mais próximo. Um drone sem link mostra há quantos segundos o perdeu.

![Flight status com os dois drones voando, os botões da frota e a tabela de telemetria](imagens/30-fleet-flightStatus.png)

**No código:** `src/FleetView/FleetFlightStatusPage.qml` e `src/FlyView/FleetTelemetryTable.qml`.

#### Messages

A janela de mensagens junta as mensagens de todos os drones, as mais novas primeiro.

- **All**, **Warnings and errors**, **Errors**: filtram pela gravidade.
- **Filter text**: filtra pelo texto.
- **Clear all vehicles**: apaga as mensagens de todos os drones.
- **All messages**: a lista única, com a coluna VEHICLES à esquerda. Cada drone tem caixa de marcar, estado, número
  de mensagens e contadores de mensagens graves (vermelho) e de avisos (laranja); **Only** mostra só aquele drone e
  **Show all** volta a mostrar todos.
- **By vehicle**: uma coluna por drone, cada uma com o seu **Clear**.

A janela também abre pelo botão **Messages** dos balões e pelo botão **All vehicles…** da gaveta de mensagens da barra
de ferramentas.

![Janela de mensagens com a mensagem PreArm do V128 e a lista de drones à esquerda](imagens/09-fleet-messages.png)

**No código:** `src/FlyView/FleetMessagesWindow.qml`, `src/Vehicle/FleetMessageModel.cc` e
`src/Vehicle/FleetMessageFilterModel.cc`.

#### Go / No-Go

O quadro Go / No-Go confere cada drone antes do voo, numa janela separada. Cada coluna é uma verificação: Link, ID,
Firmware, SBC, GPS, Battery, Sensors, Arming, Home, Params, Fence e Rally. Cada célula é ✓ GO, ! CHECK (olhe antes de
voar) ou ✕ NO-GO (não voe), e um clique nela mostra o detalhe. A coluna Result dá o resultado do drone, e o alto da
janela o da frota, com as contagens. Um drone em voo aparece como "In flight". Cada vez que o quadro abre, uma linha
entra no Operator log.

- **Params** compara o drone com o perfil escolhido em "Compare with" (veja
  [Parâmetros entre drones](#parâmetros-entre-drones)); sem perfil, mostra "no profile".
- **Fence** diz se o drone tem a cerca ligada; **Rally** mostra o ponto de reunião que a frota mandou ("slot 1").

Os limites ficam em **Thresholds…** e são guardados entre execuções, junto com as outras preferências da frota
(`BeSwarmFleetSettings`, grupo `BeSwarmFleet`). Padrões e valores usados na imagem (os números aparecem como no
app, com ponto decimal):

| Valor | Padrão | Na imagem |
| --- | --- | --- |
| Link loss warning (%) | 5 | 95 |
| Link loss NO-GO (%) | 20 | 99 |
| GPS satellites for GO | 10 | 8 |
| GPS satellites for NO-GO below | 6 | 6 |
| HDOP for GO | 1.5 | 3.5 |
| HDOP for NO-GO above | 2.5 | 5.0 |
| Battery warning below (%) | 80 | 30 |
| Battery NO-GO below (%) | 50 | 15 |
| SBC temperature warning (°C) | 80 | 80 |

Os limites foram baixados na imagem porque o simulador informa perda de mensagens alta e GPS fraco; com os padrões os
dois drones dariam NO-GO. Assim o V129 dá GO, e o V128 dá NO-GO só por Arming ("not ready"), deixado pela captura dos
motivos de não armar.

![Quadro Go / No-Go com o V128 em NO-GO (Arming not ready) e o V129 em GO](imagens/08-fleet-goNoGo.png)

**No código:** `src/FlyView/FleetGoNoGoWindow.qml` e `src/Vehicle/FleetGoNoGoModel.cc`.

#### Fleet mission e Fence & rally

Os dois botões abrem o Plan já com o painel da frota aberto: veja [Plan: Fleet mission](#plan-fleet-mission) e
[Plan: Fleet fence & rally](#plan-fleet-fence--rally).

#### Parameters e Parameter profiles

Os dois botões abrem a página de parâmetros do drone ativo. Os perfis são geridos ali, pelo botão **Manage profiles…**
da aba "Compare vehicles". Veja [Parâmetros entre drones](#parâmetros-entre-drones).

#### Flight summary

O resumo mostra um voo da frota; a lista ao lado do título escolhe entre os voos gravados, o mais novo primeiro.

- No alto: Duration, Vehicles ("2 flew · 2 landed · 0 lost"), Closest approach, Proximity alerts e Operator commands.
- **Table**: uma linha por drone (tempo de voo, altitude máxima, maior distância da casa, distância voada, bateria do
  início ao fim, tensão mínima, waypoints, como terminou, a maior aproximação, avisos e perda de mensagens) e a lista
  de eventos, com o alerta de proximidade em vermelho.
- **Timeline**: uma faixa por drone com os modos de voo no tempo e as marcas de "Too close", "Warning", "Link lost" e
  "Operator command".
- **Open fleet logs** abre a janela Fleet logs; **Export CSV** grava o voo num arquivo CSV.
- Um voo gravado quando o app fechou no meio dele mostra "Incomplete: the application closed during this flight.".

![Flight summary na aba Table, com os totais, a tabela por drone e os eventos](imagens/33-fleet-flightSummary-tabela.png)

![Flight summary na aba Timeline, com as faixas de modo e a marca de proximidade](imagens/34-fleet-flightSummary-linha-do-tempo.png)

**No código:** `src/FleetView/FleetFlightSummaryPage.qml`, `src/FleetView/FleetSummaryTimeline.qml`, e os dados em
`src/Vehicle/FleetFlightLog.cc`.

#### Fleet logs

Depois do voo, **Download the latest flight from every drone** baixa, de cada drone conectado:

- **Autopilot log**: o log do último voo da controladora. Ele vem do SBC por HTTP quando o SBC gravou o `.bin`, ou da
  controladora por MAVLink;
- **SBC logs**: os arquivos que o SBC serve no endereço de Settings > BeSwarm Fleet > SBC logs, alterados a partir de
  5 min antes do início do voo;
- **Ground station telemetry (all drones)**: uma cópia do log de telemetria da estação (`telemetry.tlog`), que só
  existe quando o app está gravando esse log.

Drones armados ficam de fora ("armed: land first"). Tudo é gravado em `BeSwarm/Flights/<data_hora>`, dentro da pasta de
dados do app, com uma pasta por drone; **Open folder** abre essa pasta. O resultado também entra no Operator log.

Na imagem os dois drones simulados mostram os estados vazios: o MockLink não lista log da controladora ("no logs on the
vehicle"), e o teste apagou o endereço do SBC para não acessar a rede da frota ("no SBC log address"). Durante os
testes o app não grava o log de telemetria, por isso a linha "Ground station telemetry (all drones)" diz
"no telemetry log is being recorded".

![Janela Fleet logs depois do download, com os estados vazios dos drones simulados](imagens/36-fleet-fleetLogs.png)

O `.bin` gravado no SBC e o serviço que serve os logs estão em
[`deploy/beswarm/sbc/README.md`](../../deploy/beswarm/sbc/README.md).

**No código:** `src/FlyView/FleetLogsWindow.qml` e `src/AnalyzeView/OnboardLogs/FleetLogDownloader.cc`.

#### Operator log

O log do operador registra, na hora, o que foi feito à frota: comandos, camadas de RTL, cerca e reunião, missão da
frota, abertura do Go / No-Go, parâmetros gravados em vários drones, perfis aplicados, ações do SBC, download dos logs e
Restart All. Cada linha tem a hora, a ação, os drones e o resultado. O arquivo é um CSV por dia em
`BeSwarm/OperatorLog/AAAA-MM-DD.csv`, dentro da pasta de dados do app; **Export CSV…** grava uma cópia onde você
quiser.

![Janela Operator log com camadas de RTL, cerca e reunião, Go / No-Go, missão, decolagem e pouso](imagens/35-fleet-operatorLog.png)

**No código:** `src/Vehicle/FleetOperatorLog.cc` e `src/FlyView/FleetOperatorLogWindow.qml`.

#### Restart All

**Restart All** recomeça do zero, como se o app tivesse acabado de abrir: esquece os drones da lista, as mensagens
e os silêncios deles, o estado dos comandos e os rastros no mapa. Mantém as configurações, os links salvos, os planos,
os mapas e o vídeo. Nada é mandado aos drones: os que continuam transmitindo voltam sozinhos em poucos segundos, como
drones novos. O log de telemetria até ali é fechado e gravado. Se há drones armados, a janela avisa que por alguns
segundos esses drones não ouvem a estação.

![Janela Restart All com o que ela esquece e o que mantém](imagens/19-fleet-restartAll.png)

**No código:** `src/Toolbar/RestartAllDialog.qml` e `src/Vehicle/FleetRestartController.cc`.

#### Fleet settings

Abre Settings > BeSwarm Fleet, a mesma página descrita em [BeSwarm Fleet](#beswarm-fleet):

![Fleet settings aberto pela tela Fleet: a página BeSwarm Fleet](imagens/18-fleet-fleetSettings.png)

### Plan: Fleet mission

Com dois ou mais drones conectados, o Plan mostra os botões **Fleet mission** e **Fleet fence & rally** no alto do
mapa. O painel **Fleet mission** manda a missão deste plano para todos os drones do alvo, cada cópia deslocada pelo
deslocamento do drone: X para leste, Y para norte e Z para cima, em metros. A casa e os pontos de ROI não se movem.

![Plan aberto por Fleet mission, com o painel da frota e um plano vazio](imagens/20-fleet-fleetMission.png)

- **Target**: o mesmo alvo do painel da frota.
- **Step**: em ordem de `MAV_SYSID`, o primeiro drone fica no plano e cada próximo se desloca um passo a mais (padrão
  X 0, Y 0, Z 5 m). Drones sem link mantêm o seu lugar na ordem.
- **Per vehicle**: você digita o deslocamento de cada drone na tabela; ele fica guardado por `MAV_SYSID`.
- A tabela mostra, por drone, X, Y, Z, as altitudes da missão ("Flies at") e o que há no drone agora ("Now": "no
  mission", "replaces N items", "flying, replaces its mission now" ou "lost, skipped").
- O mapa mostra o caminho de cada drone na sua cor, e o gráfico mostra a altitude de cada um ao longo do caminho.
- **Send mission to N vehicles** manda as missões. Uma janela mostra o resultado de cada drone, com **Retry Vehicle N**
  para quem falhou.

![Fleet mission em Step com Z de 5 m, os caminhos, "Paths stay at least 5 m apart" e o gráfico de altitudes](imagens/21-plan-fleet-mission.png)

As verificações usam o raio do alerta de proximidade (padrão 2 m):

- **Bloqueios** (ponto vermelho; o botão de envio fica desligado):
  - dois drones com deslocamentos mais próximos que o raio, porque ficam no raio um do outro mesmo voando juntos;
  - dois pontos de pouso mais próximos que o raio. Z não separa pontos de pouso: use X ou Y.
- **Avisos** (o envio continua possível): caminhos que só ficam afastados enquanto os drones voam juntos, e waypoints
  fora da cerca do plano.
- **Tudo certo**: "Paths stay at least N m apart, even if a vehicle falls behind".
- Sempre: o ponto mais alto da frota ("Highest").

![Fleet mission em Per vehicle com os drones a 1,5 m: bloqueio dentro do raio de 2 m e envio desligado](imagens/22-plan-bloqueio.png)

**No código:** `src/PlanView/FleetMissionPanel.qml`, `src/PlanView/FleetMissionProfileChart.qml`,
`src/MissionManager/FleetMissionController.cc`; os botões em `src/PlanView/PlanView.qml`.

### Plan: Fleet fence & rally

O painel **Fleet fence and rally** manda a cerca do plano e um ponto de reunião próprio para cada drone conectado que
não está armado. Drones armados ficam de fora ("N armed drones will be skipped: land them first."), porque uma cerca
mandada a um drone no ar vale na hora.

![Plan aberto por Fence & rally, com o painel Fleet fence and rally sem cerca](imagens/23-fleet-fenceRally.png)

- **Fence**: os polígonos e círculos de cerca do plano. Sem cerca no plano, as cercas dos drones ficam como estão.
  "Enable the fence on every drone (FENCE_ENABLE = 1)" também liga a cerca em cada drone.
- **Rally points, one per drone**: ponha um ponto de reunião no plano; ele é o centro. A partir dele, cada drone ganha
  um ponto, em ordem de `MAV_SYSID`, com **Spacing (m)** (padrão 2), **Layout** em **Line** ou **Grid**, **Direction
  (°)** (padrão 90) e **Altitude (m)** (padrão 15). O mapa mostra os pontos na cor de cada drone, e a lista diz o slot
  de cada um.
- **Send fence and rally to N drones** manda tudo e mostra o resultado de cada drone, com nova tentativa para quem
  falhou. Depois disso o Go / No-Go mostra Fence "on" e Rally "slot N".

![Painel com uma cerca e o centro dos pontos de reunião, pronto para mandar a 2 drones](imagens/24-plan-fence-rally.png)

**No código:** `src/PlanView/FleetGeoPanel.qml` e `src/MissionManager/FleetGeoController.cc`.

### Parâmetros entre drones

A página de parâmetros (Configure > Parameters, ou Parameters na tela Fleet) ganhou, com dois ou mais drones:

- a lista **Vehicle** no alto, que troca o drone da página sem sair dos parâmetros;
- a aba **Compare vehicles**;
- na janela de edição de um parâmetro, a parte **Also apply to other vehicles**: marque os drones e o valor salvo é
  gravado também nesses drones, depois de validado.

![Página de parâmetros com a lista Vehicle e a aba Compare vehicles](imagens/11-fleet-parameters.png)

A aba **Compare vehicles** mostra os parâmetros do drone da página lado a lado com os dos outros drones:

- **Only differences** mostra só as linhas com diferença;
- **Compare with** compara com este drone ("Vehicle 128 (this)") ou com um perfil;
- **Autopilot** e **SBC** escolhem os parâmetros da controladora ou do SBC;
- em laranja, o valor que difere; um clique nele edita o parâmetro naquele drone;
- **Set on all…**, em cada linha, grava o valor em vários drones de uma vez;
- quando o firmware de um drone deu outro nome ao parâmetro, a célula mostra "as NOME".

![Aba Compare vehicles com a busca WP_ e o WP_SPD diferente no Vehicle 129, em laranja](imagens/12-parametros-comparar.png)

**Set on all…** mostra o valor, os limites e o padrão, e a lista de drones com "now X → Y". Desmarque quem não deve
mudar e use **Save**. O resultado aparece numa mensagem do app e no Operator log.

![Janela "Set WP_SPD on all vehicles" com os dois drones e os valores atuais e novos](imagens/13-parametros-definir-em-todos.png)

**Perfis.** Um perfil é um conjunto nomeado de valores de parâmetros para a frota, da controladora e do SBC. **Manage
profiles…** abre a janela **Fleet parameter profiles**:

- **New from vehicle** cria um perfil com os parâmetros de um drone;
- **Load .params file…** cria um perfil a partir de um arquivo de parâmetros;
- **Save as file…**, **Rename** e **Delete** agem sobre o perfil escolhido;
- **Never copied between drones** é a lista do que um perfil nunca copia: calibração, ids, portas seriais, estatísticas
  e a altitude de RTL das camadas. Um nome por linha; `*` vale qualquer texto.

![Janela Fleet parameter profiles com o perfil Survey e a lista Never copied between drones](imagens/14-fleet-parameterProfiles.png)

Para aplicar um perfil, escolha-o em **Compare with** e use **Apply profile…**: a janela mostra, por drone, quantos
valores mudam e quais não se aplicam, e **Save** grava os valores nos drones marcados. O perfil escolhido em Compare
with é também o que a coluna Params do Go / No-Go confere. Os perfis ficam em `BeSwarm/Profiles`, dentro da pasta de
dados do app.

**No código:** `src/QmlControls/ParameterEditor.qml` e `src/QmlControls/ParameterEditorDialog.qml` (alterados),
`src/QmlControls/FleetParameterCompare.qml`, `FleetSetOnAllDialog.qml`, `FleetProfilesDialog.qml`,
`FleetProfileApplyDialog.qml`, e as classes `FleetParameterCompareModel`, `FleetParameterController` e
`FleetParameterProfiles` em `src/QmlControls/`.

### Configurações

#### BeSwarm Fleet

Settings > **BeSwarm Fleet** reúne as preferências da frota.

![Settings > BeSwarm Fleet, parte de cima: cores por MAV_SYSID, cores automáticas e logs do SBC](imagens/15-config-beswarm-fleet.png)

- **Drone colors by MAV_SYSID**: uma linha por `MAV_SYSID` com a cor (um clique abre a paleta), se está conectado e
  **Remove**, que apaga a cor guardada. **+ Add MAV_SYSID** dá cor a um id antes de ele se conectar.
- **Give unlisted ids an automatic color**: ids sem cor guardada recebem uma cor de uma paleta de 12, pelo
  `MAV_SYSID`.
- **Warn when two drones use the same MAV_SYSID (always on)**: lembra que esse aviso não se desliga.
- **SBC logs**: o endereço da pasta que o SBC de cada drone serve por HTTP, usado pelo Fleet logs. O padrão é
  `http://192.168.1.{100+sysid}:25000/`: `{100+sysid}` é 100 + `MAV_SYSID` (o fim do IP do SBC), `{sysid}` é o
  `MAV_SYSID` e `{hostname}` é o nome que o SBC informa. Abaixo, cada drone tem um campo para um endereço próprio;
  vazio, ele mostra o endereço calculado.

![Settings > BeSwarm Fleet rolada até o alerta de proximidade e a espera por link perdido](imagens/16-config-beswarm-fleet-proximidade.png)

- **Proximity alert**: "Warn when two vehicles get too close" liga o alerta; **Radius** é o raio em metros, de 0,5 a
  100 m (padrão 2 m).
- **Fleet flight summary**: **Wait for a lost link** é quanto tempo o voo da frota fica aberto esperando o link de um
  drone armado voltar, em segundos inteiros de 10 a 600 s (padrão 60 s).

Essas preferências, os grupos, o alvo, o retorno, a decolagem, os limites do Go / No-Go e os deslocamentos da missão
ficam no grupo `BeSwarmFleet` das configurações do app.

**No código:** `src/AppSettings/FleetSettingsPage.qml` (listada em `src/AppSettings/pages/SettingsPages.json`) e
`src/Vehicle/BeSwarmFleetSettings.h`, onde estão os padrões e as faixas (`kDefaultProximityRadiusM`,
`kDefaultCommLostGraceSec` e os vizinhos).

#### Fly View: opções da frota

Em Settings > Fly View, o grupo **Fleet Panel** tem os dois valores do reenvio:

- **Fleet RTL/Land sends**: quantas vezes o painel manda a troca de modo a cada drone (padrão 3, de 1 a 20);
- **Fleet RTL/Land interval**: os segundos entre dois envios ao mesmo drone (padrão 2 s, de 1 a 60 s).

Apesar do nome, os dois valem para HOLD ALL, RTL ALL, LAND ALL e Mode for ALL. São os mesmos campos "Send … times,
every … s" do painel.

![Settings > Fly View no grupo Fleet Panel, com 3 envios e intervalo de 2 s](imagens/17-config-fly-view.png)

**No código:** os Facts `fleetCommandAttempts` e `fleetCommandIntervalSec` em `src/Settings/FlyView.SettingsGroup.json`
e `src/Settings/FlyViewSettings.h`, mostrados por `src/AppSettings/pages/FlyView.SettingsUI.json`.

### Outras mudanças no QGC que o usuário vê

- **Mensagens dos veículos** (gaveta da barra de ferramentas): o botão **All vehicles…** abre a janela de mensagens da
  frota, e **Clear all vehicles** (com dois ou mais drones) apaga as mensagens de todos. Código:
  `src/Toolbar/MainStatusIndicator.qml`.
- **Parâmetros**: a lista Vehicle, a aba Compare vehicles e o "Also apply to other vehicles" (acima). Ao trocar de
  drone nessa lista, a página volta aos parâmetros do novo drone assim que chegam. Código:
  `src/Vehicle/VehicleSetup/VehicleConfigView.qml`.
- **Analyze > Onboard Logs**: o controlador de logs passou a aceitar um drone fixo (o Fleet logs usa um por drone) e
  para o download com segurança quando o drone sai. Código: `src/AnalyzeView/OnboardLogs/OnboardLogController.cc`.
- **Textos com o nome do app**: as mensagens que citavam "QGroundControl" agora usam o nome exibido, por exemplo o
  aviso do QGC "Warning: A vehicle is using the same system id as BeSwarm Vehicle GS".
- **Fechar o app**: grava o voo da frota em andamento antes de fechar os links.

## Parte 3: desenvolvimento

### Mapa do código

| Módulo | Arquivos principais | O que faz |
| --- | --- | --- |
| Preferências | `src/Vehicle/BeSwarmFleetSettings.{h,cc}` | Singleton com as preferências da frota (grupo `BeSwarmFleet`), seus padrões e faixas |
| Comandos | `src/Vehicle/FleetCommandController.{h,cc}`, `src/Vehicle/FleetRtlLayers.{h,cc}` | Comandos da frota com reenvio e escalonamento; camadas de RTL |
| Estado dos drones | `src/Vehicle/VehicleSbc.{h,cc}`, `src/Vehicle/FleetDuplicateIdDetector.{h,cc}`, `src/Vehicle/FleetGoNoGoModel.{h,cc}` | SBC de cada drone, `MAV_SYSID` repetido, Go / No-Go |
| Mensagens | `src/Vehicle/FleetMessageModel.{h,cc}`, `src/Vehicle/FleetMessageFilterModel.{h,cc}` | Mensagens de todos os drones e os filtros de cada janela |
| Voo e registros | `src/Vehicle/FleetFlightRecorder.{h,cc}`, `src/Vehicle/FleetFlightLog.{h,cc}`, `src/Vehicle/FleetOperatorLog.{h,cc}`, `src/Vehicle/FleetProximityMonitor.{h,cc}`, `src/Vehicle/FleetRestartController.{h,cc}` | Voo da frota e resumo, log do operador, alerta de proximidade, Restart All |
| Missão e cerca | `src/MissionManager/FleetMissionController.{h,cc}`, `src/MissionManager/FleetGeoController.{h,cc}` | Missão deslocada por drone, cerca e pontos de reunião |
| Parâmetros | `src/QmlControls/FleetParameterCompareModel`, `FleetParameterController`, `FleetParameterProfiles` (`.h`/`.cc`) | Comparar, gravar em vários drones, perfis |
| Logs | `src/AnalyzeView/OnboardLogs/FleetLogDownloader.{h,cc}` | Download do último voo de todos os drones |
| Fly | `src/FlyView/FlyViewFleetPanel.qml` e `src/FlyView/Fleet*.qml` | Painel, balões, confirmações, janelas e faixas |
| Tela Fleet | `src/FleetView/` | Menu lateral, Flight status, Flight summary e linha do tempo |
| Plan | `src/PlanView/FleetMissionPanel.qml`, `FleetMissionProfileChart.qml`, `FleetGeoPanel.qml` | Painéis da missão e da cerca da frota |
| Configurações | `src/AppSettings/FleetSettingsPage.qml`, `src/Settings/FlyView.SettingsGroup.json` | Página BeSwarm Fleet e os dois Facts do painel |
| Barra de ferramentas | `src/Toolbar/RestartAllDialog.qml`, `SelectViewDropdown.qml`, `MainStatusIndicator.qml` | Restart All, item Fleet do menu, botões das mensagens |
| Simulador | `src/Comms/MockLink/MockLink.{h,cc}`, `MockConfiguration.{h,cc}` | SBC simulado e id da placa, só para testes |
| Pacotes e SBC | `deploy/beswarm/` | Scripts dos pacotes Windows e Linux e os serviços do SBC |

O guia de merge tem uma entrada para cada um dos arquivos do fork, com os símbolos que ele toca: veja as seções 1 e 10
do [`MERGE-GUIDE.md`](MERGE-GUIDE.md).

### Como o fork se liga ao QGC

- **`src/MainWindow/MainWindow.qml`** guarda o estado da frota compartilhado pelas telas: o `FleetCommandController`
  (`mainWindow.fleetController`), o alvo (`fleetTargetIds`, `fleetTargetWord`), as janelas Messages, Go / No-Go, Fleet
  logs e Operator log com as funções que as abrem (`showFleetMessages`, `showFleetGoNoGo`, `showFleetLogs`,
  `showOperatorLog`, `showRestartAllDialog`, `showFleetView`), e as camadas por cima das telas: a faixa de proximidade,
  o aviso de fim de voo e a confirmação dos comandos.
- **Fly**: `FlyViewWidgetLayer.qml` põe o painel e a faixa de `MAV_SYSID` repetido; `FlyViewMap.qml` e
  `FlyViewGeoMap.qml` desenham o círculo de proximidade; `VehicleMapItem.qml` pinta os ícones.
- **Plan**: `PlanView.qml` tem os botões e os painéis da frota. **Menu**: `SelectViewDropdown.qml` abre a tela Fleet
  com `showTool`. **Configurações**: `SettingsPages.json` lista a página BeSwarm Fleet.
- **C++ do QGC**: `Vehicle` ganhou `sbc`, `audioMuted`, `prearmReasons`, `firmwareLabel` e `fleetFirmwareSupported`;
  `MultiVehicleManager` ganhou `fleetMessages`, `duplicateDetector` e os silêncios por drone; `FirmwarePlugin` ganhou
  `fleetFirmwareSupported()` e `fleetFirmwareName()`, implementados em `APMFirmwarePlugin`.
- A lista completa dos pontos de registro (CMake, módulos QML, testes) e dos membros acrescentados às classes do QGC
  está na seção 6 do [`MERGE-GUIDE.md`](MERGE-GUIDE.md).

### Padrões do fork

- **Preferências da frota** ficam em `BeSwarmFleetSettings`, no grupo `BeSwarmFleet` das configurações do app, com os
  padrões e as faixas como constantes no próprio `BeSwarmFleetSettings.h` (`kDefault…`, `kMin…`, `kMax…`). Só as duas
  opções do painel que aparecem em Settings > Fly View são Facts (`fleetCommandAttempts` e `fleetCommandIntervalSec`).
  Parâmetros dos drones continuam passando pelo Fact System do QGC.
- **Classes C++ para o QML** usam `QML_ELEMENT`, `QML_SINGLETON` ou `QML_UNCREATABLE` e entram no alvo do app pelo
  `target_sources` do `CMakeLists.txt` da pasta; não há `qmlRegister…`.
- **Comportamento de firmware** passa pelo firmware plugin (por exemplo, o modo de decolagem e o de pausa), nunca por
  `if (px4)`.
- **Arquivos da frota** vão para a pasta de dados do app (`AppSettings::savePath`), em `BeSwarm/FleetFlights`,
  `BeSwarm/Flights`, `BeSwarm/OperatorLog` e `BeSwarm/Profiles`.
- **Textos** do app em inglês, com `qsTr`/`tr`; o nome do app vem de `QGroundControl.appName`, nunca escrito à mão.
- **Testes**: um teste para cada módulo principal (`FleetCommandController` → `FleetCommandControllerTest`), em
  `test/Vehicle` ou `test/MissionManager`, com a base `FleetTestBase` para conectar drones MockLink. As telas são
  testadas em `test/QmlUITests` sobre `QmlUITestBase`, achando as peças da tela pelo `objectName`; por isso toda peça
  nova que um teste usa ganha um `objectName`.
- As regras de ouro do `AGENTS.md` e o `CODING_STYLE.md` valem para o código do fork como para o do QGC.

### Compilar

- **Windows**: siga o
  [`docs/superpowers/guides/windows-build-e-migracao.md`](../superpowers/guides/windows-build-e-migracao.md)
  (Visual Studio 2022 Build Tools, Qt 6.12.0 `msvc2022_64`, GStreamer, CMake e Ninja). Em resumo, dentro do shell de
  desenvolvedor do Visual Studio e com `QT_ROOT_DIR` definido:

  ```powershell
  cmake --preset Windows-debug              # Debug com testes, em build\Windows-debug
  cmake --build --preset Windows-debug
  ```

  O executável de testes é `build\Windows-debug\Debug\QGroundControl.exe`; para rodá-lo, ponha as pastas `bin` do Qt
  e do GStreamer no `PATH` (seção 3.5 do guia do Windows).
- **Linux**: o build roda no WSL, na distribuição `Ubuntu-26.04`, a partir de um commit. O preparo único do WSL e o
  `dist-linux.ps1` estão em [`deploy/beswarm/README.md`](../../deploy/beswarm/README.md).

### Testar

#### Drones simulados (MockLink)

No build Debug, Settings > **Mock Link** cria drones simulados: escolha "APM ArduCopter Vehicle" e clique em **Start
MockLink** uma vez por drone. Cada MockLink novo ganha o próximo `MAV_SYSID`, a partir de 128, então dois cliques dão
os drones 128 e 129, como nas capturas. **Stop One MockLink** desconecta um deles. O SBC simulado e o id da placa só
existem nos testes (`MockConfiguration::setCompanionParams` e `setBoardUid`); um MockLink aberto por essa página não
tem SBC.

O MockLink não é um drone de verdade: ele informa perda de mensagens alta e GPS fraco, a bateria cai 1 % por segundo
desde a conexão, e a altitude só muda com o comando de decolagem (no modo de pouso ele não desce). Use-o para testar
telas e fluxos, não números de voo.

#### Testes C++ da frota

São 19 testes, em `test/Vehicle` e `test/MissionManager`, rodados pelo ctest (na raiz do repositório):

```powershell
ctest --test-dir build\Windows-debug -C Debug --output-on-failure `
    -R '^(BeSwarmFleetSettingsTest|Fleet[A-Za-z]*Test|Vehicle(Sbc|AudioMute|PrearmReasons)Test)$' -E 'UITest'
```

Para um teste só: `build\Windows-debug\Debug\QGroundControl.exe --unittest:<Nome>`. Nenhum dos dois consoles diz qual
caso falhou: acrescente `--unittest-output <arquivo>.xml` e leia o JUnit XML gravado ao lado, como
`<arquivo>-<Nome>.xml`.

#### Testes de tela

Os testes de tela da frota são `FleetMissionUITest`, `FleetMultiVehicleUITest`, `FleetSbcColorsUITest`,
`FleetToolsUITest`, `FleetViewUITest` e `FlyViewFleetPanelUITest`. No Windows, pelo ctest (sem tela),
`FleetMissionUITest`, `FleetMultiVehicleUITest`, `FleetSbcColorsUITest` e `FleetToolsUITest` passam; `FleetViewUITest`,
`FlyViewFleetPanelUITest` e alguns testes de tela do upstream ainda falham ali (seção 8 do
[`MERGE-GUIDE.md`](MERGE-GUIDE.md)). Rode cada um na tela, com o monitor ligado. Com o monitor dormindo, o tempo se
esgota na espera da primeira conexão.

```powershell
$env:QSG_RHI_PREFER_SOFTWARE_RENDERER = '1'
$uiArgs = '--unittest:FleetViewUITest', '--onscreen', '--allow-multiple', '--unittest-output', "$env:TEMP\ui.xml"
$p = Start-Process -Wait -PassThru -NoNewWindow -FilePath build\Windows-debug\Debug\QGroundControl.exe `
    -ArgumentList $uiArgs
$p.ExitCode   # 0 passou; -N quer dizer N falhas, listadas em $env:TEMP\ui-FleetViewUITest.xml
```

#### Suíte completa

A forma de rodar a suíte completa (sem os testes de tela, exceto o `TopLevelViewsTest`) está na seção 8 do
[`MERGE-GUIDE.md`](MERGE-GUIDE.md), em "Full suite and the known failures". Na máquina Windows da equipe ela passa
inteira, então qualquer falha deve ser investigada. A mesma seção mostra como rodar os testes em Python dos serviços do
SBC (`tools/tests/test_beswarm_sbc_logs.py` e `tools/tests/test_beswarm_sbc_status.py`).

### Gerar os pacotes e os serviços do SBC

- **Windows**: `deploy\beswarm\dist-windows.ps1` compila o build Release, instala, testa a abertura do app sem Qt nem
  GStreamer no `PATH` e gera `BeSwarmVehicleGS-win64-portable.zip` com o `.sha256`.
- **Linux**: `deploy\beswarm\dist-linux.ps1` compila no WSL, gera `BeSwarmVehicleGS-linux-x86_64.AppImage` e testa a
  abertura do binário e do AppImage.
- Os dois gravam em `C:\gits\qgc-dist` por padrão. Parâmetros, pré-requisitos e o preparo do WSL:
  [`deploy/beswarm/README.md`](../../deploy/beswarm/README.md).
- **SBC**: os serviços `beswarm-sbc-status` (estado do SBC e comandos a ele, por MAVLink) e `beswarm-sbc-logs` (logs por
  HTTP) e os instaladores estão em [`deploy/beswarm/sbc/README.md`](../../deploy/beswarm/sbc/README.md).

### Refazer as capturas

As imagens deste guia vêm do teste de tela `BeSwarmDocsTourUITest` (`test/QmlUITests/BeSwarmDocsTourUITest.cc`). Ele
é registrado com `UT_REGISTER_TEST_STANDALONE`, sem `add_qgc_test`: nunca roda no ctest nem no CI, só quando chamado
pelo nome. Ele só roda no Windows; nos outros sistemas é pulado (`QSKIP`).

1. Compile o build Debug (veja [Compilar](#compilar)).
2. Apague a pasta `C:\BeSwarmDocsTour`, se sobrou de uma execução interrompida: com ela presente, o teste falha logo no
   começo, antes de apagar qualquer imagem. Se uma execução falhar no meio, `git checkout -- docs/beswarm/imagens`,
   rodado na raiz do repositório, traz as imagens de volta.
3. Num PowerShell na raiz do repositório, com as pastas `bin` do Qt e do GStreamer no `PATH`, aponte
   `BESWARM_DOCS_SHOTS_DIR` para o caminho absoluto de `docs/beswarm/imagens` e rode o teste na tela:

   ```powershell
   $env:QSG_RHI_PREFER_SOFTWARE_RENDERER = '1'
   $env:BESWARM_DOCS_SHOTS_DIR = (Resolve-Path docs\beswarm\imagens).Path
   $tourArgs = '--unittest:BeSwarmDocsTourUITest', '--onscreen', '--allow-multiple'
   $p = Start-Process -Wait -PassThru -NoNewWindow -FilePath build\Windows-debug\Debug\QGroundControl.exe `
       -ArgumentList $tourArgs
   $p.ExitCode   # 0 quando todas as telas foram capturadas
   ```

4. Deixe o monitor ligado e não mexa no mouse até o fim (cerca de 2 a 3 minutos): o teste captura a própria janela.

O que o teste faz:

- Fora do Windows, ou sem `BESWARM_DOCS_SHOTS_DIR`, ele é pulado (`QSKIP`) e não cria nada.
- Usa `C:\BeSwarmDocsTour` como pasta de dados do app, para que nenhuma janela mostre a pasta do usuário. A pasta não
  pode existir antes (passo 2) e é removida no fim.
- Depois de criar essa pasta, apaga da pasta de saída as imagens `NN-*.png` antigas e grava as novas como
  `NN-<nome>.png`, numeradas pela ordem da lista `kDocsTourScreens`. Uma tela que não pôde ser capturada faz o teste
  falhar no fim, com a lista "Screens of the guide failed".
- Grava as notas da execução em `%TEMP%\BeSwarmDocsTour-notes` (`tour-notes.txt` e `tour-log.txt`), nunca na pasta das
  imagens.
- Baixa mapas reais do Bing (tipo Road) se houver internet; sem internet usa o fundo do simulador.
- Muda configurações durante a execução (alvo, grupos, camadas de RTL, deslocamentos da missão, alerta de proximidade,
  perfil escolhido, limites do Go / No-Go, endereço dos logs do SBC, painel multi-veículo, pasta de dados, tipo de
  mapa) e devolve todas no fim; o perfil "Survey" que ele cria é apagado. A fala fica muda durante o teste.

Depois, confira as imagens novas, refaça a verificação de imagens do guia (cada imagem citada existe e cada imagem é
citada) e atualize o texto onde a tela mudou.

### Manter os documentos em dia

O `AGENTS.md` termina com a regra do fork: toda mudança no que o fork acrescentou ou alterou atualiza `docs/beswarm/`:

- a entrada do arquivo no guia de merge e a linha dele no índice. A regra e a verificação de cobertura estão na
  seção 9 do [`MERGE-GUIDE.md`](MERGE-GUIDE.md), e o índice, na seção 10;
- quando o usuário vê a mudança, este guia e as suas capturas. Uma tela nova ganha um nome no fim de
  `kDocsTourScreens` (assim as imagens que já existem mantêm o número), uma etapa no `BeSwarmDocsTourUITest` e uma
  seção aqui.

Os desenhos e planos de cada função do fork estão em `docs/superpowers/specs/` e `docs/superpowers/plans/`.
