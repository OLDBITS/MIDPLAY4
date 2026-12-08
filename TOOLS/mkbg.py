#!/usr/bin/env python
"""mkbg.py - fundos prontos das janelas do MIDPLAY4 V2 (padrao PAINEL), na grade real do programa.
Gera <out>\\BG0.RLE (PLAY), BG1.RLE (BROWSE), BG3.RLE (HELP) = pares (n, byte) das linhas 0..211 da SCREEN 7,
e previas bg_*.png. Os indices de cor sao os C_* de UIP6.C; a paleta e a de UIPSP.C (pals)."""
import os, re, sys
from PIL import Image, ImageDraw

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.join(HERE, '..', 'SRC')
OUT = sys.argv[1] if len(sys.argv) > 1 else os.path.join(HERE, '..', 'OUT', 'C')

C_BLK, C_LGR, C_GRY, C_WHT, C_GRN, C_YEL, C_CYN, C_SHD, C_ORG, C_BG, C_KEY = 1, 2, 3, 4, 6, 7, 10, 12, 13, 14, 15
C_HI = C_GRY
C_STR = C_SHD


def font():
    g, cur, rows, on = {}, None, [], False
    for ln in open(os.path.join(SRC, 'FONT.MAC'), encoding='latin1'):
        s = ln.split(';')[0].strip()
        if s.startswith('fnttab'):
            on = True
        if not on or 'defb' not in s.lower():
            continue
        v = s[s.lower().index('defb') + 4:].strip()
        if v.lower().endswith('b') and set(v[:-1]) <= {'0', '1'}:
            rows.append(int(v[:-1], 2))
            if len(rows) == 8:
                g[cur], rows = rows, []
        elif re.fullmatch(r'[0-9A-Fa-f]+[Hh]', v):
            cur, rows = int(v[:-1], 16), []
    return g


GLY = font()
REL = re.search(r'"MIDPLAY4 ([^"]+)"', open(os.path.join(SRC, 'REL.H'), encoding='latin1').read()).group(1)


def palette():
    s = open(os.path.join(SRC, 'UIPSP.C'), encoding='latin1').read()
    s = s[s.index('pals[32]'):]
    s = re.sub(r'/[*].*?[*]/', '', s, flags=re.S)
    v = [int(x, 0) for x in re.findall(r'0x[0-9A-Fa-f]+|\d+', s[s.index('{'):s.index('}')])]
    out = []
    for i in range(16):
        rb, gr = v[2 * i], v[2 * i + 1]
        out += [round((rb >> 4) * 255 / 7), round(gr * 255 / 7), round((rb & 7) * 255 / 7)]
    return out


def text(d, x, y, s, c):
    for ch in s:
        for ry, r in enumerate(GLY[ord(ch)]):
            for rx in range(6):
                if r & (0x80 >> rx):
                    d.point((x + rx, y + ry), fill=c)
        x += 6


def box(d, x, y, w, h, c):
    d.rectangle([x, y, x + w - 1, y + h - 1], fill=c)


def visor(d, x1, x2, top, bottom, title=None):
    """visor afundado nas colunas x1..x2 da grade, linhas de pixel top..bottom"""
    x, w = 16 + 6 * x1, 6 * (x2 + 1 - x1)
    a, b = x + w - 1, bottom
    box(d, x, top, w, bottom - top + 1, C_BLK)
    d.line([x, top, a, top], fill=0); d.line([x, top, x, b], fill=0)
    d.line([x, b, a, b], fill=C_HI); d.line([a, top, a, b], fill=C_HI)
    if title:
        box(d, x + 1, top + 1, w - 2, 8, C_STR)
        text(d, x + 6, top + 1, title, C_ORG)
        d.line([x + 2, top + 9, a - 2, top + 9], fill=0)


def screen(name):
    im = Image.new('P', (512, 212), C_BG)
    im.putpalette(palette() + [0] * (768 - 48))
    d = ImageDraw.Draw(im)
    d.line([0, 211, 511, 211], fill=C_HI); d.line([511, 0, 511, 211], fill=C_HI)
    box(d, 16, 4, 480, 14, C_STR)
    d.line([16, 4, 495, 4], fill=0); d.line([16, 4, 16, 17], fill=0)       # a mesma moldura dos paineis
    d.line([16, 17, 495, 17], fill=C_HI); d.line([495, 4, 495, 17], fill=C_HI)
    text(d, 22, 7, name, C_YEL)
    x = 490 - 6 * len('MIDPLAY4 ' + REL)
    for i, c in enumerate((C_ORG, C_CYN, C_GRN)):
        for k in range(2):
            d.line([x - 26 + 6 * i + k, 14, x - 22 + 6 * i + k, 7], fill=c)
    text(d, x, 7, 'MIDPLAY4', C_WHT)
    text(d, x + 54, 7, REL, C_CYN)
    if name == 'HELP':
        visor(d, 0, 79, 178, 191)                  # mensagem
    else:
        visor(d, 0, 68, 178, 191)                  # mensagens: 66 caracteres (x 16..429)
        visor(d, 69, 79, 178, 191)                 # STATUS / Page: x 430..495, PLAYING no centro
    return im, d


def play():
    im, d = screen('PLAYER')
    visor(d, 0, 49, 22, 77, 'MUSIC MIDI')
    visor(d, 50, 79, 22, 77, 'VOICES')
    box(d, 332, 35, 142, 18, C_GRY); box(d, 333, 36, 140, 16, C_BLK)
    visor(d, 0, 79, 82, 175, 'CHANNELS')
    box(d, 18, 101, 476, 1, C_GRY)                 # linha sob o cabecalho das colunas
    return im


def browse():
    im, d = screen('LOAD FILES')
    visor(d, 0, 49, 22, 175, 'FILES')
    visor(d, 50, 79, 22, 175, 'QUEUE')
    box(d, 317, 41, 178, 1, C_GRY)
    return im


def help_():
    im, d = screen('HELP')
    visor(d, 0, 79, 22, 175, 'HELP')
    return im


def rle(raw):
    out, i = bytearray(), 0
    while i < len(raw):
        n = 1
        while i + n < len(raw) and raw[i + n] == raw[i] and n < 255:
            n += 1
        out += bytes((n, raw[i])); i += n
    return bytes(out)


os.makedirs(OUT, exist_ok=True)
for num, fn, name in ((0, play, 'play'), (1, browse, 'browse'), (3, help_, 'help')):
    im = fn()
    p = im.load()
    raw = bytes((p[x, y] << 4) | p[x + 1, y] for y in range(212) for x in range(0, 512, 2))
    assert len(raw) == 54272
    data = rle(raw)
    assert len(data) <= 16384
    open(os.path.join(OUT, 'BG%d.RLE' % num), 'wb').write(data)
    im.convert('RGB').save(os.path.join(OUT, 'bg_%s.png' % name))
    print('BG%d.RLE %d bytes' % (num, len(data)))
