# Recuperação do terreno e dos briefings Wisp — 3 de dezembro de 2026

## Terreno
O pacote `ground-v92-watchtower-foundations-ceiling.pak` continha 392 recursos, mas omitiu 39 texturas presentes na v89 e ainda referenciadas por `content/data/board.json`. O log real `JOGAR-log.txt` repetia a ausência de `ground/layer/variant-wisp-photo-woods-mud-v01/color.tex`, bloqueando o terreno e mostrando o piso provisório cinza.

`restore_missing_ground_assets.py` criou `build/ground/ground-v93-restored-missing-terrain.pak`: preservou os 392 recursos da v92 e recuperou os 39 ausentes diretamente da v89. Todos os blocos foram comparados byte a byte; nenhuma imagem foi recriada, recomprimida, recolorida ou substituída. Os pacotes originais continuam preservados. Nenhum Cooker foi executado.

`package-proof.json` lista os 431 recursos, a origem e o SHA-256 dos blocos. Todas as texturas de camadas referenciadas pelo board estão presentes. `JOGAR.bat` usa a v93, mantendo a v92 como fallback. A captura interna `wisp-crossing-fixed.png` mostrou o mapa novamente com seu terreno; o log dessa execução não apresenta a falta de textura observada no jogo.

## Briefings
A arte original `content/briefings/brief-wisp-forest.jpg` continua idêntica ao original registrado em `da11486b` (blob `7183a9193102acdddccc83c453468323709a3603`).

O vínculo explícito foi registrado para Wisp Forest 1, Wisp Forest 2 e os IDs observados `wisp-forest-revisited`, `wisp-forest-revisited-v02` e `wisp-forest-revisited-v03`, que não tinham vínculo próprio. A seleção do panorama não participa desse vínculo. Nenhuma imagem de briefing ou panorama foi modificada.

O teste C++ executa as funções reais de resolução antes/depois: 206 outros IDs preservados, três IDs das revisões corrigidos e ambas as missões resolvendo a arte original. `briefing-path-check.log` contém o resultado.

## Limites de operação
Nenhum controle de mouse, teclado ou janelas é usado nesta conclusão. As capturas usam o modo interno sem janela. Os arquivos de save de conferência são cópias separadas nesta pasta; o save real não é alterado. Backups anteriores do inicializador e do executável permanecem nesta pasta e não entram no commit.

## Estado final
Sandbox.exe recompilado com sucesso em 3 de dezembro de 2026, 2:35 PM; trava do Sol passou. As capturas internas `wisp1-briefing.png` e `wisp2-briefing.png` mostram a arte original nas duas telas e encerraram com sucesso. A arte original permanece byte a byte idêntica. O pacote recuperado contém as 131 texturas exigidas pelo board, nenhuma ausente. As cenas reais de Wisp Forest 1 (012) e Wisp Forest 2 (007) também renderizaram com sucesso em capturas internas separadas (`wisp1-terrain.png`, `wisp2-terrain.png`), sem erro de textura ausente. O teste adicional `mission-test` de troca automática travou antes da cena e foi encerrado; não é registrado como aprovado. A troca automática entre mapas permanece sem validação nesta tarefa.
