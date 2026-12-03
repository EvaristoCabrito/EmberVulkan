# Isolde V3 — correção das bordas do subir/descer

Somente o halo remanescente da parede clara foi tratado, com edgeDefringe existente (reach 3, inside 3, minsep 180). O limiar genérico mais forte apagava brilho real do cajado e foi rejeitado antes do corte final. Originais r05 preservados.

| Elo | Estado | Prova |
|---|---|---|
| 1. Clipe | Feito | Alta/Cinemática: 111 quadros subir e 120 descer, 24 fps; Média 64 e Leve 36, mesma duração. |
| 2. Dado | Registrado pelo apply | Somente walkUp e walkDown da isoldeV3. |
| 3. Roster | Preparado para a cozinha | O runtime conserva o r05 já empacotado até a cozinha publicar o r06; outras poses e demais heróis preservados. |
| 4. Cozinha | NÃO FEITO | Entrada em deferred-apply.jsonl; cozinha pertence ao agente da fila. |
| 5. Motor | Poses existentes | Mesmos nomes e durações; Shared Frame Zero está sendo desenvolvido separadamente. |
| 6. Build | Não exigida por estes sprites | Não houve alteração de código para tratar estas bordas. |
| 7. Conferência | Arquivos conferidos | Fonte/matte/sprite sobre verde; geometria e duração mantidas; todos os quadros 64/36 idênticos aos correspondentes da Cinemática. Ainda sem conferência destes novos pixels no pacote do jogo. |
| 8. Commit | Este conjunto | Apenas os novos arquivos e as ligações autorizadas da V3. |

A conferência estrita da emenda continua apontando diferenças já presentes nos andares anteriores; esta correção de borda não foi apresentada como correção do laço ou como transição perfeita. Números em verification.json e cut-result*.json. Nenhum movimento adicional foi cortado nesta correção.
