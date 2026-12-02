# Documentação do fork BeSwarm — desenho

Data: 2026-12-02. Abordagem escolhida pelo usuário: (A), os dois documentos no repositório em `docs/beswarm/`.

## Intenção

O fork BeSwarm Vehicle GS (do QGroundControl) cresceu desde 2026-11-09 sem um documento que reúna o que ele é. O
usuário quer dois documentos:

- **Guia do desenvolvedor (humanos).** Leitores: desenvolvedores da equipe que usam a ferramenta para voar e testar a
  frota e que também mexem no código e geram os pacotes. Depois de ler, eles precisam saber usar cada tela e função que
  o fork acrescentou, achar no código onde cada uma mora, compilar, testar com drones simulados (MockLink), gerar os
  pacotes e refazer as capturas do próprio guia.
- **Guia de merge (IA).** Leitores: agentes e modelos de IA que farão, no futuro, o merge do fork com o repositório
  original (`mavlink/qgroundcontrol`). Depois de ler, eles precisam saber, arquivo por arquivo, o que o fork mudou e por
  quê, como reaplicar cada mudança quando houver conflito, e como verificar o resultado.

## Escopo

- Tudo o que o fork mudou desde o ponto de partida: `git merge-base master upstream/master` = `6eb58f084`
  (QGC de 2026-11-06) até o `master` no momento da escrita. Hoje são 136 commits, 260 arquivos: 137 novos e 123 do QGC
  alterados; nenhum apagado ou renomeado.
- O guia de merge lista **todos** os 260 arquivos (o diff `6eb58f084..master`), mais os do próprio commit de
  documentação.

## Objetivos

- Guia do desenvolvedor em pt-BR, com capturas reais do app rodando com dois ArduCopter do MockLink.
- Guia de merge em inglês (mesma língua do código, dos commits e do QGC original), detalhado arquivo por arquivo.
- Capturas reprodutíveis: um teste de tela que só roda quando chamado pelo nome gera todas as imagens do guia.

## Não objetivos

- Documentar o QGC original ou traduzir a documentação dele (`docs/en`).
- Reescrever os guias que já existem; o guia do desenvolvedor aponta para eles:
  `docs/superpowers/guides/windows-build-e-migracao.md`, `deploy/beswarm/README.md`, `deploy/beswarm/sbc/README.md`,
  os desenhos em `docs/superpowers/specs/` e os planos em `docs/superpowers/plans/`.
- Mudar comportamento do app.

## Anti-objetivos (falha mesmo que "funcione")

- Uma função do fork que não aparece no guia do desenvolvedor, ou um arquivo do diff que não aparece no guia de merge.
- Descrição tirada só da mensagem de commit e que não confere com o código atual: cada afirmação sobre comportamento é
  conferida no código ou nos testes do `master`.
- Capturas que não podem ser refeitas, ou que mostram telas diferentes do código commitado.
- Dados pessoais nos documentos: nada de e-mail, nome de autor de commit ou caminho de usuário fora dos padrões que os
  scripts já usam (`C:\gits\...`).

## Restrições

- Pasta `docs/beswarm/`:
  - `docs/beswarm/guia-do-desenvolvedor.md` (pt-BR);
  - `docs/beswarm/imagens/*.png`, referenciadas por caminho relativo, com texto alternativo em pt-BR;
  - `docs/beswarm/MERGE-GUIDE.md` (inglês).
- Arquivos fora de `docs/beswarm/`: o teste das capturas (`test/QmlUITests/BeSwarmDocsTourUITest.h` e `.cc`), as
  duas linhas dele em `test/QmlUITests/CMakeLists.txt` e uma regra curta no fim do `AGENTS.md` (aprovada pelo usuário):
  toda mudança no que o fork acrescentou atualiza `docs/beswarm/`. Não mexer em `docs/en` nem `CLAUDE.md`.
- O teste das capturas:
  - registrado com `UT_REGISTER_TEST_STANDALONE`, sem `add_qgc_test`, como o `GeoMapPerfUITest`: nunca roda no ctest nem
    no CI;
  - pasta de saída lida da variável de ambiente `BESWARM_DOCS_SHOTS_DIR`; sem ela, o teste é pulado (`QSKIP`);
  - termina sem falha quando todas as telas foram capturadas (o aviso de `setGeometry` da janela é tratado com
    `ignoreLogMessage`, nunca com `QTest::ignoreMessage`);
  - sem `QTest::qWait(n)`; espera com `QTRY_*` ou `QTest::qWaitFor`;
  - parte do roteiro temporário `FleetVisualTourUITest` (fonte em `scratchpad/visual/tour-source/`), que já percorre a
    tela Fleet, o Plan e o painel com dois ArduCopter.
- Imagens: PNG, janela de 1600×900 (e 1280×720 só onde o tamanho da tela é o assunto), recortadas quando o assunto é
  pequeno; no máximo 10 MB somando todas.
- `just lint` passa nos arquivos novos (markdownlint, typos, editorconfig, clang-format, qmllint quando houver).
- Sem `git push` nem merge no `master` sem o OK do usuário.

## Abordagens

- **(A) Os dois no repositório, em `docs/beswarm/` (escolhida).** Versionados com o código, fora dos arquivos do QGC
  original, capturas reprodutíveis. Custo: alguns MB de imagens no repositório.
- **(B) Guia para humanos como documento compartilhado do Claude, guia de merge no repositório.** Fácil de mandar e
  comentar, mas fica fora do repositório e desatualiza quando o código muda.
- **(C) Guia dentro de `docs/en` (site do QGC).** Vira páginas do site, mas mexe em arquivos do QGC original (conflito
  justamente no merge) e o lint de lá exige inglês.

## Conteúdo — guia do desenvolvedor (pt-BR)

1. **O que é o BeSwarm Vehicle GS.** Fork do QGC, nome exibido, ArduPilot ≥ 4.7, foco em frota de vários drones.
2. **Uso, tela por tela, com capturas.** Uma seção por tela ou função do fork, cada uma com: para que serve, como usar,
   o que cada controle faz, avisos e limites (por exemplo, os bloqueios de missão), e onde mora no código. Cobre no
   mínimo:
   - identidade (nome, logos, ícones);
   - painel da frota no Fly (Cards e Table, alvo, retorno, decolar/pousar juntos ou escalonado, HOLD/RTL/LAND ALL,
     TAKEOFF ALL, START MISSION ALL, FORCE ARM ALL, REBOOT ALL, Mode for ALL, reenvio "X vezes a cada Y s", camadas de
     altitude de RTL, grupos, SBC, cores, aviso de MAV_SYSID repetido, motivos de não armar, som e fala);
   - tela Fleet (status do voo, tabela de telemetria, resumo do voo e linha do tempo, logs, log do operador,
     mensagens, Go/No-Go, Restart All, perfis e comparação de parâmetros, "definir em todos");
   - alerta de proximidade (faixa, fala, círculo no mapa);
   - Plan: Fleet mission (Step e Per vehicle, offsets X/Y/Z, gráfico do perfil, verificações e bloqueios) e Fleet fence
     & rally;
   - ícones do mapa na cor da frota;
   - configurações: página BeSwarm Fleet (cores, endereço do log do SBC, limites, proximidade, espera por link
     perdido) e as opções da frota em Fly View;
   - o que mais o fork mudou no QGC que o usuário vê (por exemplo, o editor de parâmetros, a barra de status, os logs
     da aba Analyze).
3. **Desenvolvimento.**
   - mapa do código: cada módulo do fork, seus arquivos e as classes centrais (`BeSwarmFleetSettings`,
     `FleetCommandController`, `FleetMissionController`, `FleetFlightRecorder` etc.), e como se ligam ao QGC;
   - padrões do fork (preferências da frota em `BeSwarmFleetSettings`, Facts para o resto, testes por módulo);
   - compilar (aponta para o guia do Windows e para o build Linux em WSL);
   - testar: testes C++ da frota, testes de tela na tela (não no ctest) no Windows, a lista de falhas já conhecidas
     nesta máquina, MockLink com dois drones;
   - gerar os pacotes (aponta para `deploy/beswarm/README.md`) e os serviços do SBC (`deploy/beswarm/sbc/README.md`);
   - refazer as capturas deste guia (`BeSwarmDocsTourUITest`) e manter os dois documentos em dia.

## Conteúdo — guia de merge (inglês)

1. **How to use this guide** and the fork baseline (merge-base `6eb58f084`, remotes `origin` and `upstream`).
2. **Merge procedure:** fetch `upstream`, merge into a branch, resolve conflicts with this guide, build, test, verify
   branding and packaging.
3. **Conflict hotspots:** the upstream files with the largest fork changes, ranked (for example `MainWindow.qml`,
   `ParameterEditor.qml`, `MockLink.cc`, `Vehicle.cc`/`.h`, `PlanView.qml`, `FlyViewMap.qml`, `MultiVehicleManager`).
4. **Upstream files modified by the fork (123):** one entry per file with: what the fork changed (each hunk's intent,
   with the symbols or QML ids it touches), why, the commits that touched it, how to re-apply on conflict, and the
   tests that cover it.
5. **Files added by the fork (137):** grouped by module; one entry per file with: purpose, where it is registered
   (CMake, QML module, resources, test list), and what it depends on in upstream code.
6. **Registration points and build system:** every CMake list, QML module, resource and test registration the fork
   adds to.
7. **Branding checklist:** names, icons, Android, iOS, macOS, Windows and Linux packaging assets.
8. **Verification after a merge:** build Windows and Linux, the fleet C++ tests, the UI tests on screen, the known
   failures on this machine, the packaging boot tests.
9. **Keeping this guide current:** the command that lists the fork's files, and the rule that every fork change
   updates its entry.
10. **File index:** a table of all files (path, added or modified, area, commits) so an agent can check coverage.

## Decisões minhas (o usuário pode mudar)

- Guia de merge em inglês; guia do desenvolvedor em pt-BR.
- Fundo do mapa nas capturas: preferir os mapas reais do provedor padrão; se o teste não conseguir baixá-los, aceitar o
  fundo do simulador e dizer isso no guia.
- Orçamento de 10 MB para as imagens.

## Decidido com o usuário

- Uma regra no `AGENTS.md` pede a todo agente que atualize `docs/beswarm/` quando mudar algo do fork. Ganho: os
  documentos não ficam desatualizados. Custo aceito: o `AGENTS.md` é do QGC original, então pode dar um conflito
  pequeno em merges futuros; o guia de merge registra essa entrada como qualquer outro arquivo alterado.

## Deixado para quem implementa

- A lista exata de capturas e o recorte de cada uma, desde que cada seção de uso tenha pelo menos uma.
- A ordem das seções dentro de cada parte e o nível de detalhe de cada entrada, desde que cumpram os objetivos.
