#!/usr/bin/env python3
"""Generates images/wiring.svg (wiring diagram for the README)."""
import sys

W, H = 960, 1060
out = []
def add(s): out.append(s)

C = {
    'sck': '#c48a00', 'mosi': '#1f6fd1', 'miso': '#1d9a3c', 'cs': '#e2660c',
    'dc': '#8a3ffc', 'tcs': '#8c564b', 'sda': '#0f9b9b', 'scl': '#d62728',
    'enca': '#d63384', 'encb': '#6f42c1', 'sw': '#555555', 'pwr': '#c0392b',
    'ink': '#1d1d1f', 'muted': '#6b6b70', 'box': '#f4f4f6', 'line': '#9a9aa0',
}

def wire(points, color, width=2.4):
    d = 'M ' + ' L '.join(f'{x},{y}' for x, y in points)
    add(f'<path d="{d}" fill="none" stroke="{color}" stroke-width="{width}" '
        f'stroke-linejoin="round" stroke-linecap="round"/>')

def dot(x, y, color):
    add(f'<circle cx="{x}" cy="{y}" r="4" fill="{color}"/>')

def text(x, y, s, size=13, anchor='start', color=None, weight='normal'):
    color = color or C['ink']
    s = s.replace('&', '&amp;').replace('<', '&lt;')
    add(f'<text x="{x}" y="{y}" font-size="{size}" text-anchor="{anchor}" '
        f'fill="{color}" font-weight="{weight}">{s}</text>')

def pin(x, y):
    add(f'<circle cx="{x}" cy="{y}" r="4" fill="#fff" stroke="{C["ink"]}" stroke-width="1.5"/>')

def gnd(x, y):
    """Ground symbol hanging below (x, y)."""
    wire([(x, y), (x, y + 10)], C['ink'], 2)
    for i, w in enumerate((12, 8, 4)):
        add(f'<line x1="{x - w}" y1="{y + 10 + i * 4}" x2="{x + w}" y2="{y + 10 + i * 4}" '
            f'stroke="{C["ink"]}" stroke-width="2"/>')

def gnd_right(x, y, length=18):
    wire([(x, y), (x + length, y)], C['ink'], 2)
    gnd(x + length, y)

def v33(x, y, anchor='start'):
    """3V3 power flag at the end of a stub."""
    text(x + (4 if anchor == 'start' else -4), y + 4, '3V3', 12, anchor, C['pwr'], 'bold')

def nc(x, y, length=16):
    wire([(x, y), (x + length, y)], C['line'], 1.5)
    xx = x + length
    add(f'<path d="M {xx-4},{y-4} L {xx+4},{y+4} M {xx-4},{y+4} L {xx+4},{y-4}" '
        f'stroke="{C["muted"]}" stroke-width="1.8"/>')
    text(xx + 8, y + 4, 'NC', 11, color=C['muted'])

def box(x, y, w, h, title, sub=None):
    add(f'<rect x="{x}" y="{y}" width="{w}" height="{h}" rx="10" fill="{C["box"]}" '
        f'stroke="{C["ink"]}" stroke-width="1.6"/>')
    text(x + w / 2, y + 22, title, 15, 'middle', weight='bold')
    if sub: text(x + w / 2, y + 39, sub, 11, 'middle', C['muted'])

add(f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {W} {H}" width="{W}" height="{H}" '
    f'font-family="Helvetica, Arial, sans-serif">')
add(f'<rect width="{W}" height="{H}" fill="#ffffff"/>')

# ---------------- XIAO ----------------
XL, XR, XT, XB = 470, 700, 200, 545
L_PINS = ['D0', 'D1', 'D2', 'D3', 'D4', 'D5', 'D6']
L_GPIO = [1, 2, 3, 4, 5, 6, 43]
R_PINS = ['5V', 'GND', '3V3', 'D10', 'D9', 'D8', 'D7']
R_GPIO = [None, None, None, 9, 8, 7, 44]
PY = [280 + i * 40 for i in range(7)]
add(f'<rect x="{(XL + XR) / 2 - 30}" y="{XT - 18}" width="60" height="18" rx="5" fill="#c9c9cf" stroke="{C["ink"]}" stroke-width="1.4"/>')
text((XL + XR) / 2, XT - 5, 'USB-C', 10, 'middle')
box(XL, XT, XR - XL, XB - XT, 'XIAO', 'ESP32-S3 Sense')
for i, y in enumerate(PY):
    pin(XL, y); pin(XR, y)
    text(XL + 10, y + 4, L_PINS[i], 13, weight='bold')
    text(XL + 42, y + 4, f'GPIO {L_GPIO[i]}', 10, color=C['muted'])
    text(XR - 10, y + 4, R_PINS[i], 13, 'end', weight='bold')
    if R_GPIO[i] is not None:
        text(XR - 46, y + 4, f'GPIO {R_GPIO[i]}', 10, 'end', C['muted'])
# Power pins of the XIAO
text(XR + 10, PY[0] + 4, '(not used)', 11, color=C['muted'])
gnd_right(XR, PY[1], 22)
wire([(XR, PY[2]), (XR + 20, PY[2])], C['pwr'], 2); v33(XR + 20, PY[2])

# ---------------- TFT module ----------------
TX, TY, TW = 40, 95, 190
T_PINS = ['VCC', 'GND', 'CS', 'RESET', 'DC/RS', 'SDI (MOSI)', 'SCK', 'LED',
          'SDO (MISO)', 'T_CLK', 'T_CS', 'T_DIN', 'T_DO', 'T_IRQ']
TP = {n: 135 + i * 33 for i, n in enumerate(T_PINS)}
TR = TX + TW
box(TX, TY, TW, TP['T_IRQ'] + 25 - TY, '3.5" ILI9488', 'TFT + XPT2046 touch')
for n, y in TP.items():
    pin(TR, y)
    text(TR - 10, y + 4, n, 12, 'end')

# Power and not-connected pins
for n in ('VCC', 'RESET', 'LED'):
    wire([(TR, TP[n]), (TR + 18, TP[n])], C['pwr'], 2); v33(TR + 18, TP[n])
gnd_right(TR, TP['GND'], 18)
nc(TR, TP['SDO (MISO)'])
nc(TR, TP['T_IRQ'])

# SPI over the top of the XIAO to its right-hand pins
spi = [  # net, color, left lane x, top y, right lane x, XIAO pin y, TFT pins
    ('mosi', C['mosi'], 300, 72, 775, PY[3], ['SDI (MOSI)', 'T_DIN']),
    ('miso', C['miso'], 320, 57, 790, PY[4], ['T_DO']),
    ('sck',  C['sck'],  340, 42, 805, PY[5], ['SCK', 'T_CLK']),
]
for net, col, lx, ty, rx, py, pins in spi:
    ys = [TP[p] for p in pins]
    for y in ys:
        wire([(TR, y), (lx, y)], col)
    wire([(lx, max(ys)), (lx, ty), (rx, ty), (rx, py), (XR, py)], col)
    for y in ys:
        if y != max(ys): dot(lx, y, col)
    dot(lx, max(ys), col) if len(ys) > 1 else None
# Bus labels on the top run
text(560, 72 - 6, 'MOSI', 11, color=C['mosi'], weight='bold')
text(610, 57 - 6, 'MISO', 11, color=C['miso'], weight='bold')
text(660, 42 - 6, 'SCK', 11, color=C['sck'], weight='bold')
text(820, PY[4] + 4, 'shared with the', 11, color=C['muted'])
text(820, PY[4] + 19, 'microSD (built in)', 11, color=C['muted'])

# TFT control lines to the left-hand pins
wire([(TR, TP['CS']), (440, TP['CS']), (440, PY[0]), (XL, PY[0])], C['cs'])
wire([(TR, TP['DC/RS']), (420, TP['DC/RS']), (420, PY[1]), (XL, PY[1])], C['dc'])
wire([(TR, TP['T_CS']), (400, TP['T_CS']), (400, PY[2]), (XL, PY[2])], C['tcs'])

# ---------------- Bottom: DS3231, shutter, encoder ----------------
LANE = {'D3': 438, 'D4': 446, 'D5': 454, 'D6': 462}
# DS3231
DX, DY, DW = 150, 630, 190
DPIN = {'VCC': 690, 'GND': 712, 'SDA': 734, 'SCL': 756}
DR = DX + DW
box(DX, DY, DW, 150, 'DS3231 RTC', 'e.g. ZS-042 + CR2032')
for n, y in DPIN.items():
    pin(DR, y); text(DR - 10, y + 4, n, 12, 'end')
for n, y in (('32K', 712), ('SQW', 734)):
    pin(DX, y); text(DX + 10, y + 4, n, 12)
    wire([(DX, y), (DX - 16, y)], C['line'], 1.5)
    add(f'<path d="M {DX-20},{y-4} L {DX-12},{y+4} M {DX-20},{y+4} L {DX-12},{y-4}" stroke="{C["muted"]}" stroke-width="1.8"/>')
    text(DX - 26, y + 4, 'NC', 11, 'end', C['muted'])
wire([(DR, DPIN['VCC']), (DR + 18, DPIN['VCC'])], C['pwr'], 2); v33(DR + 18, DPIN['VCC'])
gnd_right(DR, DPIN['GND'], 18)
wire([(XL, PY[3]), (LANE['D3'], PY[3]), (LANE['D3'], DPIN['SDA']), (DR, DPIN['SDA'])], C['sda'])
wire([(XL, PY[4]), (LANE['D4'], PY[4]), (LANE['D4'], DPIN['SCL']), (DR, DPIN['SCL'])], C['scl'])

# Shutter on the same D4 line
SY = DPIN['SCL']
dot(LANE['D4'], SY, C['scl'])
wire([(LANE['D4'], SY), (LANE['D4'], 770)], C['scl'])
bx = LANE['D4']
# Push button: two contacts, a bar beside the gap and a plunger
add(f'<circle cx="{bx}" cy="770" r="2.5" fill="{C["ink"]}"/><circle cx="{bx}" cy="792" r="2.5" fill="{C["ink"]}"/>')
add(f'<line x1="{bx + 9}" y1="764" x2="{bx + 9}" y2="798" stroke="{C["ink"]}" stroke-width="2.2"/>')
add(f'<line x1="{bx + 9}" y1="781" x2="{bx + 22}" y2="781" stroke="{C["ink"]}" stroke-width="2"/>')
add(f'<line x1="{bx + 22}" y1="775" x2="{bx + 22}" y2="787" stroke="{C["ink"]}" stroke-width="2"/>')
wire([(bx, 792), (bx, 796)], C['ink'], 2)
gnd(bx, 796)
text(bx - 12, 780, 'Shutter', 13, 'end', weight='bold')
text(bx - 12, 795, 'button', 11, 'end', C['muted'])

# Encoder: KY-040 module (EC11 on a small board with pull-ups), 5 pins on one edge
EX, EY, EW = 640, 630, 170
EPIN = {'SW': 690, 'DT': 712, 'CLK': 734, '+': 756, 'GND': 778}
box(EX, EY, EW, 172, 'KY-040 encoder', 'EC11 on a module')
for n, y in EPIN.items():
    pin(EX, y); text(EX + 10, y + 4, n, 12)
wire([(XL, PY[6]), (LANE['D6'], PY[6]), (LANE['D6'], EPIN['DT']), (EX, EPIN['DT'])], C['encb'])
wire([(XL, PY[5]), (LANE['D5'], PY[5]), (LANE['D5'], EPIN['CLK']), (EX, EPIN['CLK'])], C['enca'])
# D7 comes from the right-hand side of the XIAO, around the top of the module
wire([(XR, PY[6]), (900, PY[6]), (900, 605), (620, 605), (620, EPIN['SW']), (EX, EPIN['SW'])], C['sw'])
wire([(EX, EPIN['+']), (EX - 18, EPIN['+'])], C['pwr'], 2); v33(EX - 18, EPIN['+'], 'end')
wire([(EX, EPIN['GND']), (EX - 18, EPIN['GND'])], C['ink'], 2); gnd(EX - 18, EPIN['GND'])
text(EX + EW - 10, EPIN['+'] + 4, 'never 5 V', 11, 'end', C['pwr'])

# ---------------- Bottom row: battery, charger, switch, XIAO battery pads ----------------
add(f'<line x1="40" y1="835" x2="{W - 40}" y2="835" stroke="{C["line"]}" stroke-width="1" stroke-dasharray="4 4"/>')
text(40, 862, 'Battery (no GPIO)', 15, weight='bold')
PP, PN = 935, 975                        # y of the + and - lines
# LiPo cell
BX, BY, BW = 40, 885, 160
box(BX, BY, BW, 115, 'LiPo 3.7 V', '103450, 2500 mAh')
for n, y in (('+', PP), ('−', PN)):
    pin(BX + BW, y); text(BX + BW - 10, y + 5, n, 15, 'end', weight='bold')
# TP4056
CX, CY, CW = 290, 885, 200
add(f'<rect x="{CX + CW / 2 - 30}" y="{CY - 18}" width="60" height="18" rx="5" fill="#c9c9cf" stroke="{C["ink"]}" stroke-width="1.4"/>')
text(CX + CW / 2, CY - 5, 'USB-C', 10, 'middle')
text(CX + CW / 2 + 38, CY - 5, 'charging', 11, color=C['muted'])
box(CX, CY, CW, 115, 'TP4056', 'USB-C, with protection')
for n, y in (('B+', PP), ('B−', PN)):
    pin(CX, y); text(CX + 10, y + 4, n, 12)
for n, y in (('OUT+', PP), ('OUT−', PN)):
    pin(CX + CW, y); text(CX + CW - 10, y + 4, n, 12, 'end')
wire([(BX + BW, PP), (CX, PP)], C['pwr'])
wire([(BX + BW, PN), (CX, PN)], C['ink'])
# Slide switch (SPDT used as on/off), drawn as the part: body on top, three pins
# below. Middle pin (common) from OUT+, one outer pin to BAT+, the other free.
SB = 560                                   # left edge of the switch body
SPX = {'L': SB + 20, 'M': SB + 60, 'R': SB + 100}
SPY = 915                                  # pin tips
text(SB + 60, 862, 'Power switch (SS-12F15)', 12, 'middle', weight='bold')
add(f'<rect x="{SB}" y="870" width="120" height="28" rx="4" fill="{C["box"]}" stroke="{C["ink"]}" stroke-width="1.6"/>')
for k, lbl in (('L', 'free'), ('M', 'middle'), ('R', 'to BAT+')):
    add(f'<line x1="{SPX[k]}" y1="898" x2="{SPX[k]}" y2="{SPY - 4}" stroke="{C["ink"]}" stroke-width="2"/>')
    pin(SPX[k], SPY)
    text(SPX[k], 888, lbl, 9, 'middle', C['muted'] if k == 'L' else C['ink'])
wire([(CX + CW, PP), (SPX['M'], PP), (SPX['M'], SPY + 4)], C['pwr'])
wire([(SPX['R'], SPY + 4), (SPX['R'], SPY + 8), (SB + 140, SPY + 8), (SB + 140, PP)], C['pwr'])
# XIAO battery pads (on the back of the board)
PX, PW = 760, 160
box(PX, 885, PW, 115, 'XIAO', 'pads on the back')
for n, y in (('BAT+', PP), ('BAT−', PN)):
    pin(PX, y); text(PX + 10, y + 4, n, 12, weight='bold')
wire([(SB + 140, PP), (PX, PP)], C['pwr'])
wire([(CX + CW, PN), (PX, PN)], C['ink'])
text(40, 1024, 'Switch: the middle pin (common) gets OUT+, one outer pin goes to BAT+, the other outer pin stays free. '
     'Off = camera off; the TP4056 still charges.', 11, color=C['muted'])
text(40, 1042, 'Either outer pin works: it only decides which slider position is ON (check with a multimeter). '
     'OUT−, not B−: the protection chip sits between them.', 11, color=C['muted'])

# ---------------- Legend ----------------
lx, ly = 40, 30
text(lx, ly, 'Wiring', 18, weight='bold')
text(lx, ly + 18, '3V3 = XIAO 3V3 pin', 11, color=C['muted'])
text(lx + 118, ly + 18, '⏚ = GND', 11, color=C['muted'])
text(lx + 178, ly + 18, 'NC = not connected', 11, color=C['muted'])
text(480, XB + 28, 'D4: the shutter button and the DS3231 SCL share the pin', 11, color=C['scl'])
text(TX, TP['T_IRQ'] + 46, 'SDO (MISO) must stay unconnected: it would block the SD card', 11, color=C['muted'])

add('</svg>')
open(sys.argv[1], 'w').write('\n'.join(out) + '\n')
