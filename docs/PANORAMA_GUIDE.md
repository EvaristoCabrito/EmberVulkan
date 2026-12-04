# Guia de panoramas com bordas contínuas

Use os corredores das pontas como eixos de espelhamento. Quando a câmera passa pela borda da imagem, o motor mostra a metade refletida do corredor. Um corte no eixo faz os dois lados do arco, das fileiras de pedras e do piso convergirem para o mesmo ponto de fuga.

Em florestas e outras paisagens naturais, planeje desde a composição duas pontas semelhantes que se completem. Uma trilha, a margem de um rio ou uma faixa de terreno baixa e contínua pode dar à emenda um eixo tão legível quanto o de um corredor.

## Compor a imagem

1. Crie uma imagem bem larga e fotorrealista. Reserve o centro para o ambiente principal e deixe um corredor visível em cada ponta, com margem suficiente para identificar seu eixo antes do corte.
2. Faça os corredores das duas pontas com arcos completos, piso contínuo e ponto de fuga legível. Mantenha o eixo de cada corredor o mais vertical possível na imagem. Uma coluna, tocha ou peça de decoração atravessada pelo eixo vira um elemento duplicado na emenda.
3. Mantenha altura de horizonte, escala das pedras e iluminação coerentes ao longo da imagem. Deixe as variações de luz e os detalhes mais marcantes afastados das linhas de corte.

## Florestas e outras paisagens naturais

- Em uma floresta, componha as duas pontas com densidade de árvores, profundidade e espaçamento parecidos. Se houver uma trilha, alinhe a largura e o ponto de fuga. Deixe espaço entre os troncos mais próximos e a linha de corte.
- Em planícies e montanhas, combine a altura e a inclinação das silhuetas, as camadas de névoa e a escala do terreno distante. Nas margens de rios e lagos, alinhe a altura da água, a direção da margem e a escala dos reflexos.
- Em qualquer paisagem, combine a cor e a luminosidade do céu e do chão nas pontas. Mantenha árvores marcantes, picos isolados e aberturas fortes de luz mais ao centro.
- Na prévia espelhada, atravesse cada borda e siga as linhas do terreno, da copa ou da água. Se a projeção unir a borda esquerda diretamente à direita, confira também essas duas extremidades lado a lado, na ordem em que aparecem na volta.

## Cortar e conferir a imagem

1. Marque o eixo de cada corredor usando o centro do arco, o ponto de fuga e as linhas do piso. Amplie a imagem e confira os três pontos. Se os pontos indicarem colunas próximas, teste os cortes vizinhos com uma cópia espelhada.
2. Faça dois cortes verticais, um em cada eixo. Mantenha toda a altura e salve o recorte como uma nova versão. A Cripta dos Esquecidos usou as colunas 67 e 2087 como limites de uma imagem de 2172 × 724 pixels. O recorte resultante mede 2020 × 724 pixels.
3. Faça uma prévia com três cópias lado a lado: a normal no centro e uma cópia refletida em cada ponta. Confira as duas emendas em tamanho real. O centro do arco e as linhas do piso devem continuar pela dobra, com brilho semelhante dos dois lados.

## Conferir no jogo

Cadastre a nova imagem e sua projeção em `content/data/backdrop-fit.json`. Preserve a versão anterior como opção no painel de panorama. Num interior, `centreDegrees` fixa a direção do salão no mundo. As primeiras emendas ficam a meia largura angular de cada lado desse centro.

O renderizador repete o espelhamento a cada duas larguras angulares. Use uma largura que complete um número inteiro dessas repetições numa volta de 360°. A Cripta usa `spanDegrees = 90`, com dobras a 45° e 135° de cada lado do centro. Isso também alinha as duas extremidades da volta. Para uma composição mais larga, 180° também fecha uma volta completa.

Abra o mapa, gire a câmera pelos dois corredores e atravesse a direção oposta à imagem central. Confira a continuidade do arco, do ponto de fuga e do piso em cada passagem. Faça a conferência à altura dos personagens e com a câmera mais baixa, onde as junções entre piso, parede e teto ficam mais visíveis.
