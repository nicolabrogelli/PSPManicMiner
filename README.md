# Manic Miner per PSP

Conversione in C della versione ZX Spectrum (`Progetti/asm/ZXSPECTRUM-MANIC`, su GitHub `nicolabrogelli/ZXSpectrumManicMiner`).
La logica è stata tradotta routine per routine; stanze, sprite e paesaggio sono estratti da `manicminer.sna`.

## Compilare
`build.bat` compila `out/PSP/GAME/MANICMINER/EBOOT.PBP`. Serve PSPDEV in WSL (`~/pspdev`), lo stesso di Ugo Nottola.

## Provare
- PPSSPP: copiare la cartella `out/PSP/GAME/MANICMINER` in `memstick/PSP/GAME` dell'emulatore
- PSP con custom firmware: copiare la cartella `out/PSP` nella radice della Memory Stick

## Comandi
| Azione | Pulsante | Originale |
|---|---|---|
| Muoversi | croce o levetta | O, P |
| Saltare | X | Z |
| Iniziare | START | ENTER |
| Caverna successiva, precedente | R, L | Q, A |
| Dopo la vittoria: giocare ancora, uscire | X, cerchio | Y, N |
| Immagine a tutta altezza, o un punto per punto | SELECT | |

Il salto diretto a una caverna (W, numero, ENTER) non c'è: manca la tastiera.

## Codice
| File | Dall'originale |
|---|---|
| `src/game.c` | `manicminer.asm`: partita, vite, passaggio di caverna |
| `src/willy.c` | `input.asm`, `player.asm`, `physics.asm` |
| `src/guards.c` | `enemy.asm` |
| `src/items.c` | `items.asm` |
| `src/graphics.c`, `src/screens.c` | `graphics.asm` |
| `src/sound.c` | `audio.asm` |
| `src/spectrum.c` | tempo e altoparlante dello Spectrum |
| `src/psp.c` | schermo, suono e pulsanti della PSP |

- Se cambiano stanze o sprite: riassemblare e poi `python tools/dati.py ROM_48K`.
  La ROM serve solo per i caratteri (`src/assets/font.bin`)
- I tempi (`COST_*` in `src/spectrum.h`) sono misurati sull'originale, che raramente finisce un giro nei 2 interrupt previsti

## Verifica
`wsl bash tools/verifica/verifica.sh ROM_48K` gioca le stesse partite sull'originale, emulato, e sulla versione in C,
confrontando a ogni giro schermo, variabili, guardiani e punteggio. Dura una decina di secondi.
Questa prova e `tools/dati.py` leggono l'originale da `../../asm/ZXSPECTRUM-MANIC`; per compilare il gioco non serve.
`build.bat PROVA=1500` compila `build/prova/out/EBOOT.PBP`, che gioca da solo e scrive `prova.txt`.
Con `LENTO=17000` ogni immagine costa 17 ms in più: la velocità scritta in `prova.txt` deve restare circa 50.

## Particolarità dell'originale conservate
- Quando un pavimento finisce di sgretolarsi, il colore di sfondo va sempre alla cella di riga 3 e colonna 19:
  `Gfx_DrawCrumblingTile` ha già perso `BC`
- `Gfx_ClearScreenDirect` mette sempre l'attributo 0, perché `LDIR` azzera `B`

## Differenze volute
- Il portale aperto lampeggia, un colore ogni due giri: nell'originale `Gfx_AnimatePortal` non salva `portal_anim_timer`
  e i colori restano fermi. La verifica applica la stessa correzione all'originale emulato
- Testi dei comandi nel titolo e nella vittoria
- Si mostrano solo immagini complete: niente sfarfallio degli sprite
