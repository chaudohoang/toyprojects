# TCG Frame Colors

*Mod para Yu-Gi-Oh! Forbidden Memories Recompiled (feito para a 0.3.0 e a 0.3.1-preview.1; Android em beta). Outros idiomas: `README.md` (English) · `LEIAME.md` (Português) · `LEAME.md` (Español) · `LIESMICH.md` (Deutsch) · `LEGGIMI.md` (Italiano) · `LISEZMOI.md` (Français).*

Molduras das cartas nas cores do card game de verdade, cada coisa com a sua opção:

- **monstros de fusão roxos**, como no TCG (ou todo resultado de fusão do jogo, se preferir);
- **monstros de ritual azuis**, ou seja, os 24 monstros que as cartas de ritual do jogo invocam;
- **monstros de efeito laranja**: os monstros amarelos que têm efeito no TCG;
- **cartas de ritual verdes**, como as magias que são no TCG (opcional);
- escolha de cor para os monstros que cabem em duas cores (Yamadron, Blue-Eyes Ultimate Dragon, Gate Guardian);
- as mesmas cores nas cartas pequenas da grade da Library;
- **molduras HD** em azul, roxo, laranja e verde, todas feitas da mesma moldura de monstro, e o verso da carta suavizado, para o pack Forbidden Memories HD (veja abaixo).

O jogo já tem seis cores de moldura em toda tela que desenha cartas: monstro, magia (verde), armadilha, ritual (azul), e duas que nunca usa, roxa e laranja. O mod aponta as cartas para essas cores: roxa para as fusões, laranja para os monstros de efeito. O azul ganha uma sétima cor só dele, que o mod guarda num espaço livre da memória de vídeo. As cores do jogo nunca mudam, então os packs de textura continuam reconhecendo todas.

## Instalar
1. Copie a pasta `tcg-frame-colors` para `Documentos\My Games\YFM Re-Decomp\mods\`.
2. Se você tinha o mod antigo **Fusion frames** / **Card frames** (pasta `fusion-frames`), apague essa pasta. Os dois conflitam.
3. Ative **TCG Frame Colors** em **F10 > Game > Mods**.

**Android (beta):** no jogo, **Game > Mods > Import mod...** e escolha este zip; depois ative o mod e reinicie. Para ter as molduras HD no Android: gere as imagens no computador primeiro (veja abaixo), depois compacte a pasta `tcg-frame-colors` em zip, com a pasta `textures` junto, e importe esse zip no celular.

Cada download já vem com os menus no seu idioma. Para trocar, renomeie o arquivo de outro idioma para `mod.json`, substituindo o atual: `mod.en.json` inglês, `mod.pt-BR.json` português, `mod.es.json` espanhol, `mod.de.json` alemão, `mod.it.json` italiano, `mod.fr.json` francês. O idioma só muda o menu do mod: as cartas ficam iguais.

## Molduras HD (opcional, precisa do pack Forbidden Memories HD)
O pack HD tem moldura azul para as cartas de ritual, mas não tem moldura azul de monstro, então os monstros de ritual precisam de uma feita para eles.

O script `make_hd_frames.py` faz isso. Ele recolore a moldura de monstro do próprio pack HD em azul, roxo, laranja e verde, para todas as cores terem o mesmo visual, e suaviza o verso da carta, no seu computador e a partir da sua cópia do pack. As imagens não vêm junto com o mod porque são feitas da arte do pack HD.

1. Instale o Python 3 e rode `pip install pillow numpy`.
2. Com o pack HD na mesma pasta `mods`, rode `python make_hd_frames.py` dentro de `tcg-frame-colors`. Se o pack estiver em outro lugar, passe a pasta dele: `python make_hd_frames.py "caminho\do\assets-hd"`.
3. Reinicie o jogo.

Sem essas imagens o azul continua funcionando: a moldura do jogo é pintada de azul pela paleta, sem HD.

## Moldura anime (opcional, precisa do Recompiled 0.3.1 ou mais novo)
A opção **Moldura anime nas cores do TCG** põe a moldura estilo anime na carta grande e no campo, nas cores deste mod: fusões roxas, rituais azuis, monstros de efeito laranja e os Deuses Egípcios nas cores deles. Na mão as cartas continuam com a moldura pequena do jogo na mesma cor, como na moldura anime do próprio pack HD. Com este mod ligado, use esta opção no lugar do **Anime card frame** do pack HD. As molduras anime (pasta `anime`) vêm do pack Forbidden Memories HD: molduras anime de d02d02 e Hræzlyr, pack HD de Unchiga e X@nder.

## Opções
| Opção | Padrão | O que faz |
|---|---|---|
| Monstros de fusão roxos | ligado | fusões em roxo |
| Quais monstros de fusão | card game | `tcg_fusions.txt` (fusões do TCG) ou `fm_fusions.txt` (todo resultado de fusão do jogo) |
| Resultados de fusão dos mods roxos | desligado | os monstros que as fusões de um mod fazem (More Fusions, More Cards) ficam roxos no lugar da cor que as outras opções dão; escolha quais cores: amarelas, amarelas e laranjas, amarelas e azuis, azuis e laranjas, ou todas (a escolha própria de uma carta do More Cards é mantida) |
| Monstros de ritual azuis | ligado | os monstros de `rituals.txt` |
| Monstros de efeito laranja | ligado | os monstros amarelos que no TCG são Monstros de Efeito (`effects.txt`, 101 cartas) |
| Laranja de efeito acima do roxo de fusão | desligado | um monstro de efeito que também está na lista de fusões fica laranja em vez de roxo (só com "todo resultado de fusão") |
| Moldura do Yamadron | azul | o Yamadron é ritual aqui e também resultado de fusão do jogo: escolha azul ou roxo (tem prioridade sobre as outras opções de cor) |
| Moldura do Blue-Eyes Ultimate Dragon | azul | ritual aqui, Monstro de Fusão no TCG: escolha azul ou roxo (tem prioridade sobre as outras opções de cor) |
| Moldura do Gate Guardian | azul | ritual aqui, Monstro de Efeito no TCG: escolha azul ou laranja (tem prioridade sobre as outras opções de cor) |
| Azul HD | ligado | azul pelas imagens HD, se você gerou |
| Roxo HD | ligado | a moldura de monstro HD em roxo, se você gerou as imagens |
| Laranja HD | ligado | a moldura de monstro HD em laranja, se você gerou as imagens |
| Verde HD limpo | ligado | magias e equipamentos na mão e no campo com a mesma moldura HD limpa, em verde, se você gerou as imagens |
| Verso suavizado | ligado | o verso HD suavizado, em todas as cartas, se você gerou as imagens |
| Cartas de ritual verdes | desligado | as cartas de ritual (magias) ficam com a moldura verde das magias |
| Carta grande / Cartas da mão e do campo / Cartas 3D do campo / Grade da Library | ligados | onde aplicar |
| Molduras escolhidas por mods de cartas | desligado | um mod de cartas pode escolher a moldura de alguns monstros dele (More Cards 1.4: o Slifer, os monstros de ritual, e laranja para os monstros a que ele dá efeitos); ligado, essas cartas ficam com essa moldura; desligado, este mod pinta elas (com as molduras HD: rode o `make_hd_frames.py` de novo) |
| Roxo dos mods de cartas: cor deste mod | desligado | com "Molduras escolhidas por mods de cartas" ligado, os monstros que um mod de cartas desenha roxos (fusão) ficam com a cor deste mod; o resto continua com a moldura do mod de cartas |
| Moldura anime nas cores do TCG | desligado | a moldura anime nas cores deste mod (Recompiled 0.3.1 ou mais novo; veja acima) |

## Listas
Os `.txt` têm um número da Library por linha. Apague ou acrescente linhas e reaplique o mod. `tcg_fusions.txt` foi feito à mão, então pode ter alguma carta para corrigir.

## Observações
- Cartas viradas para baixo não mudam, porque o verso é igual em todas as cores.
- A Library monta as cores da grade quando abre, então as mudanças aparecem na próxima vez que você abrir.
- As opções HD valem a partir da próxima tela ou duelo.

## More Cards
Com o mod **More Cards** (pasta `more_cards`, ou a antiga `newcards`), as cartas novas dele também ganham as cores: as listas as guardam pela identidade (`more_cards:card-84:1`), e essas linhas não fazem nada sem esse mod. Quarenta e sete delas (More Cards 1.4) cabem em duas cores: Monstros de Efeito no TCG que o More Cards torna resultados de fusão, e dois que os rituais dele invocam (Valkyrion the Magna Warrior, Monstro de Efeito, e Arcana Knight Joker, Monstro de Fusão); cada uma tem sua opção, **More Cards: <nome>** (*Como nas outras opções* ou uma das suas duas cores: roxo, laranja ou azul), que tem prioridade sobre as outras opções de cor.

## Recompilar
A partir da raiz do repositório: `python3 tools/pc/build_mod.py mods/tcg-frame-colors`.
