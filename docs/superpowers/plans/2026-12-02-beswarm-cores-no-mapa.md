# Cores da frota nos ícones do mapa — plano de implementação

> **Para agentes:** SUB-SKILL OBRIGATÓRIA: use superpowers:executing-plans (ou subagent-driven-development) para executar
> este plano tarefa a tarefa. Os passos usam caixas de seleção (`- [ ]`).

**Objetivo:** pintar o ícone de cada drone no mapa com a cor exata da frota, com contorno, e opaco.

**Arquitetura:** só o `VehicleMapItem.qml` muda. Duas silhuetas `QGCColoredImage` (contorno maior atrás, cor da frota
na frente) substituem o tingimento `MultiEffect` quando o drone tem cor da frota; sem cor, o `Image` original continua.

**Tecnologia:** Qt 6.12 / QML, QGC `QGCColoredImage` e `QGCPalette`, teste de tela QtTest (`QmlUITestBase`).

**Desenho:** `docs/superpowers/specs/2026-12-02-beswarm-cores-no-mapa-design.md`

## Restrições globais

- Cor da frota: `BeSwarmFleetSettings.vehicleColor(vehicle.id)`; "tem cor" é `cor válida` (paleta automática ou escolhida).
- Contorno: `qgcPal.mapWidgetBorderLight` no drone ativo, `qgcPal.mapWidgetBorderDark` nos outros; contorno com 1,2× o
  tamanho do ícone.
- Opacidade do ícone: 1,0 se o drone é o ativo ou tem cor da frota; senão 0,5.
- Sem cor da frota, o ícone é o `Image` original do QGC, sem efeito.
- Sem `QTest::qWait(n)` nem `QTest::ignoreMessage` nos testes (AGENTS.md).

## Foco de revisão

1. Trocar o drone ativo com o mapa aberto: o contorno branco passa para o novo ativo e o antigo fica com o escuro.
2. Mudar a cor de um drone nas configurações com o mapa aberto: o ícone muda na hora, sem reabrir a tela.
3. Desligar a paleta automática com um drone sem cor escolhida: esse drone volta ao ícone original, e 50% se não ativo.
4. Rumo do drone: as duas silhuetas giram juntas, com o contorno sempre centrado na cor (verificação visual).
5. Mapa do Plan: usa o mesmo componente; conferir visualmente que o ícone aparece colorido lá também.

---

### Task 1: silhueta colorida no `VehicleMapItem`

**Arquivos:**
- Modificar: `src/FlightMap/MapItems/VehicleMapItem.qml`
- Teste: `test/QmlUITests/FleetSbcColorsUITest.h` e `.cc`

**Interfaces:**
- Produz (objectNames, com `<id>` = `vehicle.id`):
  - `vehicleMapIcon_<id>`: o `sourceItem` (dono da `opacity`);
  - `vehicleMapIconFill_<id>`: `QGCColoredImage` na cor da frota, visível só com cor;
  - `vehicleMapIconOutline_<id>`: `QGCColoredImage` do contorno, visível só com cor;
  - `vehicleMapIconPlain_<id>`: o `Image` original, visível só sem cor.

- [ ] **Passo 1: escrever o teste que falha** — `void _testMapIconColors();` em `FleetSbcColorsUITest`, depois de
  `_testVehicleColor`. Com um ArduCopter do MockLink ativo e um segundo conectado por `_connectSecondArduCopter`, com
  `setAutoColors(true)` e sem cores escolhidas para os dois:

```cpp
// para cada drone v (ativo = a, outro = b), com fill/outline/icon/plain = _visibleItemProperty(nome_<id>, ...)
QTRY_COMPARE(fill(v, "color").value<QColor>(), BeSwarmFleetSettings::instance()->vehicleColor(v->id()));
QTRY_COMPARE(outline(a, "color").value<QColor>(), QColor(QStringLiteral("#ffffff")));
QTRY_COMPARE(outline(b, "color").value<QColor>(), QColor(QStringLiteral("#000000")));
QTRY_COMPARE(icon(v, "opacity").toReal(), 1.0);
QVERIFY(!plain(v, "visible").isValid());                     // item escondido: _visibleItemProperty devolve inválido
// cor escolhida muda o ícone na hora
setVehicleColor(b->id(), QColor("#ffd24d"));  QTRY_COMPARE(fill(b,"color"), QColor("#ffd24d"));
// trocar o ativo passa o contorno branco para b
MultiVehicleManager::instance()->setActiveVehicle(b);
QTRY_COMPARE(outline(b,"color"), QColor("#ffffff"));  QTRY_COMPARE(outline(a,"color"), QColor("#000000"));
// sem cor: ícone original e 50% fora do ativo
setActiveVehicle(a); setAutoColors(false); removeVehicleColor(b->id());
QTRY_VERIFY(plain(b, "visible").isValid());  QTRY_COMPARE(icon(b, "opacity").toReal(), 0.5);
QTRY_COMPARE(icon(a, "opacity").toReal(), 1.0);
```

  O `cleanup()` já devolve cores, paleta automática e chaves do QSettings; desconectar o segundo drone com
  `_disconnectSecondArduCopter`.

- [ ] **Passo 2: compilar e ver o teste falhar**

  Rodar: `cmake --build build/Windows-debug --target QGroundControl` e
  `build\Windows-debug\Debug\QGroundControl.exe --unittest:FleetSbcColorsUITest --onscreen --allow-multiple --unittest-output <arquivo>.xml`
  (Qt e GStreamer `bin` no PATH, tela ligada).
  Esperado: `_testMapIconColors` falha por não achar `vehicleMapIconFill_<id>`.

- [ ] **Passo 3: implementar no `VehicleMapItem.qml`**

  - Tirar o `layer`/`MultiEffect` do `Image` e o `import QtQuick.Effects`.
  - `sourceItem`: `objectName: "vehicleMapIcon_" + (vehicle ? vehicle.id : "")`; `opacity` conforme as restrições.
  - Um `Item` do tamanho do ícone, com a `Rotation` do rumo, contendo: contorno `QGCColoredImage` (1,2×, centralizado,
    `source: vehicle.vehicleImageOpaque`, cor do contorno), silhueta `QGCColoredImage` (`_fleetColor`) e o `Image`
    original (`visible: !_hasFleetColor`). As silhuetas têm `visible: _hasFleetColor`.
  - `_fleetColor`, `_hasFleetColor` e o `Connections` de `colorsChanged` ficam como estão.

- [ ] **Passo 4: compilar e rodar o teste de tela**

  Mesmo comando do passo 2. Esperado: os 5 casos de `FleetSbcColorsUITest` e o novo passam, sem `FAIL` no XML.
  Rodar também `just lint` (ou `prek run --files` nos três arquivos): `Lint QML files` e `clang-format` passam.

- [ ] **Passo 5: conferir na tela** — abrir o app com dois ArduCopter do MockLink e capturar o mapa do Fly e do Plan:
  cores iguais às faixas dos cards, contorno branco no ativo.

- [ ] **Passo 6: commit**

```bash
git add src/FlightMap/MapItems/VehicleMapItem.qml test/QmlUITests/FleetSbcColorsUITest.h test/QmlUITests/FleetSbcColorsUITest.cc
git commit -m "feat(map): paint each vehicle icon in its exact fleet color"
```
