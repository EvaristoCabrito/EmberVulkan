# O padrão de um conjunto de sprites (abrir antes de qualquer sprite)

**Antes de tudo (AGENTS.md):** nunca parar, pausar, desfazer, tirar da fila ou encurtar o trabalho em andamento por causa de uma mensagem
do usuário. Ele escreve na hora para não esquecer; a mensagem entra na fila e o trabalho segue. Só para quando ele clica em Parar.

O usuário, 2026-11-25: o andar, as animações e o recorte do **Kael** (`content/sprites/kael-v3/cut.json`) são a qualidade que ele aprova;
todo conjunto novo ou refeito segue este arquivo, campo por campo. As ferramentas são as do pipeline do `AGENTS.md` (matte com
`video_matte.py`, corte com `video_sprite.py`); aqui está **como** usá-las. Na dúvida, abrir o `cut.json` do Kael e fazer igual.

## 1. Os vídeos e o matte
- Um matte por vídeo inteiro, `--crop` no lugar onde a figura fica (a caixa dela + margem), 12 núcleos, CPU, um por vez.
- Antes do corte, medir e **dizer ao usuário** quais quadros encostam na borda do vídeo (figura cortada).

## 2. O spec (`content/sprites/<set>/cut.json`)
| Campo | O padrão (Kael) |
|---|---|
| `figureUnits` | a altura do personagem, cabeça à bota: humanos 2.58–2.70 (Kael 2.58, Aldric 2.64, Isolde 2.66, Voss 2.69) |
| `figurePx` | **não usar**: o corte mede a altura de cada clipe (a mediana da cabeça à bota), todos do mesmo tamanho |
| `edgeKey` | `true` (a borda lida entre a cor da figura e a da parede: sem franja cinza) |
| `bodyAt` | em **toda** pose em pé: a posição da cabeça na parada (lida da parada, como o −0.1902 do Kael); a parada também. Sem isso ele pula de lado ao trocar de pose |
| (trava) | o `video_sprite.py` recusa `loopMin`/`loopMax` em qualquer clipe a cortar (2026-11-25): o spec com laço curto nem corta |
| parada (`base`) | o trecho bom inteiro da parada em `pingpong` (ida e volta: sem emenda), ou em `loop` com o **maior laço possível** (abaixo) em `first`/`last` |
| andar (`walk`, `walkLeft`, `walkUp`, `walkDown`) | `kind: walk`, `mode: loop`, o **maior laço possível** daquela tomada em `first`/`last` (NÃO o vídeo inteiro: o maior trecho de quadros bons que emenda sem pulo, medido com `build/video-cut/seamless-loops.py`; sem `loopMin`/`loopMax`); esquerda e direita / cima e baixo do mesmo vídeo combinado |
| figura de vidro / que brilha (`solidBody`) | o corpo translúcido sai sólido, com a cor do próprio vídeo, e as bolhas, orbes e faíscas que o matte deixa fracas ficam pela luz delas (o usuário, 2026-11-26, o Familiar Radiante: "se eu ver mais uma bolha sumir, mais uma transparência", "tudo faded"): `"solidBody": {"lo": 0.04, "hi": 0.30, "brightLow": 14, "brightHigh": 50, "blob": 31, "near": 250}` no spec; no lugar do `edgeKey` |
| ataques e especiais | `impactFrame` no quadro do golpe; efeito de luz que o matte apaga (arma dentro do brilho): `wallKey` na região do efeito, só nos quadros dele |
| queda | `standUntil` no último quadro em pé; o último quadro fica |
| `version` | versão nova a cada refação (`r01`, `v1121`...); Média `media64-`, Leve `media36-`, Cinemática `cine-` com a mesma |

### Regras de todas as unidades (o usuário, 2026-11-25: "todas as unidades sigam o mesmo padrão para tudo, at all times")
Valem para herói, monstro, animal e invocação, sem exceção; uma unidade que precise de algo que não está aqui faz a regra entrar
**aqui primeiro**, em termos gerais, e só então é aplicada. Nunca um método só daquela unidade no script dela.
- **Movimento inteiro**: cada clipe é o movimento todo como está no vídeo, do repouso ao repouso (o idle inteiro, o golpe até voltar à
  postura, a conjuração até assentar, o dano até se recompor).
- **O maior laço possível** (REGRA MÁXIMA do `AGENTS.md`; o usuário, 2026-11-27: "não é inteiro é o maior loop possível", "é usar o
  máximo que presta e jogar fora todo o lixo bugado", "deixar o máximo de seamless possível nas transições"): todo laço (andar, parada
  em `loop`, pairar) é o trecho mais longo da tomada com só quadros bons (o bugado ou indesejado fica de fora) que **emenda sem pulo**:
  o último quadro leva ao primeiro como mais um passo. NÃO é o vídeo inteiro: a tomada inteira quase nunca emenda (Vanguarda: a esquerda
  inteira pula 6 passos na volta; o maior laço sem pulo tem 91 de 144 quadros). Medido com `build/video-cut/seamless-loops.py` (a emenda
  de no máximo 1,5 passo, 24 quadros ou mais, o mais longo; entre iguais, a emenda mais limpa) e posto em `first`/`last`; nunca
  `loopMin`/`loopMax`, nunca a tomada inteira sem medir, nunca um laço mais curto que o maior que emenda.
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
- **Idle sem recomeçar** (o usuário, 2026-11-26 8:20 PM: "remove the rule that makes the idle sprites reset every time, did not work
  as intented"): o idle segue o relógio do mapa; depois de uma ação ou reação ele NÃO recomeça do quadro 0. Ninguém volta a pôr esse
  recomeço sem o usuário pedir.
  O idle começa no ponto parado inicial: quando esse ponto fica no meio do vídeo (a pose da imagem de referência; Neera, quadro 30), o clipe da parada leva `zeroFrame` com
  esse quadro do vídeo e `mode: loop`: o `video_sprite.py` monta o trecho inteiro de ida e volta como um laço que começa nele
  (zero → último → primeiro → zero), e o laço nunca perde a parte antes do zero.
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

## 3. A luz (`match_set_light.py`, como o Kael em 2026-11-21)
- Todos os vídeos do conjunto igualados a **uma** referência (os quadros em pé de um vídeo de estúdio), nos quadros em pé de cada vídeo
  (`light.videos`), e por cima **uma** correção do conjunto (`light.grade`).
- A correção é ajustada até o conjunto medir como os outros heróis (linear): **rosto 0.23–0.25** (Isolde 0.237, Aldric 0.250), **corpo
  (mediana) ~0.014** (Aldric 0.0137), r/b perto de 1.3–1.5.
- Conferir com `match_set_light.py <cut.json> --preview out.png`: um quadro de cada clipe com o número do rosto; nenhum clipe a mais de 5% da parada.

## 4. O corte e o jogo
- Sempre Alta (o tamanho do vídeo) + Média 64 + Leve 36 (~610 px) + Cinemática (feita pelo `video_sprite.py`).
- **Média e Leve = o desenho completo em menos quadros (o usuário, 2026-11-26):** os 64 / 36 quadros são tirados espaçados do laço
  inteiro, do primeiro ao último quadro do vídeo, nunca um pedaço dele.
- **O padrão da Alta, para TODOS os personagens (o da Isolde; o usuário, 2026-11-25: "todos os personagens devem seguir esse padrão"):
  vídeos em 1080p, todo quadro no tamanho do próprio vídeo, sem reduzir.** Um vídeo de 720p fica abaixo do padrão: entra só para testar,
  e o usuário manda a versão aumentada para 1080p do mesmo vídeo (mesmo movimento), que substitui o clipe. O agente nunca aumenta um 720p.
  Quando um clipe estiver abaixo de 1080p, dizer isso ao usuário logo, sem ele perguntar.
- Entradas em `content/sprite-overrides.json`, aplicar só os conjuntos mudados, cozinhar.
- O tamanho que o jogo usa (`build/scenes/roster.json`) tem que ser o do corte (`cut-result.json`): conferir depois de aplicar.

## 5. Conferir antes de dizer pronto (quem confere é o agente)
- Para cada clipe, os quadros com arma, mão, cabelo, efeito: vídeo | matte | sprite, grandes, sobre verde forte.
- Os rostos de todos os clipes lado a lado (a mesma luz).
- O personagem ao lado dos outros heróis, no tamanho do jogo, na mesma linha de chão (`build/video-cut/lineup_roster.py`).
- A janela de progresso aberta durante toda a fila (`progresso-refazer`).

## 6. O commit
- Só os arquivos do conjunto, por um índice particular do git (`GIT_INDEX_FILE`): outras sessões usam o mesmo índice.
- Depois que o novo está no jogo e conferido: apagar os quadros, mattes e cópias `*-before-*` antigos daquele conjunto.
