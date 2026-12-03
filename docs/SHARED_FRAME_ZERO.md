# Isolde V3 — Frame Zero compartilhado

O movimento de ida e volta permanece inteiro, na cadência original. F0 é a conexão, não uma pausa. Não usar crossfade, blending, interpolação, sobreposição nem acelerar a animação.

## Reprodução

- Uma pose declara `sharedFrameZero: true` somente depois de conferir a entrada e a recuperação ao repouso aprovado. `frameZeroIn` e `frameZeroOut` permitem declarar apenas uma ponta.
- O motor enfileira os pedidos. A pose atual termina o movimento antes da seguinte; a junção ocorre na chegada ao F0 final.
- A próxima pose apresenta esse mesmo F0 uma única vez. O tempo já exibido do F0 no idle pode ser compartilhado, sem consumir movimento da próxima pose.
- `frameZeroLead` e `frameZeroTail` contam somente quadros originais comprovadamente redundantes da pose zero; o padrão é um. Não contar como redundância os vários ticks que dão a duração natural de um quadro.
- As qualidades reduzidas usam o relógio da fonte. Amostrar menos imagens não autoriza acelerar a saída do F0.
- Atrasos de atualização carregam o tempo transcorrido para a próxima pose, sem reiniciar o relógio no instante do desenho.
- Os próximos clipes são solicitados antecipadamente. O início de uma habilidade aguarda os frames carregados enquanto o idle continua.

## Importação

Os campos passam de `cut*.json` para `cut-result*.json`, depois para as poses do roster. Um clipe marcado preserva o F0 final no arquivo: a junção é responsabilidade do motor. Não remover o mesmo F0 novamente no corte.

Não inventar limites menores nem remover a recuperação. Conferir o vídeo inteiro. A imagem do idle V1 usada pela V3 permanece intacta. Andares não recebem automaticamente essa marcação: seus limites e emendas são conferidos separadamente.

## Estado desta implementação

- Metadados ativados somente no idle aprovado e no hit completo 0–93 da Isolde V3, já presentes no pacote.
- Casting e cantrip novos ainda não importados. Não declarar essas ações novas aplicadas por causa da mudança no motor.
- As caminhadas r06 com correção de borda aguardam a cozinha conjunta. O roster ativo deve continuar apontando para as imagens presentes no pacote até a publicação.

Teste de cadência: `tools/tests/shared_frame_zero.cpp`. A compilação do jogo verifica também a trava existente do sol; não alterá-la.
