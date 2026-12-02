# Cores da frota nos ícones do mapa — desenho

Data: 2026-12-02. Desenho curto, aprovado pelo usuário a partir do mockup "Proposta".

## Intenção

O operador identifica cada drone no painel da frota pela cor da faixa do card. No mapa, o mesmo drone deve ter a mesma
cor, para que ele ache no mapa o drone que viu no painel sem ler o número.

Hoje o ícone do mapa (`VehicleMapItem.qml`) já recebe a cor da frota, mas como um tingimento de 90% (`MultiEffect`
`colorization: 0.9`) sobre o ícone original, que é escuro: o rosa `#ff6fcf` do Vehicle 128 vira vinho no mapa. Além
disso, o QGC desenha com 50% de opacidade todo drone que não é o ativo, o que desbota ainda mais a cor.

## Objetivos

- Drone com cor da frota (`BeSwarmFleetSettings.vehicleColor(id)` válida, da paleta automática ou escolhida): o ícone do
  mapa é a silhueta do ícone do veículo pintada exatamente com essa cor.
- Um contorno fino em volta da silhueta: branco no drone ativo, escuro nos outros, para que o ícone apareça em mapa claro
  e escuro e o drone ativo continue se destacando.
- Drone com cor da frota fica sempre 100% opaco.
- A cor muda no mapa assim que muda nas configurações (sinal `colorsChanged`), como hoje.

## Não objetivos

- Drone sem cor da frota (paleta automática desligada e nenhuma cor escolhida): fica exatamente como no QGC, com o ícone
  original e 50% de opacidade quando não é o ativo.
- Não muda o rótulo "Vehicle N", o indicador de azimute do gimbal, os ícones ADS-B nem o painel multi-veículo.
- Não muda a paleta nem a página de cores.

## Restrições

- O ícone continua sendo o do tipo de veículo (`vehicle.vehicleImageOpaque`, do FirmwarePlugin); só a cor muda.
- Cores do contorno vêm do `QGCPalette` (`mapWidgetBorderLight` e `mapWidgetBorderDark`), sem cor fixa no QML.
- Vale em todo mapa que usa `VehicleMapItem` (Fly e Plan).

## Abordagens

- **(a) Silhueta na cor exata com contorno (escolhida).** Usa o `QGCColoredImage`, que já pinta um SVG com uma cor
  exata sobre o seu canal alfa. Fica igual à faixa do card; perde o sombreado do ícone original.
- **(b) Ícone original com um anel colorido.** Mantém o visual do QGC, mas a cor só aparece no anel. Rejeitada pelo
  usuário.
- **Manter 50% nos não ativos.** Mostrado no mockup como alternativa; o usuário escolheu a proposta com 100%.

## Como (decidido)

- Dentro do `sourceItem`, um item que gira com o rumo contém: a silhueta de contorno (`QGCColoredImage`, 1,2× o tamanho,
  centralizada, cor do contorno) e por cima a silhueta na cor da frota (`QGCColoredImage`, tamanho normal). O `Image`
  original só aparece quando não há cor da frota.
- O `MultiEffect` de tingimento sai.
- `opacity` do `sourceItem`: 1,0 quando o drone é o ativo ou tem cor da frota; 0,5 nos outros casos.

## Deixado para quem implementa

- O fator exato do contorno (1,2× é o ponto de partida) e a ordem das propriedades no QML, seguindo o `CODING_STYLE.md`.
