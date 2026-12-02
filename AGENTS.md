# EmberEngineB project safeguards

## REGRA PERMANENTE: fazer somente o que foi pedido
- Não inventar tarefas, requisitos, detalhes, mudanças ou escopo que o usuário não pediu.
- Alterar somente os arquivos, dados e etapas autorizados pelo pedido. Se uma melhoria ou passo extra parecer útil, sugerir ao usuário e aguardar instrução antes de fazer.
- Se faltar informação indispensável, continuar o trabalho independente e perguntar de forma curta; não preencher lacunas com suposições.
- Aplicar esta regra em todos os chats e projetos do usuário.

## O SOL ESTÁ TRAVADO (todo agente, todo chat)
O usuário, 2026-12-01: "make sure there is a lock to never change it again"; "it was the same sun for over a month"; "that session
changed the code poisoned the game". Em 2026-11-30 um agente trocou o sol padrão sem ordem e ele perdeu a noite para ter o sol de volta.
- O sol do jogo é o **Sol 002** (o dos raios, aprovado por ele em 2026-11-10, chat "Weather effects and lighting"):
  `shaders/atmosphere.hlsli` de "// Sol 002 (" até "// The night sky held", e o padrão "Sol" = 3 em `apps/sandbox/MapStage.h`
  (`sunDisc`, `sunSize_`, `sunDegrees`, `lighting.sunLook`) e `apps/sandbox/main.cpp` (`sunDisc`).
- **Nenhum agente muda essas linhas, o padrão, nem cria outro sol**, por nenhum motivo (desempenho, limpeza, "melhorar"), sem ele
  pedir com as palavras dele no chat. Reclamação do sol = conferir primeiro se essas linhas estão como no git.
- **Trava na build:** `tools/scripts/sky/check_sun_lock.py` roda em toda build do jogo (alvo `SunLock` em
  `apps/sandbox/CMakeLists.txt`) e para a build se o sol mudou. Ninguém tira a trava, edita o script nem regrava
  `tools/scripts/sky/sun-lock.json`, a não ser depois de uma mudança do sol que ele mesmo mandou (`--record`, e avisar).

## REGRA MÁXIMA: o maior laço possível em tudo, o movimento inteiro em toda animação
Acima de todas as outras. O usuário, 2026-11-25: "vai usar o caralho inteiro do video em todas as animações sem exceção, salvar como
regra máxima"; "você fazia o menor loop possível, agora vai fazer o maior loop possível para tudo". E, 2026-11-27, corrigindo quem
leu "inteiro" como "o vídeo inteiro no laço": **"não é inteiro é o maior loop possível"**; "é usar o máximo que presta e jogar fora
todo o lixo bugado"; "deixar o máximo de seamless possível nas transições". Vale para todo agente e toda unidade (herói, monstro,
animal, invocação), em Alta, 64, 36 e Cinemática.

- **Animação (golpe, magia, dano, queda, emote, abrir/fechar):** o movimento inteiro como está no vídeo, do repouso ao repouso, cada
  quadro bom. Nunca um pedaço do movimento (num vídeo com duas animações, cada uma o trecho inteiro dela).
- **Laço (andar, parada, pairar, qualquer pose em `loop`): o MAIOR LAÇO POSSÍVEL, que NÃO é o vídeo inteiro.** É o trecho mais longo da
  tomada que (1) só tem quadros bons: o que está bugado ou indesejado fica de fora (a parada da Neera usa 0-150 de 190: em 151-189 a
  flecha está na corda); e (2) emenda sem pulo: o último quadro leva ao primeiro como mais um passo. A tomada inteira só entra quando
  ela mesma emenda sem pulo (medido); quase nunca emenda (Vanguarda, 2026-11-27: a esquerda inteira dá um pulo de 6 passos na volta,
  o maior laço sem pulo tem 91 de 144 quadros).
- **Como achar o maior laço:** medido, nunca a olho e nunca "a tomada toda sem medir": o procedimento do usuário de 2026-11-29
  (`docs/SPRITE_STANDARD.md`, "Laços seamless"; `tools/scripts/sprites/maior_loop.py`): a imagem inteira com textura, emenda j -> i
  pela média de 5 quadros, dentro do p90 dos vizinhos, o maior j - i, **o quadro j fora do laço**; luz suavizada, uma âncora, 64 / 36
  amostrados em círculo e nunca esticados, a conferência da ETAPA 6. **Uma unidade por vez, a que ele apontar, inteira** ("não quero
  mais nenhum comando global é sempre um por um cada caso é unico"); **nunca o Aldric nem o Garam** ("aldric é o unico que funciona"). O resultado vai em `first`/`last` do clipe. A parada pode ir em `pingpong` com o trecho bom
  inteiro (ida e volta não tem emenda).
- **Todo vídeo é escaneado do primeiro ao último quadro e montado inteiro (o usuário, 2026-11-27, Birolhos: "eu fiz uma obra de arte
  perfeita e não foi escaneada nem montada como eu pedi"; "está tudo pela metade"; "por que ainda não usa os vídeos inteiros?"; "por que
  eu preciso pedir e ainda não está explícito em TUDO?").** Antes de qualquer spec: uma folha de cada vídeo inteiro (um quadro a cada
  5, do primeiro ao último) e, por escrito, cada trecho do vídeo com o que ele é (parada, golpe, volta à parada, andar de frente / de
  costas / de lado, abrir, fechar, dano, queda, magia...). **Todo trecho bom vira uma animação ou parte de uma**: nenhum movimento do
  vídeo fica de fora, nenhuma animação termina no meio do movimento (ex.: a parada não pode ir até a cabeça começar a virar para a
  mordida; a mordida vai do primeiro movimento até voltar à parada). Só fica de fora o que está bugado, e isso é dito ao usuário com o
  quadro. O relatório lista, por vídeo, o trecho de cada animação e o que ficou de fora com o motivo.
- **As transições entre poses** o mais sem pulo possível: a cabeça no lugar da parada (`bodyAt`), a mesma escala e o mesmo chão.
- Proibido: `loopMin`/`loopMax` em qualquer spec; laço mais curto que o maior que emenda; pôr a tomada inteira como laço sem medir a
  emenda; sugerir laço menor.
- Laço curto encontrado no jogo: medir o maior laço, recortar com ele e avisar o usuário.
- **Trava na ferramenta (2026-11-25, o usuário: "salve esse padrão, nunca mais regredir"):** `tools/scripts/sprites/video_sprite.py`
  recusa qualquer spec que ainda tenha `loopMin`/`loopMax` nos clipes a cortar, antes de gravar um quadro. Ninguém tira essa trava.

## REGRA PERMANENTE: SEM COZINHAR SINGLE UNITS (todo agente, todo chat)
O usuário, 2026-11-29, colado mais de cem vezes: "SEM COZINHAR SINGLE UNITS !!!"; "eu odeio cozinhar sem parar por uma unidade, é
proibido". Nunca uma cozinha (Cooker / cook-once / o `cook` de um script) por causa de uma unidade só, nem para ele ver logo. A unidade
corrigida espera a próxima cozinha da fila, com 5 tarefas ou mais juntas. E uma cozinha que já começou nunca é parada no meio.

## REGRA PERMANENTE: NUNCA PARAR O QUE ESTÁ FAZENDO POR CAUSA DE UMA MENSAGEM (todo agente, todo chat, todo momento)
O usuário, 2026-11-27: "nunca mandei parar nada que está fazendo em nenhum momento de nenhum chat, quando quiser parar eu clico em parar";
"nunca parar o que está fazendo porque recebeu uma mensagem deveria estar em todos os documentos possíveis"; "eu preciso te relembrar
várias vezes no mesmo chat".
- Uma mensagem dele, seja pedido, reclamação, dúvida, correção ou pergunta, **nunca** para, pausa, cancela, desfaz, tira da fila,
  encurta nem adia o trabalho que já está em andamento ou na fila. Ele não precisa repetir isso.
- A mensagem entra na fila, na ordem em que chegou. Responda em uma linha e siga com o que estava fazendo.
- Ele escreve na hora porque senão esquece ("eu esqueço se eu não escrever na hora"; "se eu ficar escrevendo em papelzinho vou me
  perder"): cada mensagem é um lembrete para a fila, nunca uma ordem de parar.
- "Eu só quero que pare de interromper enquanto eu falo ... é tudo sempre em fila e vai ser sempre assim que eu vou trabalhar, você que
  lute para se adaptar" (2026-11-27): enquanto ele fala, o trabalho continua; nada de parar para discutir.
- Só para quando ele clica em **Parar**. Nada além disso para o trabalho: nem uma frase, nem um "não vou fazer nada", nem uma dúvida
  sobre o resultado.
- Na dúvida sobre uma mensagem, o trabalho continua e você pergunta uma coisa curta ao lado. Nunca pare para perguntar.

## REGRA PERMANENTE: como trabalhar com o usuário (todo agente, todo chat)
O usuário, 2026-11-26, depois de um dia inteiro repetindo o mesmo em cada chat: "salvar isso para todos os futuros chats, não aguento mais
ter que ensinar cada chat, cada bot". Vale para Claude, Codex, qualquer outro.

- **NUNCA fazer nada que não faz parte do pedido — sugerir em vez de fazer por autonomia.** O usuário, 2026-11-26: "eu só quero que todos
  saibam que eu odeio quando fazem qualquer coisa que não faz parte do pedido"; "sugerir ao invés de fazer por autonomia, adoro sugestão,
  odeio autonomia". Proibido mexer em qualquer arquivo, personagem, número, tabela, código, configuração ou etapa que não tenha sido pedida
  expressamente. Se vir algo útil, uma melhoria ou um próximo passo fora do pedido, **sugira ao usuário e espere ele aprovar** — nunca execute
  por conta própria.
- **Uma mensagem nova não anula a anterior.** Toda instrução dele continua valendo até ele dizer o contrário; a nova vale junto com as
  antigas. Confira cada mensagem nova contra as instruções em vigor e contra a tarefa em andamento. Se duas parecem brigar, faça o que
  satisfaz as duas, ou pergunte uma coisa curta; nunca largue uma em silêncio.
- **Nunca parar o que está fazendo enquanto ele escreve.** O usuário, 2026-11-27: "qual a parte de seguir a fila sem nunca parar você já
  esqueceu?", "quando é que isso vai ser o padrão de todos os chats em todos os momentos". Cada mensagem dele entra na fila, na ordem em
  que chegou; responder em uma linha e seguir com o que estava rodando. Mensagem não interrompe trabalho, não cancela trabalho, não vira
  pergunta de volta. Só ele para o trabalho, clicando em Parar (a regra inteira está logo acima, em "NUNCA PARAR").
- **Uma tarefa de cada vez, até o fim.** Termine a tarefa em andamento (feita, conferida, commitada) antes de seguir para outra. Mensagem,
  foto ou detalhe novo é informação para a tarefa em andamento ou tarefa para depois, nunca motivo de trocar. Só mexa no que foi pedido: um
  personagem que ele disse para deixar parado fica parado; número, tabela ou arquivo de outro personagem não se muda "de passagem".
- **Ele é ansioso e não consegue ficar esperando parado: nunca fique em silêncio.** A cada passo, uma linha curta em português simples dizendo
  o que está acontecendo agora e o que vem depois; ele pode escrever a qualquer hora e deve receber resposta na hora. Nada de números ou
  termos técnicos que ele não pediu: diga o que muda no jogo, em palavras. Horários em 12 horas (7:05 PM).
- **Dizer a verdade do que existe.** Não chame de pronto o que está só num arquivo; diga o que está no jogo, o que está só no disco e o que
  não foi feito. Nunca afirme algo que você não verificou.

## REGRA PERMANENTE: todo prompt de vídeo sai do modelo único
O usuário, 2026-11-26: "eu não aguento mais repetir as mesmas regras de prompt". Qualquer prompt de vídeo, de qualquer personagem, é
montado a partir de `docs/VEO_PROMPTS.md`, "THE ONE TEMPLATE": preencher só os campos < > e copiar o resto palavra por palavra (o
enquadramento, nada aparecendo na tela, a luz do Garam, o áudio), seguindo as regras do movimento logo abaixo dele (só o movimento, nada
atinge o personagem, arqueiro sem flecha, idle ativo e calmo, as durações). Nunca escrever um prompt de cabeça. Regra número 1: nunca
"breathing" / "respirar" em prompt nenhum, nem no movimento nem no áudio (respirar não é ação).

## REGRA PERMANENTE: a mesma luz em todo prompt de vídeo, de todo personagem, sempre
O usuário, 2026-11-26: "eu preciso de um padrão de luz para todos os personagens e todos os prompts ... quantas vezes eu tenho que pedir",
"igual os prompts do Garam". Todo prompt de vídeo (Veo ou outro gerador), de qualquer personagem, leva o parágrafo de luz e fundo do prompt
de conjuração do Garam, palavra por palavra, e nenhuma outra frase sobre luz: está em `docs/VEO_PROMPTS.md`, "THE LIGHT STANDARD". O
parágrafo do movimento descreve só o movimento, nunca a roupa, a arma ou as cores (a imagem de referência leva o design).

## REGRA PERMANENTE: modo de teste = mesmo jogo, só recursos infinitos
Ler antes de tocar em qualquer código do jogo. Vale para todo agente de código (Claude, Codex, Cursor, Copilot, qualquer outro).

Existe **um único sistema**. Não há variação de caminhos entre modo normal e modo de teste. O modo de teste não é um sistema paralelo: é só um valor de recurso. Nada mais, nada menos.

**Proibido no código:**
- Qualquer `if (testMode)` (ou equivalente: `debug`, `dev`, `sandbox`, flag, define, variável de ambiente) que altere fluxo, ordem de execução, regras, validação, fórmula, desenho ou estado.
- Qualquer função, classe, cena/stage, prefab, tabela, mapa de dados ou configuração duplicada com sufixo ou versão `_test`, `_debug`, `_dev` — ou uma cópia própria do modo de teste de algo que o jogo já faz.
- Qualquer atalho que pule etapas: desbloqueio instantâneo, pular requisito, bypass de condição, pular custo.
- Qualquer item, receita, construção, unidade, magia ou mecânica que exista só no teste.
- Qualquer diferença de salvamento, serialização ou formato de dados.

**Permitido — e só isso:**
- Quantidade inicial de recursos elevada ou que não diminui.

O teste joga o jogo real com o estoque cheio. Toda aquisição, custo, requisito e consumo passa pelos mesmos métodos. Se um custo é debitado no modo normal, é debitado no teste também — a diferença é só que o saldo não acaba.

**Implementação correta: um único ponto de origem do valor, nunca um ramo de lógica.**

```
// errado
if (test) { build(); } else { if (canAfford()) { pay(); build(); } }

// certo
resources.grant(TEST_STOCK);   // só no boot, só quantidade
// o resto do jogo não sabe que o modo de teste existe
```

O código do jogo não deve conter "teste"/"test" em nenhuma condicional. A única menção vive no boot, concedendo estoque.

Se encontrar código existente que viole esta regra: não copie o padrão nem acrescente outro ramo. Una as cópias numa função só que o jogo e o teste usam, e avise o usuário.

## REGRA PERMANENTE: o pipeline de sprites que funciona — não mudar
**Os sprites são o aspecto mais importante do jogo.** Todo sprite, de toda unidade, passa pelo mesmo pipeline abaixo, sem exceção e sem atalho,
e o resultado tem que ser **perfeito**: nada menos que perfeito é aceitável (o usuário, 2026-11-21). Parte cortada, cauda/asa/arma que some
ou pisca, quadro tremido, tamanho ou luz diferente entre clipes = não está pronto, não entra no jogo, não vai para commit.
Refazer uma unidade não reaproveita nada da anterior; os arquivos antigos (quadros, mattes, cópias `*-before-*`) são apagados assim que os novos
estão no jogo.

**Antes de qualquer sprite, abrir `docs/SPRITE_STANDARD.md`**: o padrão campo por campo (o do Kael, que o usuário aprova), a luz, as
conferências e o commit. Todo conjunto segue esse arquivo.

Vale para todo agente (Claude Opus/Sonnet/Haiku, Codex, qualquer outro). É o caminho com que todos os sprites bons do jogo foram feitos.
Ninguém troca, "melhora" ou substitui uma ferramenta desta lista sem o usuário pedir com todas as letras.

1. **Matte:** `python -I tools/scripts/sprites/video_matte.py <vídeo> <pasta> <primeiro> <último> --threads 12 --device cpu [--crop x0,y0,x1,y1]`
   (BiRefNet general 1024, ONNX na CPU). Um matte por vez, 12 núcleos, nunca a placa de vídeo. Grava `src-NNNN.png` e `alpha-NNNN.png`.
   **NUNCA `hr_matte.py`** (BiRefNet HR 2048): apaga cabeça de cajado, brilho e luz de magia (Voss, cast, quadro 48, 2026-11-20:
   a antiga mantém o cajado e o brilho, a HR some com os dois). Ela é 8x mais lenta (99 s por quadro contra 12 s).
2. **Spec e luz:** o `cut.json` do conjunto (clipes, quadros, `figurePx` por vídeo) e `match_light.py` para igualar a luz dos vídeos.
   **Onde cada animação começa e termina vem do NOME DO ARQUIVO; se o nome não disser, PERGUNTAR ao usuário** (o usuário, 2026-11-28,
   Birolho Legs: "era casting and fall, assim como já diz o arquivo, por que não usa as instruções?"; "salve no pipeline e métodos de
   sprites para conferir instruções nos nomes dos arquivos ou perguntar sempre onde começa e onde termina"). Antes de qualquer `first`/
   `last`: ler o nome de cada vídeo (BiroCastReactFall = magia, reação, queda; IdleATT = parada e ataque; "Atfive..." = começa aos
   5 s; "CuttheEnd", "ignorebetween2and3"...) e cortar nas partes que ele nomeia, conferindo a fronteira quadro a quadro. Nome sem a
   instrução de uma fronteira = perguntar onde começa e onde termina, nunca adivinhar.
3. **Corte:** `tools/scripts/sprites/video_sprite.py <cut.json>` para Alta (todos os quadros, tamanho do vídeo), `cut-64-media.json` (64 quadros
   a ~610 px) e `cut-36-media.json` (36 a ~610 px): sempre os três.
4. **No jogo:** entradas em `content/sprite-overrides.json`, `apply_sprite_overrides.py` (pelo passo apply dos scripts `build/video-cut/*-after-matte.py`,
   guardando só os conjuntos mudados), cozinha (`Cooker.exe sprites`), prévia.
5. **Progresso na conversa (parte do procedimento, sempre), NUNCA janela:** o usuário, 2026-11-25: "CHEGA DE JANELAS SEM INFORMAÇÃO".
   Nenhuma janela PowerShell/Terminal é aberta na tela dele. O agente roda `build/video-cut/progresso-refazer.ps1 -Once` e cola na conversa
   a tabela (cada etapa com barra, quadros feitos / total, o que roda agora, previsão só com o tempo medido), em todo relato.
6. **Conferir antes de dizer pronto:** para cada clipe, o quadro com arma, cajado, mão e efeito, em tamanho grande, sobre verde forte:
   vídeo | matte | sprite do jogo, lado a lado. O usuário não consegue achar esses momentos no jogo: quem confere é o agente.

## REGRA PERMANENTE: toda animação toca inteira, na sua velocidade — nunca acelerar, espremer ou cortar
O jogo é feito para ser a apresentação mais cinematográfica possível. O usuário, 2026-11-25: "he can take all the time in the world doing
his moves, that is exactly whats wrong with the game everything runs fast or gets cut short"; "Its meant to make for the most cinematic
presentation possible" e os agentes "keep nerfing everything".

Vale para todo agente (Claude Opus/Sonnet/Haiku, Codex, qualquer outro) e para toda unidade, chefe ou não.

**Proibido:**
- Espremer um clipe num tempo menor que o dele (ex.: o abrir do Birolho comprimido em dois hexes), tocar mais rápido que o vídeo, pular
  quadros para "ganhar tempo".
- Deixar a próxima ação, o próximo turno, o idle ou outra pose cortar uma animação antes do fim. Quem espera é o jogo: o turno, a troca de
  golpes e a caminhada só terminam quando a animação terminou.
- Tocar uma animação "às vezes". Se a unidade tem a pose (abrir, fechar, a pose que segue uma habilidade), ela toca sempre.
- Sugerir encurtar um laço, regravar mais curto, ou apresentar o tempo de espera como custo, problema ou ponto negativo.

**Como fazer:** ao ligar uma pose (abrir / fechar, a pose que segue uma habilidade — `"then"` na pose do roster —, conjuração, dano, queda,
morte), somar o tamanho inteiro dela ao tempo que o jogo espera. Código existente que acelera ou corta um clipe: consertar para tocar
inteiro e avisar o usuário. Por dado na pose, nunca por nome de unidade.

**Método definitivo: a cadeia de uma animação até o jogo.** O usuário, 2026-11-25: "we need a definitive method, any step that gets
skipped ruins the whole chain". Uma animação só existe no jogo se TODOS os elos abaixo estão feitos, nesta ordem. Um elo pulado = a
animação não aparece, aparece às vezes ou aparece cortada. Nenhum agente diz "pronto" com um elo faltando; o relato lista os oito, cada
um como feito (com a prova) ou NÃO FEITO, e o que falta vem na primeira linha.

1. **Clipe:** a pose está no `cut.json` do conjunto com o clipe inteiro (o pipeline de sprites acima; Alta, 64 e 36).
2. **Dado:** a entrada da pose em `content/sprite-overrides.json`, com o que a liga às outras (`"then"`: a pose que a segue; `"reversed"`:
   a pose que é outra ao contrário).
3. **Roster:** o passo apply rodou e a pose está em `build/scenes/roster.json` com `pace` não vazio e os mesmos campos do elo 2.
   Prova: abrir o roster e ler a pose.
4. **Cozinha:** `Cooker.exe sprites` rodou depois do apply e o clipe está no `battle.pak`. Prova: o log do jogo sem
   "not drawn: no sprite clip" para essa unidade.
5. **Motor:** o código toca a pose sempre e o jogo espera o tamanho inteiro dela (caminhada: `Walk::hold` / `foldUntil`; habilidade: o
   `x.end` da troca soma o `"then"`). Pose nova de um tipo que o motor ainda não espera = código novo, por dado, antes de dizer pronto.
6. **Build:** `Sandbox.exe` linkado depois da última mudança de código (o jogo fechado para linkar). Prova: a hora do arquivo.
7. **Conferência:** quem confere é o agente, elo por elo, com as provas acima; o que só o usuário pode ver no jogo é dito assim, com a
   unidade e a ação exata para ele testar.
8. **Commit:** o que é do agente, commitado; o que ficou fora, dito com o motivo.

## REGRA PERMANENTE: nunca usar efeitos 2D em magias ou habilidades
O usuário, 2026-11-25: "NUNCA MAIS USAR EFEITOS 2d".

- **Proibido** em magias/habilidades novas ou refeitas: flipbooks 2D (`EffectDraw`, `add("*-flipbook-*")`, `burst("*-flipbook-*")`), discos/setores/adesivos planos 2D no chão, fitas planas 2D de papel ou billboards planos 2D (`quadGeometry()`).
- **Obrigatório:** toda magia ou habilidade nova ou refeita usa apenas malhas 3D reais (`render/vfx/*`: volumes 3D, tubos, toros, esferas, cristais facetados, cones/feixes volumétricos 3D com normais reais) e luzes 3D reais da cena.
- Versões antigas/legadas permanecem preservadas (nunca apagadas), enquanto os padrões dos heróis (`classicLook`) sempre apontam para a versão 3D pura.

## Bosque Morto ground lock
- Keep the approved ground mask `content/ground/bosque-morto-ground-mask-v02.png` and the `bosque-morto-v04` ground mapping unchanged.
- Do not recolor, replace, regenerate, or remap that mask or tile. Preserve the active map version and all non-ground content when making ground-only fixes.
- Change this locked ground only when the user explicitly asks for a different ground.
