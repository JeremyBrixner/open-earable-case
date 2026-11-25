#!/usr/bin/env python3
"""Build a deterministic SVG overlay; never retouch the source photograph.

Pad positions: hardware/electronics/nordic.kicad_pcb, F.Cu, KiCad mm.
Projection is specific to docs/images/pcb-connectors.jpg (4032 x 3024).
Only nearby copper-pixel centroids refine the photographic alignment.
Requires Pillow and NumPy for analysis, not raster editing.
"""
from pathlib import Path
import base64
import hashlib
import html
import json
import sys
import numpy as np
from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
PHOTO = ROOT / 'docs/images/pcb-connectors.jpg'
OUT = ROOT / 'docs/images/pcb-connections-annotated.svg'
RECORD = ROOT / 'docs/images/pcb-connections-pads.json'
COLORS = {'usb': '#0065b3', 'battery': '#b52025', 'ntc': '#b86000',
          'hall': '#00816f', 'swd': '#76359a'}
# id, text, footprint/pad, net, KiCad x,y, colour, numbered callout x,y
PADS = [
 (1,'VBUS – USB-Eingang','VBUS1/1','VBUS_in',108.8,135.5,'usb',65,550),
 (2,'GND – USB','GND1/1','GND',106.5,135.5,'usb',65,445),
 (3,'D+','D+1/1','D+_in',106.6,132.9,'usb',130,490),
 (4,'D−','D-1/1','D-_in',108.9,132.9,'usb',130,600),
 (5,'CC1','CC1/1','CC1',111.22,132.93,'usb',130,705),
 (6,'CC2','CC2/1','CC2',113.5,132.9,'usb',130,810),
 (7,'BAT+','VBAT1/1','BAT+',118.3,124.8,'battery',690,1060),
 (8,'BAT− / GND','VBATM1/1','GND',118.3,121.4,'battery',835,1060),
 (9,'NTC – R24/1','R24/1','NTC',116.688,129.8,'ntc',130,900),
 (10,'GND – R24/2','R24/2','GND',118.513,129.8,'ntc',130,995),
 (11,'Hall: 3,3 V','Hall_3V1/1','3.3V',102.3,102.95,'hall',1570,132),
 (12,'Hall: GND','Hall_GND1/1','GND',102.3,105.2,'hall',1465,132),
 (13,'Hall: OUT','Hall_OUT1/1','Net-(Hall_OUT1-Pad1)',102.3,107.6,'hall',1350,132),
 (14,'SWDIO','SWDIO1/1','SWDIO',115.8,116.8,'swd',1120,825),
 (15,'SWCLK','SWCLK1/1','SWCLK',118.2,116.8,'swd',1120,960),
 (16,'nRESET (optional)','RESET1/1','nRESET',113.4,116.8,'swd',1120,725),
 (17,'VTref: 3,3 V','3V1/1','3.3V',113.4,135.5,'swd',65,775),
 (18,'GND – J-Link','GND2/1','GND',115.7,135.5,'swd',65,875),
]

def build(clean=False):
    raw = PHOTO.read_bytes()
    photo = np.asarray(Image.open(PHOTO)).astype(float)
    assert photo.shape[:2] == (3024,4032), 'Unexpected original photograph'
    # Board edges on original photograph. Photo x reverses CAD y;
    # photo y follows CAD x (board is rotated, not mirrored).
    def project(x,y):
        px = 1130 + (136.8-y)/36.8*1705
        py = 1086 + (x-100.4)/19.8*911
        xi,yi=round(px),round(py)
        yy,xx=np.mgrid[yi-25:yi+26,xi-25:xi+26]
        patch=photo[yi-25:yi+26,xi-25:xi+26]
        r,g,b=patch[:,:,0],patch[:,:,1],patch[:,:,2]
        mask=((xx-px)**2+(yy-py)**2<22**2)&(r>90)&(g>80)&(b>65)&(r>g*.83)
        if mask.sum()>60:
            px=float(xx[mask].mean());py=float(yy[mask].mean())
        return px,py
    scale=1680/1900
    def on_page(px,py):return 160+(px-1100)*scale,160+(py-1040)*scale
    width,height=(1800,1300) if clean else (2000,1570)
    svg=[f'<svg xmlns="http://www.w3.org/2000/svg" xmlns:xlink="http://www.w3.org/1999/xlink" width="{width}" height="{height}" viewBox="0 0 {width} {height}">',
         f'<rect width="{width}" height="{height}" fill="white"/>',
         '<g font-family="Arial, Helvetica, sans-serif" fill="#111111">',
         f'<text x="{width/2}" y="70" text-anchor="middle" font-size="54" font-weight="bold">Anschlüsse der Case-Platine</text>']
    if clean:
        svg.append('<g transform="translate(220 45) scale(.70)">')
    else:
        svg.append('<text x="1000" y="108" text-anchor="middle" font-size="23">Originalfoto · Stecker- und Padseite · Zuordnung nach KiCad-Netzen</text>')
    svg.extend([
         '<svg x="160" y="160" width="1680" height="920" viewBox="1100 1040 1900 1040" preserveAspectRatio="xMinYMin meet">',
         '<defs><clipPath id="board-outline"><path d="M1131 1086 L2835 1086 L2835 1342 L2965 1342 L2965 1758 L2835 1758 L2835 1999 L1125 1999 Z"/></clipPath><filter id="board-shadow" x="-10%" y="-10%" width="120%" height="120%"><feDropShadow dx="0" dy="8" stdDeviation="6" flood-opacity=".18"/></filter></defs>'])
    if clean: svg.append('<g filter="url(#board-shadow)">')
    clip=' clip-path="url(#board-outline)"' if clean else ''
    svg.append(f'<image width="4032" height="3024"{clip} xlink:href="data:image/jpeg;base64,{base64.b64encode(raw).decode()}"/>')
    if clean: svg.append('</g>')
    svg.append('</svg>')
    records=[]
    for n,label,ref,net,x,y,group,bx,by in PADS:
        px,py=project(x,y)
        # Visually checked centres of dark solder surfaces: a brightness
        # centroid drifts toward the upper silkscreen rather than the pad.
        if n == 16: px,py = 2058,1697
        if n == 18: px,py = 1189,1805
        sx,sy=on_page(px,py);color=COLORS[group]
        # Precise rings stay outside the soldering surface. Number badges are
        # a separate vector layer; the JPEG bytes embedded above are unchanged.
        svg.extend([f'<path d="M {bx},{by} L {sx:.2f},{sy:.2f}" stroke="white" stroke-width="7" fill="none"/>',
                    f'<path d="M {bx},{by} L {sx:.2f},{sy:.2f}" stroke="{color}" stroke-width="3" fill="none"/>',
                    f'<circle cx="{sx:.2f}" cy="{sy:.2f}" r="26" stroke="white" stroke-width="7" fill="none"/>',
                    f'<circle cx="{sx:.2f}" cy="{sy:.2f}" r="26" stroke="{color}" stroke-width="3.5" fill="none"/>',
                    f'<circle cx="{bx}" cy="{by}" r="23" fill="white" stroke="{color}" stroke-width="3"/>',
                    f'<text x="{bx}" y="{by+9}" text-anchor="middle" font-size="25" font-weight="bold">{n}</text>'])
        if n in (1,2) and not clean:
            name = 'VBUS' if n == 1 else 'GND'
            svg.append(f'<text x="{bx}" y="{by-34}" text-anchor="middle" font-size="23" fill="{color}" font-weight="bold">{name}</text>')
        records.append(dict(id=n,label=label,reference=ref,net=net,cad_mm=[x,y],photo_px=[round(px,2),round(py,2)]))
    if clean: svg.append('</g>')
    groups=[('USB (1–6)','usb',[1,2,3,4,5,6]),('Akku / NTC (7–10)','battery',[7,8,9,10]),('Hall-Sensor (11–13)','hall',[11,12,13]),('SWD / J-Link (14–18)','swd',[14,15,16,17,18])]
    for col,(title,group,ids) in enumerate(groups):
        lx=35+col*440 if clean else 55+col*490
        ly=855 if clean else 1140
        if clean and col:
            svg.append(f'<path d="M{lx-20} {ly-30} V{ly+295}" stroke="#c4c8ca" stroke-width="2"/>')
        svg.append(f'<text x="{lx}" y="{ly}" font-size="27" fill="{COLORS[group]}" font-weight="bold">{title}</text>')
        for row,n in enumerate(ids):
            p=next(p for p in PADS if p[0]==n);cy=ly+45+row*42
            svg.extend([f'<circle cx="{lx+16}" cy="{cy-7}" r="17" fill="white" stroke="{COLORS[p[6]]}" stroke-width="2.5"/>',
                        f'<text x="{lx+16}" y="{cy}" text-anchor="middle" font-size="21" font-weight="bold">{n}</text>',
                        f'<text x="{lx+45}" y="{cy}" font-size="24">{html.escape(p[1])}</text>'])
    foot=1212 if clean else 1485
    svg.extend([f'<text x="35" y="{foot}" font-size="23">VTref ist eine Spannungsreferenz, keine Versorgung. NTC ersetzt R24.</text>',
                f'<text x="35" y="{foot+38}" font-size="23">Vor Lötarbeiten Akku, USB und J-Link trennen. Signalnamen sind keine J-Link-Steckernummern.</text>',
                '</g></svg>'])
    out=OUT.with_name('pcb-connections-annotated-clean.svg') if clean else OUT
    out.write_text('\n'.join(svg)+'\n')
    RECORD.write_text(json.dumps({'source_photo':'pcb-connectors.jpg','photo_sha256':hashlib.sha256(raw).hexdigest(),'layout':'hardware/electronics/nordic.kicad_pcb','pads':records},indent=2,ensure_ascii=False)+'\n')
    print(out)
    for p in records:print(p['id'],p['reference'],p['net'],p['photo_px'])

if __name__=='__main__':build(clean='--clean' in sys.argv)
