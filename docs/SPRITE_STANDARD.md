# O padrão de um conjunto de sprites (abrir antes de qualquer sprite)

**Antes de tudo (AGENTS.md):** nunca parar, pausar, desfazer, tirar da fila ou encurtar o trabalho em andamento por causa de uma mensagem
do usuário. Ele escreve na hora para não esquecer; a mensagem entra na fila e o trabalho segue. Só para quando ele clica em Parar.

O usuário, 2026-11-25: o andar, as animações e o recorte do **Kael** (`content/sprites/kael-v3/cut.json`) são a qualidade que ele aprova;
todo conjunto novo ou refeito segue este arquivo, campo por campo. As ferramentas são as do pipeline do `AGENTS.md` (matte com
`video_matte.py`, corte com `video_sprite.py`); aqui está **como** usá-las. Na dúvida, abrir o `cut.json` do Kael e fazer igual.

## 0. Folhas da Hydra / Ludo (a fonte da verdade é o JSON que vem com elas)
O usuário, 2026-11-27: "desde que você começou a ignorar o JSON que vem com os arquivos do Hydra ficou tudo um lixo", "como você julga
se está certo se você não é formado em jogos? o Hydra é", "como é que ainda estamos tendo que te explicar para conferir todos os JSON?".
- Antes de qualquer corte de uma folha, abrir o JSON dela: os quadros (`frames`, a ordem), a duração de cada um (`duration`), o tamanho.
- A folha entra **inteira**, na ordem e no tempo do JSON: `first` 0, `last` o último quadro do JSON. Ninguém mede laço, escolhe trecho,
  encurta ou "limpa a emenda" de uma folha da Hydra: ela já foi feita para o jogo.
- Só muda o que o usuário pedir com todas as letras (ex.: o dano curto tirado do começo de uma folha de dano e queda).
- **Normal map da Hydra** (o usuário, 2026-11-30, o Penitente Acorrentado: "this one also has a normal map for us to try"): a folha
  com `<folha>-normal-map.webp` ao lado leva `"normalMap": true` no clipe. O `video_sprite.py` corta o gêmeo `<clipe>~n` dessa imagem
  com o alfa da própria folha e sem passo de cor (o mesmo recorte, a mesma posição, o mesmo espelho; espelhado, o vermelho vira); o
  apply põe o gêmeo na cozinha junto; o jogo acende cada pixel com ele (`sprites.hlsl`, `kSpriteNormalMap`). Vermelho = direita,
  verde = cima, azul = para quem olha; o valor liso dá a mesma luz de antes.
- Folha que chega numa pasta com o mesmo arquivo de outra (mesmo hash): dizer ao usuário logo, nunca cortar como a pose da pasta.
- **Borda branca da Hydra (`edgeFromFigure`)** (o usuário, 2026-11-30, a IdleV02 da OldNeera: "i want to know where these white edges
  came from", "can you do a better job ?"): a folha guarda nos pixels semitransparentes da borda a cor clara da parede de onde foi
  recortada (OldNeera: borda ~160 de cinza em volta de uma figura ~40), e o jogo desenha um contorno branco. Medir antes de cortar (a
  cor média da borda contra a da figura) e, quando a borda for clara numa figura escura, `"edgeFromFigure": true` no clipe (nos quatro
  specs): o contorno até 3 px da figura sólida pega a cor da figura ao lado; o alfa fica o da folha; uma parte fina e clara mais longe
  (a corda do arco) fica com a cor dela.

## 1. Os vídeos e o matte
- **O vídeo é lido onde o usuário o deixou** (Desktop, Downloads, qualquer pasta). Nunca pedir que ele mova, copie ou renomeie um vídeo
  para `Attachments`, e nenhum agente copia para lá (o usuário, 2026-11-30: "i never even put those videos on attachments, do you even
  need me to do that shit ?"): os scripts aceitam o caminho completo de onde ele está. As sessões antigas só alcançavam a pasta do
  projeto, por isso ele tinha de pôr tudo em `Attachments` ("it was very expecific you could only access files directly in
  attachments"); uma sessão que alcança o Desktop / Downloads lê de lá, e a que não alcança pede no app que a pasta seja acrescentada à
  sessão, nunca que ele mova o vídeo.
- Um matte por vídeo inteiro, `--crop` no lugar onde a figura fica (a caixa dela + margem), 12 núcleos, CPU, um por vez.
  **Sem `--crop`, o `video_matte.py` acha o lugar sozinho** (2026-12-01, o andar 3/4 da Isolde V2 recortado no quadro inteiro: borda
  mole, halo cinza, o cajado sumindo; o usuário: "deveriam", valendo para toda fila): a caixa da figura em 12 quadros do trecho, unidas,
  mais 8% da altura do quadro de cada lado (`<saída>/autocrop.txt`). **Não existe recorte com o quadro inteiro** (o usuário,
  2026-12-01: um jeito só, sempre igual). O crop é só a área da imagem que o modelo olha; não decide quais quadros entram (isso é de cada
  vídeo: o usuário, 2026-12-01, "cada video é um video alguns estão bugados cada um é unico"). Um trecho começado sem crop termina sem
  crop (um clipe nunca mistura dois recortes).
- **A vez do matte nunca pela palavra** (2026-11-30 e de novo 2026-12-03 2:05 AM, o usuário: "matte is not running", "não tem nada
  rodando agora"): o `video_matte.py` espera todo processo mais velho com a palavra `video_matte.py` na linha de comando. Uma fila
  lançada com essa palavra (`--holds-the-turn-of video_matte.py`, `--turn=...video_matte.py`) e que espera outra fila trava todos os
  mattes: o próximo matte espera a fila, a fila espera o matte. Para ir na frente: esperar o fim do processo da fila anterior pelo número
  dele (`WaitForSingleObject`, sem intervalo) e começar o matte na hora; ou começar o processo do matte já (ele entra na vez pela ordem de
  chegada). O app avisa no topo quando uma fila carrega a palavra sem rodar matte.
- **O gancho do Claude Code** (`tools/hooks/sprite_guard.py`, em `.claude/settings.local.json`): nenhum passo de sprite (matte, corte,
  luz, cópias, aplicar, cozinha, scripts de `build/video-cut`) roda num chat antes deste arquivo ser lido inteiro naquele chat.
- Antes do corte, medir e **dizer ao usuário** quais quadros encostam na borda do vídeo (figura cortada).
- **Escanear e montar o vídeo inteiro** (o usuário, 2026-11-27: "não foi escaneada nem montada como eu pedi", "está tudo pela metade"):
  antes do spec, uma folha de cada vídeo do primeiro ao último quadro (um a cada 5) e a lista escrita de cada trecho com o que ele é.
  Todo trecho bom entra numa animação (nenhum movimento do vídeo de fora, nenhuma animação parando no meio do movimento); só o bugado
  fica de fora, dito ao usuário com o quadro. Ver a REGRA MÁXIMA do `AGENTS.md`.
- **O nome do arquivo é a instrução de onde cada animação começa e termina; se não disser, perguntar** (o usuário, 2026-11-28, Birolho
  Legs: o casting ia até a queda de "BiroCastReactFall": "assim como já diz o arquivo, por que não usa as instruções?"). Ler o nome de
  cada vídeo antes do spec, cortar nas partes que ele nomeia (conferindo cada fronteira quadro a quadro) e, quando o nome não diz uma
  fronteira, perguntar ao usuário onde começa e onde termina. Nunca adivinhar uma fronteira.

## 2. O spec (`content/sprites/<set>/cut.json`)
| Campo | O padrão (Kael) |
|---|---|
| `figureUnits` | a altura do personagem, cabeça à bota: humanos 2.58–2.70 (Kael 2.58, Aldric 2.64, Isolde 2.66, Voss 2.69) |
| `figurePx` | **não usar**: o corte mede a altura de cada clipe (a mediana da cabeça à bota), todos do mesmo tamanho |
| `sizeAtSeams` | **LIGADO PARA TODOS** (o usuário, 2026-12-02: "can we apply that global ?"; Aldric e Garam também: "you can alter the rules for them to be frame zero compliant too"); só `false` num spec/clipe desliga; fora sozinhos: queda (`standUntil` ou pose fall/death) e criatura que flutua (`floorRow`). Vale no próximo corte de cada unidade; nada é recortado por isso. (Isolde V3, 2026-12-02: "make the seams on the same size"; "stable sizes across all animations") a altura lida só nas emendas com a parada (5 primeiros e 5 últimos quadros; a parada, só no começo): a pose de referência fica do mesmo tamanho em toda emenda. Nos andares, a altura dos quadros em pé (percentil 90: as pernas passando), não a mediana (a cabeça desce com as pernas abertas e o andar saía maior que a parada): "her size must remain consistent during the whole animations set". Depois do recorte, medir a altura quadro a quadro de cada clipe (câmera que aproxima = tamanho que muda) antes de cortar |
| `edgeKey` | `true` (a borda lida entre a cor da figura e a da parede: sem franja cinza). Se ele apagar detalhe fino de uma parte apontada pelo usuário, `wallKey` com `localOnly: true` recupera somente a janela medida e mantém o tratamento de borda no restante. A recuperação por contraste fica limitada ao matte original. Para retomar exatamente um matte já aprovado, `preserveMatte: true` usa nessa janela o `unmix` original, como nos andares da Isolde V1, sem a erosão do `edgeKey`; não inventa pixels nem redesenha a peça. Alfa e cor são combinados espacialmente em alfa premultiplicado, sem mistura entre quadros. Conferir fonte / matte / recorte e preservar a versão anterior. |
| luz que oscila só numa área (`flatRegions`) | Somente nas áreas apontadas pelo usuário (Isolde Up and Down, 2026-12-03: saia vista por trás e cabelo visto de frente). Lista de regiões em pixels do vídeo, com `region`, `feather`, `selector` (`all`, `hair` ou `red`) e `exclude` para proteger rosto, pele ou arma. Iguala a luminância robusta da área à mediana do clipe, sem mudar matiz, textura, alfa, movimento ou tempo. A máscara termina suavemente dentro da região; fora dela e nas exclusões, nenhum pixel é corrigido. Depois da equalização geral e antes da amostragem das qualidades. Medir e mostrar antes/depois; versões anteriores preservadas. Não ligar em outras unidades por conta própria. |
| `bodyAt` | em **toda** pose em pé: a posição da cabeça na parada (lida da parada, como o −0.1902 do Kael); a parada também. Sem isso ele pula de lado ao trocar de pose |
| (trava) | o `video_sprite.py` recusa `loopMin`/`loopMax` em qualquer clipe a cortar (2026-11-25): o spec com laço curto nem corta |
| parada (`base`) | o trecho bom inteiro da parada em `pingpong` (ida e volta: sem emenda), ou em `loop` com o **maior laço possível** (abaixo) em `first`/`last` |
| andar (`walk`, `walkLeft`, `walkUp`, `walkDown`) | `kind: walk`, `mode: loop`, o **maior laço possível** daquela tomada em `first`/`last` (NÃO o vídeo inteiro: o maior trecho de quadros bons que emenda sem pulo, medido com `tools/scripts/sprites/maior_loop.py`; sem `loopMin`/`loopMax`); esquerda e direita / cima e baixo do mesmo vídeo combinado |
| figura de vidro / que brilha (`solidBody`) | o corpo translúcido sai sólido, com a cor do próprio vídeo, e as bolhas, orbes e faíscas que o matte deixa fracas ficam pela luz delas (o usuário, 2026-11-26, o Familiar Radiante: "se eu ver mais uma bolha sumir, mais uma transparência", "tudo faded"): `"solidBody": {"lo": 0.04, "hi": 0.30, "brightLow": 14, "brightHigh": 50, "blob": 31, "near": 250}` no spec; no lugar do `edgeKey` |
| partes finas apagadas (`solidParts`) | flechas na aljava, corda e ponta do arco que o matte deixa meio transparentes, só dentro de caixas no vídeo (o usuário, 2026-11-29, o idle da Neera: "carinho especial nessas areas para ficarem mais nitidas"): `"solidParts": {"regions": [[x0, y0, x1, y1], ...], "lo": 0.2, "hi": 0.6}` no clipe, nos quatro specs; a cor continua a que o corte já tirou da parede, o resto da figura como está |
| ataques e especiais | `impactFrame` no quadro do golpe; efeito de luz que o matte apaga (arma dentro do brilho): `wallKey` na região do efeito, só nos quadros dele |
| defesa quando o inimigo erra (`onMiss`) | Somente nas unidades pedidas: a entrada do conjunto em `sprite-overrides.json` leva `"onMiss": ["block"]` (ou o nome da pose de defesa existente). O apply grava `"onMiss": true` nessa pose do roster. O jogo toca a reação inteira no erro simples contra a unidade viva e espera sua duração, sem alterar o react dos acertos. O padrão é desligado; uma pose sem quadros não toca. Salazar, Vespera e Garam Werewolf foram pedidos em 2026-12-03; cada um é aplicado e conferido separadamente. |
| efeito que atravessa o corpo (`wallKey` 10/40) | o rastro / brilho que passa por cima do corpo (as garras dos lobos do Garam): o matte apaga o rastro **e o pedaço do corpo que ele cruza**. O usuário, 2026-12-01, escolheu na foto (`build/video-cut/test-wolfa-claw/zoom3.png`, **a de cima, test1**): "this is the best version, lets go with this one"; "use the same tek on the other wolf moves"; e quando eu pus a de baixo: "this is not what we agreed on". No clipe: `"wallKey": {"region": [x0, y0, x1, y1], "low": 10, "high": 40, "feather": 56, "frames": [a, b]}` — o rastro sólido e o corpo que ele cruza inteiro. A região e os quadros do efeito são medidos (`build/video-cut/fxkey.py fx_key`), nunca chutados. Vale para todo golpe / conjuração de toda unidade em que o efeito cruza o corpo; parado, dano, queda e emotes sem luz ficam como estão. O `lightKey` + `bodyFill` (a de baixo) **não** foi o escolhido |
| efeito feito de LUZ (raios, pilar, faíscas, brilho, anel) | `lightKey: {"frames": [primeiro, último]}` nos quadros da luz (o usuário, 2026-11-30, VesperaHolyStrike: "precisa desenvolver um método correto e já botar no pipeline"): a luz é separada da parede como luz se mistura de verdade (tela: vídeo = 1 − (1 − parede)(1 − luz)), branca onde o vídeo estoura, dourada onde o vídeo é dourado, e desenhada como luz própria no chão do jogo; o corpo (o matte) por cima. Funciona na parede clara, onde o `wallKey` deixa a luz cinza e apagada. `knee` (0,08: abaixo disso é o grão do vídeo) e `gain` (1 = como filmado). O clipe vai até o fim da luz, nunca cortado antes das faíscas acabarem |
| conjuração que chega na borda (`edgeSoften`) | **só no clipe em que o usuário pedir, nunca automático, e só depois que ele VIU as fotos antes / depois** (`"edgeSoften": true` naquele clipe só depois do sim dele; o usuário, 2026-11-28: "que porra de suavizar, eu pedi em específico", "não é para sair com a borda suave, eu quero ver tudo antes"; pedidos: a névoa da Planta Carnívora e o casting release do Familiar Base — mostrar as fotos quando forem cortados; a Bruxa já aprovada e no jogo): quando a fumaça / o efeito é cortado reto pela borda do vídeo (ou pela borda do recorte nos lados), o `video_sprite.py` faz o efeito sumir aos poucos **só colado na borda do vídeo**: em cada quadro, só nos pixels a até ~4% da altura do vídeo (~29 px em 720p, ~43 px em 1080p) dos pontos onde o efeito encosta na borda; do resto da imagem nada muda (a primeira versão pegava uma faixa larga e apagou o corpo do Omnieye: "estava literalmente pegando 100% de área"). **Só nas bordas por onde o efeito escapa e mais nada; NUNCA nada sólido, só efeito** (o usuário, 2026-11-28: "bordas que escapam e mais nada", "NUNCA SÓLIDO, SÓ EFEITOS": um pixel sólido no recorte nunca é tocado). **Suavizar vale só para efeito especial (fumaça, fogo, luz, respingo), NUNCA para o corpo** (o usuário, 2026-11-28: "porque eu suavizaria a cabeça do monstro?", "o conceito de suavizar só vale para efeitos especiais"): em cada quadro a criatura (a maior peça sólida do recorte: cabeça, garras, asas, crista, o cajado na mão) e o corpo do primeiro e do último quadro ficam inteiros. Nunca uma fumaça quadrada (o usuário, 2026-11-28, a névoa da Planta: "suavizar as bordas ao invés de ter uma fumaça quadrada ... em todas as cenas de casting que chegam na borda ... para nunca sair do padrão"). `"edgeSoften": false` no clipe (e nas cópias 64 / 36 / Cinemática) só quando o usuário pedir (o Omnieye, 2026-11-28: "não faz isso no Omnieye" — a ferramenta apagou metade dos pixels do corpo dele junto com o efeito: "ele não é translúcido, sua ferramenta apagou metade dos pixels dele junto do efeito"); o agente confere a foto grande antes / depois e mostra ao usuário, que decide; `true` liga em outro clipe que não seja conjuração. Ferramentas: `build/video-cut/edge-soften-scan.py` (lista as conjurações cortadas pela borda) e `edge-soften-test-all.py` (prova em cópias fora do jogo, com as fotos antes / depois) |
| queda | `standUntil` no último quadro em pé; o último quadro fica |
| `version` | versão nova a cada refação (`r01`, `v1121`...); Média `media64-`, Leve `media36-`, Cinemática `cine-` com a mesma |

### Laços seamless: o procedimento do usuário (2026-11-29; substitui `seamless-loops.py` e `max_closed_loop.py`)
O usuário colou "COMO CRIAR LOOPS SEAMLESS A PARTIR DE VÍDEO — procedimento completo" e, no mesmo dia: "não quero mais nenhum comando
global é sempre um por um cada caso é unico, mas voce precisa aprender a fazer essa bagaça de uma vez por todas"; "cada vez que eu
encontrar um movimento estranho irei relatar e ai então você ajusta a unidade por completo"; "aldric é o unico que funciona dont mess
with aldric or Garam". **Uma unidade por vez, a que ele apontar, inteira; nunca o Aldric nem o Garam.**

Por que um laço quebra: o último quadro igual ao primeiro (trava), a emenda em outra fase do passo (troca de pé), comparar só a
silhueta, um recorte por quadro (tremido), a luz que muda (pisco), o tempo errado.
1. **Extração**: todos os quadros, no fps do vídeo, sem pular nem duplicar (o matte já faz: `src-NNNN.png` / `alpha-NNNN.png`).
2. **O maior laço** (`tools/scripts/sprites/maior_loop.py find <set> [--clip a,b] [--write]`): cinza x alfa (a textura, nunca só a
   silhueta), ~480 px de largura, uma área fixa sem recentralizar; D[i, j] todos contra todos; a emenda j -> i = média de D[i+t, j+t],
   t = -2..2; o limite = o percentil 90 das diferenças entre vizinhos (é só o pulo aceito na emenda: o tamanho do laço não tem limite,
   é sempre o maior); vence o maior j - i; **o laço é i .. j-1, o quadro j não entra**. Duas direções num vídeo: o maior, marcar, repetir
   no resto; viradas ficam fora. Nada de pés, passos ou chão. Mínimo 24 quadros (senão uma emenda de 1 quadro sempre passa).
   **A parada (idle) não é um laço deste procedimento** (o usuário, 2026-11-29, o cavalo de 144 para 39: "como pode existir um idle de
   30 frames"; "idle não é um loop"; "IDLE é uma fucking cena inteira e ponto final"): a parada é a cena inteira, como está; nem o
   `maior_loop.py` nem o `video_sprite.py` (luz, âncora, amostragem) mexem nela. O procedimento é só para os andares.
   **O critério (o usuário, 2026-11-29: "esse chat existe para voce aprender a ter algum criterio"; "isso me parece um loop minimal
   repetido varias vezes, é exatamente o tipo de trabalho lixo que eu não quero"):** quase nenhum vídeo de andar tem um laço LONGO
   dentro do limite; um laço curto repetido é lixo. A régua é o que ele aprova: com o `maior_loop.py`, os andares do **Aldric** voltam
   com 2,00x (lado 31-139, 109 quadros), 1,86x (descer) e 1,32x (subir). Então: (a) primeiro achar o que estraga o andar (o cavalo:
   o laço começava no quadro parado, e o corpo escorregava ~65 px no vídeo com `inPlace` posto, saltando de lado a cada volta); (b) o
   laço é o **andar inteiro do vídeo**, do primeiro quadro já andando ao último antes de parar (sem o arranque do parado, sem a
   parada), com a volta perto do nível do Aldric (~2x); (c) dizer ao usuário os números (quadros, volta em x do limite, a do Aldric).
   **O modelo é o Garam** (o usuário, 2026-11-29: "ele ficou tão bem animado que nem precisa de 3/4"; medido, sem mexer nele): dois
   vídeos combo de 5 s + 5 s no lugar (`Garan LeftandRight.mp4`, `Garan UpDown.mp4`), cada andar a **metade inteira** da sua direção
   (esquerda 0-118, 119 quadros; direita 126-233, 108; costas 45-118, 74; frente 144-220, 77), esquerda e direita filmadas as duas
   (nenhuma espelhada), quase sem deriva no vídeo (até ~30 px, o balanço das pernas), `inPlace`, 24 fps, todo quadro, sem truque de
   luz. As voltas medem 3,38x / 2,07x / 2,06x / 1,63x do limite e ele acha lindo: **o andar inteiro vence a emenda perfeita**; uma
   volta até ~3,4x passa quando o laço é o andar inteiro.
   Um andar que escorrega no vídeo: sem `inPlace`, o corpo seguido **pela textura** (o alfa de um corpo grande e cheio casa com
   qualquer deslocamento: o seguidor antigo corria 40 px por quadro no cavalo).
3. **Luz**: cada quadro levado à média do laço por canal, só nos pixels opacos; só brilho / cor. **Sem a média móvel de 5** que o
   procedimento pede: no cavalo (2026-11-29) ela deixou 6% de brilho a mais na volta (3,3x o maior passo entre vizinhos), o pisco que
   esta etapa existe para tirar; sem ela a volta fica igual.
4. **Recorte e âncora**: um retângulo para todos os quadros (a união), uma âncora por laço; nenhum quadro levantado / baixado / movido
   um a um (só o andar que atravessa o vídeo, sem `inPlace`, continua seguido de lado como antes).
5. **Reprodução**: Alta / Cinemática todos os quadros a 24 fps. 64 / 36: o mesmo laço, **amostrado em círculo com o fim exclusivo**,
   quadro(k) = floor(k * N / N_alvo), nunca `linspace(0, N-1, N_alvo)` (estica o último intervalo: tranco na volta); a duração igual
   em todo modo (fps = N_alvo / (N / 24)). **Laço com N <= 64 (ou 36): fica como está, a 24 fps, nunca esticado, nunca quadro
   duplicado.** O jogo já toca pelo relógio (`MapStage::loopFrame`: tempo acumulado, `% N`, nada por update) e o idle segue o relógio
   do mapa.
6. **Conferir** (`maior_loop.loop_check`, gravado em `loopCheck` no `cut-result` de cada cópia): a emenda <= o p90 dos vizinhos; o
   brilho da emenda <= o p90 do brilho entre vizinhos; o salto de posição (o centro da figura inteira) <= o maior movimento entre
   vizinhos; o último quadro não é cópia do primeiro. Depois ele confere no jogo (Leve). **Se não passar: não remendar** (sem crossfade,
   sem mover nem apagar quadros); escrever qual conferência falhou e em qual laço e dizer ao usuário.

Ligar numa unidade: `"seamlessProcedure": true` nos specs dela (`cut.json`, `cut-64-media.json`, `cut-36-media.json`,
`cut-cine-media.json`), `maior_loop.py find <set> --write`, cortar os laços nas quatro cópias, aplicar; a cozinha espera a próxima da
fila (sem cozinhar uma unidade só). O `video_sprite.py` recusa o procedimento nos conjuntos `aldric*` / `garam*`.

### Luz gravada sobre parede clara: perfil aprovado sem contorno branco (2026-12-04)
O usuário aprovou `build/video-cut/kael-potion-buff-20261204/gold-core-test-r07/dark-25.png`: "essa aqui ficou boa", depois de
rejeitar qualquer contorno branco e pedir "deixa natural". Nesse caso, `lightKey.sourceScreen` opta pelo mesmo recorte aprovado:
`wallSamples` são retângulos de parede livre medidos no vídeo; `bodyFloor` é a primeira linha abaixo dos pés. A parede neutra é
medida em cada quadro, sem usar o brilho dourado como fundo. O corpo usa o `edge_key` existente; a luz é separada por canal com a
cor que o vídeo registrou, incluindo os centros claros junto ao dourado. Não há curva de luz, troca de cor, pintura do efeito,
interpolação de quadros nem redução da duração. O perfil fica desligado em todos os clipes que não o declaram. Esta aprovação não
autoriza alterar o idle ou a luz dos outros clipes. Conferir o quadro aprovado pixel a pixel antes de montar o vídeo completo.
Um conjunto parcial que se conecta ao idle existente pode declarar `sharedZeroIdle: true` no override: só liga as marcas de entrada
e saída do idle já configurado com `fromZero`; não troca sua imagem, índice de conexão, ritmo, escala ou alinhamento.

### O padrão do Familiar Base (o usuário, 2026-11-28: "we may have set a standard now that every animation returned to initial")
Toda animação começa na posição inicial da unidade e volta para ela (sem segurar parada); o idle é um laço que fecha exatamente na
posição inicial. Os prompts dizem só o movimento (sem descrever o desenho, sem rigidez, sem direção nem coisa atirada, o efeito da magia
nas mãos, o dano sem causa). Exemplo: os vídeos de `Attachments/Base` e `build/video-cut/familiar-base-after-matte.py`.

### O sistema do quadro zero (o usuário, 2026-11-29: "lets mark down the frame zero system for future prompting and sprite building")
O quadro 0 do idle é a âncora da unidade: todo vídeo dela começa e termina nele, e o jogo recomeça o idle no quadro 0 depois de cada
movimento (`"idleFromZero": true` no conjunto em `content/sprite-overrides.json`, que o apply passa como `fromZero` à pose idle do
roster; hoje todo MC menos o Kael, e os dois lobos do Garam). Os prompts: `docs/VEO_PROMPTS.md` "THE FRAME ZERO SYSTEM".
- **Antes de cortar**, cada vídeo novo passa pelo `tools/scripts/sprites/frame_zero_check.py <idle> <vídeos>`: o último quadro contra o
  primeiro dele, e o primeiro e o último contra o quadro 0 do idle, em múltiplos do passo normal entre quadros; até ~1,3x passa
  (Garam, 2026-11-29: IdleV2 0,46x; Emote 0,49x / 0,37x; GreatSlash 0,77x / 0,39x; ShieldBashV2 1,26x / 0,35x). Os números vão ao
  usuário antes de qualquer corte. Vídeos de outro enquadramento (outra leva, outra distância): a comparação pelo recorte (a figura
  recortada, na mesma altura, pés no centro).
- **Não é regra para todos** (o usuário, 2026-12-01: "frame zero não funciona em todas unidades, não vou refazer monstros, e não
  funciona para os andares precisa de visão mais ampla"; "vale para os monstros novos não vou refazer antigos"): vale para as unidades
  novas, monstros novos também; os monstros antigos não são refeitos por ele; os andares ficam fora. **Todos os MCs têm quadro zero,
  sem exceção** (o usuário, 2026-12-01: "todos MCs precisam de frame zero sem excessão").
  **O virar para conjurar fica fora, como a queda** (o usuário, 2026-12-02, o SalazarTurnCast: "turn to cast is kinda like fall, not
  meant for frame zero"): ele vai para as costas e não volta ao quadro 0; o vídeo dele não é refeito por não começar ou terminar no
  quadro zero.
- **O corte** de cada vídeo é o maior trecho que funciona, sem bugs nem erros (o usuário, 2026-12-01: "não é inteiro nem pela metade é
  para procurar o maior trecho que funciona em todos"); cada vídeo é único.
- **Um movimento por vídeo**: um vídeo combo de ações não volta ao quadro 0 no meio; os andares em combo (esquerda e direita, costas e
  frente) seguem como estão.
- **Mesma luz**: os vídeos da mesma leva (o mesmo quadro de referência) já saem com a mesma luz e o mesmo enquadramento; o
  `match_set_light.py` continua igual para todos.

### Regras de todas as unidades (o usuário, 2026-11-25: "todas as unidades sigam o mesmo padrão para tudo, at all times")
Valem para herói, monstro, animal e invocação, sem exceção; uma unidade que precise de algo que não está aqui faz a regra entrar
**aqui primeiro**, em termos gerais, e só então é aplicada. Nunca um método só daquela unidade no script dela.
- **Movimento inteiro**: cada clipe é o movimento todo como está no vídeo, do repouso ao repouso (o idle inteiro, o golpe até voltar à
  postura, a conjuração até assentar, o dano até se recompor).
- **SEMPRE O MAIOR LAÇO POSSÍVEL, SÓ E SEMPRE** (o usuário, 2026-12-02, os andares do Kael cortados 2-141 e 9-130 de 143 quadros:
  "why youre not using the entire fucking videos ??", "we always use the MAXIMUM possible loop, only and always"): um vídeo de andar
  ou laço que ele fez como laço entra **inteiro**, do quadro 0 ao último; nunca aparar as pontas para uma emenda medida.
- **O maior laço possível** (REGRA MÁXIMA do `AGENTS.md`; o usuário, 2026-11-27: "não é inteiro é o maior loop possível", "é usar o
  máximo que presta e jogar fora todo o lixo bugado", "deixar o máximo de seamless possível nas transições"): todo laço (andar, parada
  em `loop`, pairar) é o trecho mais longo da tomada com só quadros bons (o bugado ou indesejado fica de fora) que **emenda sem pulo**:
  o último quadro leva ao primeiro como mais um passo. NÃO é o vídeo inteiro: a tomada inteira quase nunca emenda (Vanguarda: a esquerda
  inteira pula 6 passos na volta; o maior laço sem pulo tem 91 de 144 quadros). Medido com `tools/scripts/sprites/maior_loop.py` (o
  procedimento de 2026-11-29, "Laços seamless" acima; o `seamless-loops.py` antigo lia só a silhueta das pernas e punha o quadro da
  emenda dentro do laço) e posto em `first`/`last`; nunca
  `loopMin`/`loopMax`, nunca a tomada inteira sem medir, nunca um laço mais curto que o maior que emenda.
- **Nenhum quadro repetido num laço** (o usuário, 2026-12-01: "lets try to avoid reapting frame when building the loops"): o
  `video_sprite.py` faz sozinho em todo clipe `mode: loop`: (a) o último quadro que é cópia do primeiro (um vídeo feito para fechar, "first
  and last frame matched": a volta muda menos que metade da mediana entre vizinhos) fica de fora, senão aquela imagem aparece duas vezes
  a cada volta (`repeatDropped` no `cut-result`); (b) as cópias 64 / 36 de todo laço são tiradas em círculo, o fim exclusivo, nunca
  incluindo o primeiro e o último juntos. Pingpong, `zeroFrame` e ida-e-volta não mudam (viram nas pontas de propósito).
  Quando o usuário aprovar expressamente o vídeo inteiro em loop na própria prévia (SalazarWalkLeft, 2026-12-03),
  `"keepLoopFrames": true` naquele clipe preserva todos os quadros da tomada, inclusive as pontas, sem descarte automático.
  Não altera a duração nem a amostragem circular das cópias 64/36. O padrão dos outros clipes permanece inalterado.
- **Tamanho igual em toda pose**: uma escala por tomada de câmera (um vídeo sem corte = uma tomada; um vídeo montado tem uma por tomada),
  medida numa parte do corpo que não muda de forma entre as poses (o tronco, o casco, a bola do corpo), nunca a altura de uma pose
  (pernas dobradas, cabeça baixa, membros recolhidos mudam a altura sem mudar o tamanho). Toda pose sai com essa parte do mesmo tamanho
  que na parada.
- **Um chão**: os clipes de uma mesma tomada usam a mesma linha de chão. Quem flutua: o chão é o que se mede onde ele pousa (o corpo na
  mesma altura em toda pose flutuando).
- **Cabeça onde o parado tem, sem recortar** (o usuário, 2026-11-26, o Aldric "off set", "the most glitchy of all MCs"; "só farei mais
  cortes quando forem de fato necessários"): uma arma comprida em pé ao lado da cabeça (lança, cajado) entra na leitura da cabeça do
  `bodyAt` e cada pose fica num lugar. Num conjunto já cortado, a correção é por dado: `tools/scripts/sprites/head_shift.py` lê a
  cabeça de cada pose em pé (a parte larga sob o topo, a arma fina fora) no primeiro e no último quadro contra a do parado, e o
  `"headShift": {clipe: [primeiro, último]}` na entrada do conjunto em `content/sprite-overrides.json` move a figura até lá (entre os
  dois, em linha reta); o apply grava isso como o `bodyShift` da pose. A queda segura o valor do começo; a pose parada de costas segue o
  fim do virar.
- **No centro do hex, sempre** (o usuário, 2026-11-28, o Telesm e a Vanguarda de Brasa entre dois hexes: "make sure he stays
  centered on the HEX never in middle like this", "faz todos"): toda unidade cortada de vídeo fica com **os pés** no meio do hex em toda
  pose ("agora só conta onde estão os pés"; numa unidade de dois hexes, no meio dos dois, onde o jogo põe o cartão), por mais que uma
  espada, um tentáculo ou uma asa alargue o quadro; a queda começa centrada e cai como no vídeo. Os pés: a figura sem as partes finas
  (ponta de espada no chão, cajado, pontas de tentáculo), o meio do que fica no último 0,25 de unidade, do pé mais à esquerda ao mais à
  direita (cascos da frente e de trás, as duas botas, a base da concha). Nunca a cabeça: de perfil a cabeça de um bicho fica na frente.
  É o passo de aplicar que faz (`apply_sprite_overrides.centre_shift` / `body_x`, guardada em `build/sprites/center-cache.json`): vale para todo corte novo sem ninguém pedir. Um conjunto com
  `"center": false` volta ao `headShift` relativo ao parado (não usar sem o usuário pedir).
- **Idle sem recomeçar** (o usuário, 2026-11-26 8:20 PM: "remove the rule that makes the idle sprites reset every time, did not work
  as intented"): o idle segue o relógio do mapa; depois de uma ação ou reação ele NÃO recomeça do quadro 0. Ninguém volta a pôr esse
  recomeço sem o usuário pedir.
  O idle começa no ponto parado inicial: quando esse ponto fica no meio do vídeo (a pose da imagem de referência; Neera, quadro 30), o clipe da parada leva `zeroFrame` com
  esse quadro do vídeo e `mode: loop`: o `video_sprite.py` monta o trecho inteiro de ida e volta como um laço que começa nele
  (zero → último → primeiro → zero), e o laço nunca perde a parte antes do zero.
- **O idle fica espelhado para o lado do último ataque, em toda unidade** (o usuário, 2026-12-02: o idle do Kael trocava de lado a cada
  andar; "it attacks to the enemies proper direction and then it returns to the proper mirror, no flipping around"; "the idle goes
  mirrored to the side he just attacked"; "all must follow the same rules"): o ataque vira para o inimigo e o idle que vem depois fica
  espelhado como aquele ataque; andar nunca vira o idle; antes do primeiro ataque, o lado em que a unidade começou. É do jogo (`MapStage`
  `unitIdleFacing_`), nenhum ajuste por unidade.
- **Passada medida**: o número de passadas de cada laço de andar sai de `tools/scripts/sprites/walk_stride.py` sobre o laço cortado; nunca
  o 1.0 de fábrica. Andar para cima / para baixo (nome do clipe termina em `-up` / `-down`): as pernas se sobrepõem e o contorno delas
  repete a cada passada inteira, não a cada passo; o `walk_stride.py` mede nessas vistas a passada pelo período de cada pé (o ponto mais
  baixo de cada pé), não pelo contorno (Vespera, 2026-11-25: o andar para cima lia 2.0, o certo é 3.5, e o jogo tocava o laço 1,7x
  rápido demais: "ela está super rápida"). Nunca um número de andar de frente ou de costas lido pelo contorno.
- **Abrir / fechar**: uma unidade com pose de abrir (`unfold`) e de fechar (`fold`) faz as duas sempre, ao sair andando e ao parar, e em
  volta de toda habilidade que use os membros abertos; nunca às vezes. Sem vídeo próprio de fechar, o fechar é o abrir tocado de trás
  para frente (`sprite-overrides.json` "reversed": a pose que é outra da mesma unidade ao contrário, a mesma arte); um vídeo próprio
  sempre vence. Uma habilidade que termina com os membros abertos leva `"then": "fold"` (`sprite-overrides.json` "then"; o motor toca a
  pose seguinte inteira antes do idle e o turno espera por ela).
- **Chefe / unidade especial**: nada rápido nem cortado; nenhum clipe comprimido ou encurtado (o usuário, 2026-11-25, o Birolho).

### As seis direções do andar (o usuário, 2026-11-27, seis fotos da Neera, um hex escolhido em cada: "esse tem que ser o padrão para todos")
Uma tabela só, para toda unidade. A vista sai do passo que a unidade está dando, visto da frente da câmera do jogador como ela está
na tela ("o que importa é a MINHA CAMERA DE ONDE EU ESTOU OLHANDO"); a mesma direção dá sempre a mesma vista ("não é para ser random").
Com as fileiras do tabuleiro niveladas na tela:

| Para onde anda (na tela) | Pose | Espelho |
|---|---|---|
| direita | `walk` | não |
| esquerda | `walkLeft` | não |
| baixo-esquerda | `walkDownLeft` (o andar 3/4 ou diagonal); quem não tem, `walkLeft` ("quem não tiver diagonal fica ótimo só andando left"; o 3/4 é um extra, nunca obrigatório: "3/4 é um plus not a must, not even aldric and Garam will need it since their side walks cover the ilusion", 2026-11-29) | não |
| baixo-direita | `walkDown` (de frente) | não |
| cima-direita | `walkUp` (de costas), como filmado | não |
| cima-esquerda | `walkUp` (de costas) | **sempre espelhado** ("eu quero que esse lado seja sempre espelhado") |

- O espelho é feito pelo jogo na hora de desenhar, em volta dos pés; nenhum clipe é recortado espelhado para isto e nenhum vídeo de
  "costas para a esquerda" é pedido.
- O vídeo de costas é filmado reto por trás e o de frente reto pela frente; o de lado em perfil; o diagonal em 3/4 vindo para a câmera.
- No motor: `MapStage::syncUnitFacing` (até 45 graus de reto para o fundo = costas, espelhado quando pende para a esquerda; até 45 de
  reto para a frente = frente, ou pendendo para a esquerda o diagonal / o esquerdo; o resto, o andar do lado). Ninguém recalcula esta
  regra por outro caminho: muda-se só a linha da tabela que o usuário apontar.

## 3. A luz (`match_set_light.py`, como o Kael em 2026-11-21)
**As cores são EXATAMENTE as mesmas em todos os sprites de uma mesma unidade** (todo clipe, toda versão; o usuário, 2026-11-28: "AINDA
NÃO ENTENDEU QUE AS CORES DEVEM SER EXATAMENTE AS MESMAS EM TODOS OS SPRITES DE UMA MESMA UNIDADE ?"). Depois de todo corte, comparar a
cor de cada clipe nos quadros do jogo com a da parada (`build/video-cut/color_check_game.py <set>`) e consertar antes de dizer pronto.
- Todos os vídeos do conjunto igualados a **uma** referência (os quadros em pé de um vídeo de estúdio), nos quadros em pé de cada vídeo
  (`light.videos`), e por cima **uma** correção do conjunto (`light.grade`).
- A correção é ajustada até o conjunto medir como os outros heróis (linear): **rosto 0.23–0.25** (Isolde 0.237, Aldric 0.250), **corpo
  (mediana) ~0.014** (Aldric 0.0137), r/b perto de 1.3–1.5.
- Conferir com `match_set_light.py <cut.json> --preview out.png`: um quadro de cada clipe com o número do rosto; nenhum clipe a mais de 5% da parada.
- **Os quadros da luz (`light.videos` e a referência) nunca têm efeito colorido** (brilho de espada, fogo, faísca, magia): o corte
  igualaria a cor do vídeo inteiro àquele brilho. A Vanguarda, 2026-11-28 (o usuário: "what the fuck is this color no videos have this
  color"): o vídeo de dano e queda medido em 0-100, cheio do brilho vermelho da espada, tirou o vermelho dele e o dano e a queda saíram
  verde-azulados. Escolher só quadros em pé sem efeito e conferir com `build/video-cut/light_check.py <set>`: o vermelho menos azul de
  cada faixa perto do da parada (a Vanguarda: 2 a 5); uma faixa bem acima disso tem brilho dentro.

- **Luz que muda dentro de um laço (`flatLight`)**: quando a luz de um clipe sobe e desce ao longo do laço e a emenda pisca (o usuário,
  2026-11-28, o andar para cima do Voss: "a diferença de luz aparece como um 'pisco' a cada repetição"), `"flatLight": true` no clipe
  dos specs Alta, 64 e 36: o `video_sprite.py` leva cada quadro à média do laço inteiro, por canal (luz linear), medida só nos pixels
  opacos; pose, lugar, tamanho, alfa e número de quadros não mudam, e as cópias recebem a mesma correção. Conferir: a emenda (último ->
  primeiro) menor ou igual ao maior passo entre dois vizinhos. Se ainda piscar: `"flatLight": {"smooth": 5}` (média móvel circular de 5
  quadros do multiplicador). Só no clipe que ele apontar.

- **Brilho depois da redução (`postReduceLight`)** (o usuário, 2026-12-03, Salazar: autorizou a correção depois da redução e pediu
  "sim, faz dos dois andares"): somente nos clipes explicitamente pedidos. `"postReduceLight": true` mantém a Alta intacta e iguala
  a luminância das imagens reduzidas já terminadas, em luz linear, por um multiplicador escalar por quadro. Não altera matiz, alfa,
  recorte, posição, escala, número de quadros ou duração. A medição usa os mesmos pixels opacos de saída da ETAPA 6 e considera o
  arredondamento real para 8 bits. Nada de crossfade, interpolação ou mistura entre quadros. O padrão continua desligado.
  Para corrigir cópias já cortadas sem repetir o matte: `video_sprite.py <cut-da-cópia.json> --relight-existing <VERSÃO-NOVA>`.
  A pasta nova precisa estar vazia; os PNGs anteriores permanecem. Conferir a emenda novamente e comparar alfa, geometria e tempo
  contra a versão de origem antes de aplicar. A primeira aplicação autorizada é somente `walk` e `walkLeft` do Salazar.

- **Luz que muda só no cabelo (`flatHair`)** (o usuário, 2026-12-02, os andares da Isolde: "make sure you fix light changes on her
  hair"; medido: o brilho do cabelo variava 8-17% ao longo do andar e a roupa 2-4%): `"flatHair": true` no clipe (nos specs Alta, 64, 36):
  o `video_sprite.py` leva só o cabelo (os pixels ruivos da figura) de cada quadro ao brilho médio dele no clipe, por canal, em luz
  linear, com a máscara suavizada 2 px; o resto do quadro não muda. No IsoldeLeftAgain: a variação nos mesmos pixels caiu de 22,2 para 7,0
  níveis, o maior salto entre vizinhos de 6,6 para 2,6.

- **Cor do cabelo de outra leva (`hairMatch`)** (o usuário, 2026-12-02, os andares novos da Isolde: "o cabelo está muito diferente";
  "Yes, add it" depois da foto): `"hairMatch": {"reference": "<pasta do matte do idle>", "frames": "a:b"}` no clipe: só os pixels do
  cabelo (ruivos) mapeados, canal a canal em luz linear, quantil a quantil, nos do cabelo do idle; máscara suavizada 2 px; o resto do
  quadro não muda. A igualação da figura inteira (`match_light.py`) foi testada e não serve para isso: o cabelo ficava igual e um rosto
  avermelhava. Medido no IsoldeLeftAgain: cabelo 96/67/59 -> 111/77/65, o do idle 125/92/79.

## 4. O corte e o jogo
- **Revisão parcial de poses:** as entradas de cópia (`mediumOf`, `lightOf`, `cinemaOf`) podem levar `"preserveOtherSets": true` para manter as qualidades das poses que continuam em outro conjunto. Desligado por padrão; usar somente na revisão parcial pedida. A posição normalizada já aprovada é preservada.
- Sempre Alta (o tamanho do vídeo) + Média 64 + Leve 36 (~610 px) + Cinemática (feita pelo `video_sprite.py`).
- **Média e Leve = o desenho completo em menos quadros (o usuário, 2026-11-26):** os 64 / 36 quadros são tirados espaçados do laço
  inteiro, do primeiro ao último quadro do vídeo, nunca um pedaço dele.
- **O padrão da Alta, para TODOS os personagens (o da Isolde; o usuário, 2026-11-25: "todos os personagens devem seguir esse padrão"):
  vídeos em 1080p, todo quadro no tamanho do próprio vídeo, sem reduzir.** Um vídeo de 720p fica abaixo do padrão: entra só para testar,
  e o usuário manda a versão aumentada para 1080p do mesmo vídeo (mesmo movimento), que substitui o clipe. O agente nunca aumenta um 720p.
  Quando um clipe estiver abaixo de 1080p, dizer isso ao usuário logo, sem ele perguntar.
- Entradas em `content/sprite-overrides.json`, aplicar só os conjuntos mudados, cozinhar.
- O tamanho que o jogo usa (`build/scenes/roster.json`) tem que ser o do corte (`cut-result.json`): conferir depois de aplicar.
- **Todo corte vem com som (o usuário, 2026-11-28: "isso já deveria ser o padrão", "make sure all these new cuts come with sounds"):**
  cada pose que o jogo toca com som (ataque, ataque 2, magia, andar, dano, queda) tem o som cortado dos mesmos quadros do vídeo de onde
  a pose saiu; o andar, do próprio laço. O passo de aplicar (`build/video-cut/kael-v3c/after-matte.py` apply, também na cozinha única)
  roda `tools/scripts/sprites/video_sounds.py --fill <unidades>` sozinho. Só preenche o que falta: um som que já existe (escolha dele,
  como o arco da Neera, a lâmina do Kael, os da Selene) nunca é trocado. Quando o laço muda, o som do andar é cortado de novo
  (`--fill <unidade> --redo walk`). Clipe sem vídeo (folha) ou com som ruim: reaproveitar um som que combine de outra unidade (como a
  espada do Embered Vanguard; o usuário tem vídeos fracassados com som bom de tudo: pedir quando faltar).

## 5. Conferir antes de dizer pronto (quem confere é o agente)
- Para cada clipe, os quadros com arma, mão, cabelo, efeito: vídeo | matte | sprite, grandes, sobre verde forte.
- Os rostos de todos os clipes lado a lado (a mesma luz).
- O personagem ao lado dos outros heróis, no tamanho do jogo, na mesma linha de chão (`build/video-cut/lineup_roster.py`).
- A janela de progresso aberta durante toda a fila (`progresso-refazer`).

## 5b. Versões de um clipe (`clip_versions.py`)
O usuário, 2026-11-30, os andares do Voss: "make sure you dont overwrite and allow me to go back between versions". Cada versão nova de um
clipe corta em pastas próprias (`version` nova no clipe dos specs: r02, r03...; nunca a mesma de uma pasta que já tem quadros), e a versão
é guardada com `python -I tools/scripts/sprites/clip_versions.py save <pasta do conjunto> <clipe> <nome>` (a receita nos specs e o que o jogo
lê dos resultados). `list` mostra as versões e a que está no jogo; `use ... <nome> --apply <herói>` põe outra de volta sem cortar (a cozinha
fica para a cozinha única). As versões ficam em `content/sprites/<set>/versions.json`; nenhuma pasta delas é apagada sem o sim dele.

## 6. O commit
- Só os arquivos do conjunto, por um índice particular do git (`GIT_INDEX_FILE`): outras sessões usam o mesmo índice.
- Depois que o novo está no jogo e conferido: apagar os quadros, mattes e cópias `*-before-*` antigos daquele conjunto.
