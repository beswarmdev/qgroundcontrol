# Tela Fleet e seis funções novas da frota — design

Data: 2026-12-01
Mockups aprovados: canvas "BeSwarm GS — mockups da frota", páginas 13 a 16
(<https://claude.ai/artifact/99oiHW8eMJkbgncC4wCrU2>).

## Intenção

Hoje as funções para vários drones ficam espalhadas por 7 lugares do programa: painel da frota no Fly View, botões do
menu principal, Plan, Configure e Settings. O operador quer **um lugar só** que leve a tudo o que é da frota, e quer
seis funções novas para voar vários drones ao mesmo tempo:

1. **HOLD ALL**: parar todos os drones no lugar com um comando.
2. **Alerta de proximidade** entre drones.
3. **Tabela de telemetria em voo**, um drone por linha.
4. **Missão da frota**: um só plano enviado a todos, cada drone deslocado por um offset próprio em X, Y e Z.
5. **Mudar o modo de todos** de uma vez.
6. **Resumo do voo da frota** depois que todos pousam.

## Objetivos

- Uma tela "Fleet" no menu principal, como Analyze e Configure, com um menu lateral que leva a todas as funções da
  frota, novas e existentes.
- As seis funções acima, com as telas aprovadas nos mockups.
- Os comandos de frota (HOLD, modo, START MISSION) seguem o mesmo comportamento dos que já existem: alvo
  (All / grupo / selecionados), confirmação que mostra o que acontece com cada drone, reenvio e resultado por drone,
  registro no Operator log.

## Não-objetivos

- Coordenar os drones em tempo real (evitar colisão automaticamente, formação ativa, desvio). O alerta de proximidade
  só avisa; quem age é o operador.
- Missões diferentes por drone. A missão da frota é sempre o mesmo plano, deslocado.
- Escalonar a missão por tempo (um drone começa N segundos depois para abrir distância ao longo do trajeto) além do
  escalonamento de decolagem que já existe.
- Ler logs de bordo (DataFlash) para o resumo. O resumo usa só a telemetria que a estação recebeu.
- Teto de altitude da cerca: o programa não conhece o FENCE_ALT_MAX do plano, então a missão da frota mostra a maior
  altura, mas não compara com um teto (o mockup mostrava "under its 100 m ceiling"; esse trecho sai).

## Anti-objetivos

- Um alerta que toca o tempo todo e o operador passa a ignorar. Por isso o alerta só vale quando pelo menos um dos dois
  drones está voando e tem histerese.
- Um comando de frota que vai para drones que o operador não viu na confirmação.
- Mudar o comportamento dos comandos que já existem (RTL, LAND, TAKEOFF, FORCE ARM, REBOOT), a não ser a posição do
  LAND ALL no painel.

## Restrições

- QGroundControl 5 (fork "BeSwarm Vehicle GS"), Qt 6.12, C++20, QML; ArduPilot 4.7 ou mais novo.
- Regras do AGENTS.md: dados do veículo vêm do Vehicle e dos Facts; checar `Vehicle*` nulo; comportamento por firmware
  via `vehicle->firmwarePlugin()` e os modos do Vehicle (`pauseFlightMode`, `missionFlightMode`, `rtlFlightMode`…),
  nunca `if (px4)`; sem `Q_ASSERT`; tipos registrados com `QML_ELEMENT`/`QML_SINGLETON`; textos com `qsTr`.
- Ajustes da estação seguem o padrão do `BeSwarmFleetSettings` (propriedades com QSettings), não parâmetros do veículo.
- Textos da interface em inglês, como o resto do programa.
- Testes: C++ com `FleetTestBase`/MockLink; UI tests em `test/QmlUITests`; sem `QTest::qWait(<n>)` fixo.

## Abordagens consideradas e escolhas

| Assunto | Opções | Escolhida | Por quê |
| --- | --- | --- | --- |
| Onde fica o menu da frota | A) tela própria "Fleet" (como Analyze); B) botão FROTA na barra de cima com menu suspenso; C) gaveta lateral no Fly View | **A** | Lugar fixo e com espaço para tabelas; o operador pediu "um menu inteiro" |
| Como medir a proximidade | Cilindro (12 m na horizontal e 5 m na vertical); esfera 3D | **Esfera de raio ajustável, 2 m por padrão** | Escolha do operador |
| Painel da frota no Fly View | A) só ganha HOLD ALL; B) ganha HOLD ALL, "Mode for ALL" e modo tabela | **B** | Em voo o operador fica no mapa |
| De onde se envia a missão da frota | A) painel no Plan, como o "Fleet fence & rally"; B) tela própria na Fleet | **A** | Segue o padrão da cerca e do rally, com o plano à vista |
| Deslocamento da missão | Só altura; altura e deslocamento fixo opcional; **X, Y e Z** | **X, Y e Z** | Pedido do operador; também separa os pontos de pouso |
| Resumo do voo | A) tabela e eventos; B) linha do tempo | **As duas, em abas "Table" e "Timeline"** | Pedido do operador |

## Design por parte

### 1. Tela Fleet e menu principal (mockups: página 13)

- **Menu principal** (`SelectViewDropdown.qml`): entra o botão **"Fleet"** logo depois de "Plan", com o ícone de três
  drones. Saem os botões "Restart All", "Fleet Logs" e "Operator Log"; esses itens passam a ficar dentro da tela Fleet.
  O botão aparece sempre, com qualquer número de veículos.
- **Atalho no painel da frota**: um ícone no cabeçalho do painel abre a tela Fleet.
- **A tela**: aberta por `mainWindow.showFleetView()`, que usa `showTool()` como a Analyze. Menu lateral com grupos e
  itens:
  - IN FLIGHT: **Flight status** (página nova), **Messages** (abre a janela de mensagens da frota).
  - BEFORE FLIGHT: **Go / No-Go** (abre a janela existente), **Fleet mission** (abre o Plan com o painel da missão da
    frota aberto), **Fence & rally** (abre o Plan com o painel "Fleet fence & rally" aberto), **Parameters** (abre a
    página de parâmetros), **Parameter profiles** (abre a página de parâmetros; se houver como abrir direto o
    gerenciador de perfis, abre ele).
  - AFTER FLIGHT: **Flight summary** (página nova), **Fleet logs** e **Operator log** (abrem as janelas existentes).
  - SETTINGS: **Restart All** (abre o diálogo existente), **Fleet settings** (abre Settings → BeSwarm Fleet).
- Itens marcados "new" nos mockups são só destaque visual de mockup; não vão para o programa.
- **Um controlador de comandos só**: hoje o `FleetCommandController` é criado dentro do `FlyViewFleetPanel`. Como a
  tela Fleet também manda comandos, ele passa a ter uma instância única compartilhada pelo painel e pela tela Fleet (por
  exemplo, criada no `MainWindow` e passada aos dois), para que "busy", resultados e cancelamento sejam os mesmos dos
  dois lados. O mesmo vale para o `FleetConfirmOverlay`, que precisa aparecer por cima da tela Fleet também.

### 2. HOLD ALL (mockups: página 14)

- Novo comando no `FleetCommandController`: **Hold**. Para cada drone do alvo que está voando, troca para
  `vehicle->pauseFlightMode()` (no ArduCopter, BRAKE). Usa o mesmo mecanismo de RTL/LAND: modo alvo, reenvio
  ("Send N times, every N s") e confirmação quando o modo muda.
- Drones no chão: "Skipped (not flying)". Firmware sem modo de pausa: "Unsupported". Sem link: reenviado como
  RTL e LAND, com "May not arrive (comm lost)" na confirmação.
- Um drone que está decolando ou começando a missão (armando, subindo, ou com o START aceito e ainda sem voar)
  também para: aparece como "Brake (stops its takeoff)", e os passos escalonados que faltam do TAKEOFF ou do
  START MISSION são cancelados.
- Confirmação de uma etapa, como RTL e LAND, com a lista "Vehicle / Now / Will be". Um drone em missão aparece como
  "Brake (leaves its mission)".
- Registro no Operator log como os outros comandos.

### 3. Mudar o modo de todos (página 14)

- Novo comando **SetMode(mode)** no `FleetCommandController`, mesmo mecanismo do Hold, com o modo escolhido como modo
  alvo.
- A lista de modos é a **interseção** de `vehicle->flightModes()` dos drones do alvo que estão com link. Se a
  interseção ficar vazia, o controle fica desabilitado com o motivo.
- Escolher um modo abre a confirmação com "Now / Will be" por drone. Quem está em missão: "(leaves its mission)". Quem
  já está no modo: "Skipped (already in <mode>)".
- No painel do Fly View: linha "Mode for ALL [modo ▾] [SET]". Na página Flight status: botão "Mode for all…".

### 4. Alerta de proximidade (página 14)

- Novo objeto C++ **FleetProximityMonitor** (um só, sempre ativo, mesmo fora do Fly View), que a cada 0,5 s calcula a
  distância 3D entre cada par de drones:
  - horizontal: `QGeoCoordinate::distanceTo` entre as posições;
  - vertical: diferença de altitude AMSL;
  - distância = raiz da soma dos quadrados.
- Um par entra em alerta quando a distância fica **menor que o raio** (a esfera em volta de cada drone tem o raio do
  ajuste; o outro drone dentro dela dispara o alerta). Sai do alerta quando passa de **raio + 0,5 m** (histerese).
- Só conta o par se **pelo menos um dos dois está voando** (`vehicle->flying()`), os dois têm posição válida e nenhum
  está com link perdido.
- Enquanto houver par em alerta:
  - faixa vermelha no topo da janela, visível em qualquer tela (Fly, Plan, Fleet…): "Vehicle 1 and Vehicle 2 are
    1.6 m apart (limit 2 m)"; com mais de um par, mostra o mais próximo e "+N more";
  - aviso falado pelo `AudioOutput` ao entrar em alerta e a cada **5 s** enquanto durar: "Vehicle 1 and vehicle 2 too
    close"; o "Muted" de cada drone no painel não cala esse aviso (só o mudo geral do programa);
  - no mapa do Fly View, um círculo vermelho tracejado em volta do par com a distância;
  - nas tabelas, as linhas dos dois em vermelho.
- Expõe para o QML: a lista de pares em alerta, e para cada drone o drone mais perto e a distância (coluna "Nearest").
- Ajustes novos em `BeSwarmFleetSettings`, mostrados em Settings → BeSwarm Fleet, grupo "Proximity alert":
  - `proximityAlertEnabled` (padrão: ligado);
  - `proximityRadiusM` (padrão **2.0 m**; mínimo 0.5, máximo 100);
  - textos de ajuda dos mockups, incluindo o aviso de que GPS comum erra de 1 a 3 m e que, para um raio pequeno, o
    ideal é RTK.
- Cada entrada em alerta é registrada para o resumo do voo (par, distância mínima, hora).

### 5. Tabela de telemetria (página 14)

- **Página Flight status** da tela Fleet: título com "4 vehicles · 3 flying · 1 lost", a faixa de proximidade quando
  houver, a linha de comandos (Target, HOLD ALL, RTL ALL, LAND ALL, "Mode for all…") e a tabela completa, uma linha
  por drone com a faixa de cor do MAV_SYSID:
  Vehicle, Mode, Alt (m) relativa, Speed (m/s) no solo, Battery (% · V), Time left, GPS (satélites · HDOP),
  Waypoint (atual / total, só em missão), Link loss (%), Home (m), Nearest (distância 3D e qual drone).
- Cores: Nearest em vermelho dentro do raio; bateria e tempo em laranja abaixo do limite de aviso de bateria que já
  existe nos ajustes; drone sem link em cinza com "lost N s".
- **Painel do Fly View (opção B)**: chave "Cards | Table" no cabeçalho, lembrada entre sessões. No modo tabela, o
  painel fica mais largo e mostra Vehicle, Mode, Alt, Battery, Nearest e Link no lugar dos cartões.
- Botões do painel, nesta ordem:
  - [HOLD ALL | RTL ALL | LAND ALL];
  - [Mode for ALL ▾ | SET];
  - [TAKEOFF ALL 5 m | START MISSION ALL];
  - [FORCE ARM ALL | REBOOT ALL];
  - linha "Send N times, every N s".
  O LAND ALL sobe para a fila do HOLD e do RTL. O painel não fica mais alto que hoje.

### 6. Missão da frota (página 15)

- No Plan, um botão **"Fleet mission"** ao lado do "Fleet fence & rally" abre um painel lateral (abrir um fecha o
  outro). O item "Fleet mission" da tela Fleet abre o Plan com esse painel.
- **Offsets**: X para leste, Y para norte, Z para cima, em metros, presos ao mapa. Dois modos:
  - **Step**: um vetor (X, Y, Z) somado a cada drone seguinte do alvo, em ordem de MAV_SYSID. O primeiro fica em
    (0, 0, 0). Padrão: X 0, Y 0, Z +5 m. A posição de cada drone na ordem conta os drones do alvo sem link, para que os
    offsets não mudem quando um cai.
  - **Per vehicle**: X, Y e Z digitados por drone.
  - Modo, passo e offsets por MAV_SYSID ficam salvos em `BeSwarmFleetSettings`.
- **Aplicação**: a missão do plano é convertida em `MissionItem`s, como no envio normal. Para cada drone, cópia com:
  - itens com coordenada (waypoints, loiter, land, spline, takeoff…): latitude e longitude deslocadas X metros para
    leste e Y para norte; altitude + Z, em qualquer referência de altitude;
  - os itens de pouso (land, VTOL land, payload place) só mudam de latitude e longitude: o drone desce até o chão,
    então o Z não separa os pontos de pouso;
  - o item 0 (home) e os itens de ROI não são deslocados: a câmera de todos aponta para o mesmo ponto;
  - itens sem coordenada ficam iguais.
  A cópia vai para o drone pelo `missionManager()->writeMissionItems()`.
- **Verificações**, refeitas a cada mudança enquanto o painel está visível:
  - **Bloqueia o envio (vermelho)**: dois drones com offsets a menos que o raio de proximidade um do outro, ou seja,
    juntos dentro da esfera mesmo voando lado a lado no tempo.
  - **Bloqueia o envio (vermelho)**: os pontos de pouso de dois drones a menos que o raio na horizontal. Com o passo
    padrão (só Z), um plano que termina em pouso precisa de offset em X ou Y.
  - **Só avisa (laranja)**: os trajetos deslocados de dois drones chegam a menos que o raio quando se ignora o tempo
    (distância mínima entre as polilinhas 3D, incluindo a subida de cada drone a partir de onde está até o primeiro
    waypoint). Texto: "apart only while they fly in step". Em voo, o alerta de proximidade cobre esse caso.
  - **Só avisa (laranja)**: um waypoint deslocado fica fora de um polígono ou círculo de inclusão da cerca do plano.
  - **Informa**: a maior altura entre todos os drones.
  - Para comparar alturas entre drones, usa a altitude AMSL do home de cada um quando conhecida; senão, considera os
    homes na mesma altura.
- **Alvo**: o mesmo ajuste "Target" do painel da frota (All / grupo / selecionados).
- Itens complexos (survey, corredor…) entram já convertidos em waypoints, então cada waypoint gerado é deslocado.
- **Tabela** do painel: Vehicle, X, Y, Z, Flies at (faixa de altura), Now (missão que o drone tem: "no mission",
  "replaces N items", "lost, skipped"; drone voando: "flying, replaces its mission now", em laranja).
- **Gráfico de perfil** (altura × distância ao longo do trajeto, uma linha por drone) e, no mapa do Plan, o trajeto
  deslocado de cada drone como uma linha na cor dele (aproximando o mapa, as linhas se separam). O quadro "Zoom at
  waypoint" do mockup não é implementado.
- **Envio**: "Send mission to N vehicles" (N = drones do alvo com link). A janela de resultado mostra, por drone,
  enviado / falhou / pulado, com "Retry" nos que falharam, como na cerca e no rally. Registro no Operator log.
- **START MISSION ALL** (novo comando no `FleetCommandController`), no painel do Fly View e na página Flight status:
  - drone voando: troca para `missionFlightMode()`;
  - drone no chão: modo guiado, arma e manda `MAV_CMD_MISSION_START`, como `APMFirmwarePlugin::startMission`, em
    passos com tempo-limite como o TAKEOFF ALL;
  - respeita "Takeoff / land: One by one" e o intervalo do escalonamento;
  - drone sem missão: "Skipped (no mission)"; sem link: "Skipped (comm lost)", conferido de novo na vez de cada
    drone escalonado;
  - confirmação com "Now / Will" por drone; o comando age só nos drones que a confirmação mostrou partindo. Um drone
    que mudou depois (ganhou missão, voltou o link) fica "Skipped (not confirmed)".

### 7. Resumo do voo da frota (página 16)

- Novo objeto C++ **FleetFlightRecorder**, sempre ativo:
  - **Voo da frota**: começa quando um drone arma e nenhum estava armado; termina quando nenhum drone com link está
    armado e nenhum drone armado perdeu o link há menos de 60 s (o link de todos pode cair junto, com os drones no
    ar). Se o link volta com o drone armado nesse tempo, o voo continua. Um drone que perde o link e não volta tem
    os dados encerrados na hora da perda, e o voo termina na hora da última perda.
  - **Por drone**, amostras a 1 Hz entre armar e desarmar:
    - tempo de voo, altura máxima, maior distância de casa, distância percorrida (soma dos deslocamentos horizontais);
    - bateria no início e no fim e menor tensão;
    - waypoints alcançados / total;
    - como terminou: último modo antes de pousar + "landed", ou "Comm lost at hh:mm:ss";
    - distância mínima a outro drone e qual (do `FleetProximityMonitor`);
    - número de mensagens com gravidade de aviso ou pior;
    - perda de link;
    - trechos de modo de voo com hora de início e fim.
  - **Eventos**: armou e decolou, perdeu o link, alertas de proximidade, mensagens de aviso ou pior, pousou ou
    desarmou, e os comandos do operador lidos do Operator log no intervalo do voo.
  - Ao terminar o voo, salva um JSON por voo numa pasta "FleetFlights" ao lado do arquivo do Operator log. Se o
    programa fechar durante um voo, salva o que tiver, marcado como incompleto.
- **Página Flight summary** da tela Fleet:
  - seletor de voo (arquivos salvos, o mais recente primeiro);
  - totais: duração, quantos voaram / pousaram / se perderam, maior aproximação, alertas de proximidade, comandos do
    operador;
  - botões "Open fleet logs" e "Export CSV" (a tabela, uma linha em branco e os eventos);
  - **aba Table**: tabela por drone e lista de eventos;
  - **aba Timeline**: uma faixa por drone colorida pelo modo de voo, com marcas de proximidade, aviso e perda de link,
    linhas tracejadas nos comandos do operador, e a tabela compacta embaixo.
  - Números de drone que perdeu o link aparecem com "+" (pelo menos isso) ou "?" (desconhecido).
- **Aviso no fim do voo**: quando o voo da frota termina, uma faixa no topo do Fly View: "Fleet flight ended · 21 min ·
  3 landed · 1 lost · N proximity alerts" com "Open summary", que abre a tela Fleet nessa página.
- Diferença em relação ao mockup: "Ended" não lê o texto da mensagem para dizer "Battery failsafe"; o failsafe aparece
  como evento e marca laranja, e "Ended" mostra o modo, por exemplo "RTL, landed".

## Decisões tomadas por mim (para revisão)

- Alerta quando a distância entre os centros fica menor que o raio (e não quando duas esferas se encostam, que seria o
  dobro).
- Histerese de 0,5 m, cálculo a cada 0,5 s, aviso falado a cada 5 s.
- HOLD ALL com confirmação de uma etapa, como RTL e LAND.
- Modos oferecidos em "Mode for all": só os que todos os drones do alvo têm.
- LAND ALL sobe para a fila do HOLD/RTL para o START MISSION ALL caber sem aumentar o painel.
- Offsets presos ao mapa (leste/norte), não ao rumo do trajeto; a ordem do Step conta drones sem link.
- Home e ROI não são deslocados.
- Padrão do Step: X 0, Y 0, Z +5 m (o X +3 m dos mockups é só exemplo).
- Enviar a missão da frota a um drone que está voando é permitido, com aviso laranja.
- O aviso falado de proximidade ignora o "Muted" de cada drone; só o mudo geral do programa o cala.
- O monitor de proximidade olha todos os drones conectados, não só o alvo.
- Sem comparação com teto da cerca (o programa não conhece o teto).
- Um `FleetCommandController` e um `FleetConfirmOverlay` compartilhados pelo painel e pela tela Fleet.
- O botão "Fleet" aparece sempre no menu, com qualquer número de veículos.
- O resumo é salvo em JSON por voo; o CSV é só exportação.

## O que fica para quem constrói

- Nomes de arquivos e classes QML, desde que sigam os padrões existentes (FleetView em pasta própria registrada no
  CMake, como AnalyzeView).
- Como cada página da tela Fleet é carregada (Loader por seção ou páginas fixas).
- Algoritmo da distância mínima entre segmentos 3D e conversão para metros locais (ENU a partir do primeiro
  waypoint).
- Como mostrar a tabela compacta no painel sem duplicar código da tabela completa.
- Ícones, cores exatas e tamanhos, seguindo os mockups e o `qgcPal`.
- Testes: C++ para o monitor de proximidade (distância, histerese, regra de "voando", drone sem link), para os
  offsets (deslocamento dos itens, verificações), para o gravador do voo (início e fim do voo, números) e para os
  comandos novos (Hold, SetMode, StartMission, pulos); UI tests para o menu, a tela Fleet, o painel e o painel do
  Plan.
