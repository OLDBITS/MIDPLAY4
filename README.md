# MIDPLAY4

Player de arquivos MIDI (.MID) para **MSX2+ com MSX-DOS 2 / Nextor e placa MoonSound (OPL4 / YMF278B)**.
Toca pela síntese PCM do OPL4 usando a ROM de ondas YRW801. Escrito em ASCII MSX-C 1.20 e assembly Z80 (M80),
compilado no próprio MSX (ou no openMSX).

Autor: Nivardo Cavalcante.

## Versão atual: V2 R15 (SCREEN 7)

Testada no openMSX e no MSX real (Expert3): telas e fila de reprodução.

### Requisitos
- MSX2+, MSX-DOS 2 ou Nextor, mapper de 128 KB ou mais e MoonSound.

### Como usar
Copie os arquivos da pasta `RELEASE/` para uma mesma pasta do MSX e rode `MIDPLAY4`.

| Arquivo | Papel |
|---|---|
| `MIDPLAY4.COM` | programa |
| `UI.OVL` | overlays e fundos das telas (obrigatório) |
| `PATCH.DAT` | tabelas de instrumentos da YRW801 (obrigatório) |
| `GMNAMES.DAT` | nomes dos programas GM (opcional) |
| `MIDPLAY4.HLP` | texto do HELP (opcional) |

### Teclas principais
- **F1** PLAYER, **F2** LOAD FILES, **F3** HELP (F2 e F3 ficam desligadas enquanto toca; pause antes).
- LOAD FILES: **SPACE** põe na fila, **GRAPH + setas** move o ponteiro `>`, **BS** remove, **ENTER** abre ou toca.
- PLAYER: **SPACE** toca/pausa, **P/N** anterior/próxima, **ESC** para.

## Pastas
| Pasta | Conteúdo |
|---|---|
| `SRC/` | fontes da V2, inclusive o motor (`MIDIU.C`, `OPL4U.C`, `OPASM.MAC`, `PATCHF.C`) |
| `PATCH/` | tabelas de instrumentos em C e os geradores de `PATCH.DAT` e `GMNAMES.DAT` |
| `TOOLS/` | scripts do PC usados para compilar no openMSX e gerar os fundos |
| `RELEASE/` | binários da versão atual |

## Compilação
É preciso o kit **ASCII MSX-C 1.20**, o **M80** e o **DRLINK**, que **não** são distribuídos aqui.

1. `MKA.BAT` no MSX compila e liga o programa residente (`UIP6.COM` e `UIP6.MAP`).
2. No PC, `python TOOLS/ressym.py UIP6.MAP SRC/RESSYM.MAC`.
3. `MKB.BAT` no MSX liga os overlays e monta o `UI.OVL`.

Os scripts de `TOOLS/` têm os caminhos da máquina do autor e precisam ser ajustados antes de usar.

## Licença
As tabelas de instrumentos YRW801 e a tabela de atenuação vêm do driver OPL4 do Linux, de Clemens Ladisch.
Veja `LICENSE.TXT`.
