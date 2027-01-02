#!/usr/bin/env python3
"""Berceau imprimable de la carte AcerFlow pour tuyau de PVC 2 pouces.

Usage : pip install cadquery && python support_pvc.py
Montage vertical : J1/J2/J8 en bas, module en haut. Le pied repose au fond du
cap du bas, le fil du A02 sort par ce cap, l'antenne est sur le cap du haut.

Repere : X = axe du tuyau, vers le haut (0 = bord de la carte cote J1/J2/J8),
Y = largeur (USB-C cote Y negatif), Z = hauteur (0 = centre du tuyau).
Dimensions en mm.
"""
import math
from pathlib import Path

import cadquery as cq

# --- Reglages -------------------------------------------------------------
D_EXT = 50.8        # diametre du support. Tuyau Sch 40 : int. 52.5 nominal
EP_PAROI = 3.0      # epaisseur des parois courbes
EP_FOND = 2.4
H_PIED = 35.0       # espace sous le support : presse-etoupe et boucle du cable
H_ENTRETOISE = 6.5  # sous la carte (pattes du module : 4.5)
D_AVANT_TROU = 1.7  # vis M2 autotaraudeuse dans le plastique
D_BOSSAGE = 5.5

# --- Carte (acer-flow.kicad_pcb, v1.0) ------------------------------------
PCB_L, PCB_W = 128.15, 36.0
KX, KY = 77.3, 98.2  # bord gauche et axe de la carte dans KiCad
TROUS = [(89.55, 82.55), (89.50, 113.80), (165.35, 82.58), (165.41, 113.83)]
# Simples appuis : sous les JST, les piles et le module
APPUIS = [(85.0, 98.2), (116.0, 98.2), (201.0, 90.0), (201.0, 106.4)]
USB_X = 152.37

# --- Geometrie deduite ----------------------------------------------------
R = D_EXT / 2
RI = R - EP_PAROI
X0, X1 = -14.0 - H_PIED, 137.0                       # l'antenne finit a X = 134.4
Z_FOND = -R * math.sin(math.radians(45))    # meplat : surplomb <= 45 degres
Z_PCB = Z_FOND + EP_FOND + H_ENTRETOISE     # dessous de la carte
Z_HAUT = R * math.sin(math.radians(33))
ARCEAU_MILIEU = (45, 55)
ARCEAUX = [(X0, X0 + 10), (-14, -4), ARCEAU_MILIEU, (X1 - 10, X1)]
PASSAGE = PCB_W / 2 + 0.6                   # la carte se pose par le haut


def k(p):
    """Coordonnees KiCad vers repere du support."""
    return p[0] - KX, KY - p[1]


def boite(x0, x1, y0, y1, z0, z1):
    return cq.Workplane("XY").box(x1 - x0, y1 - y0, z1 - z0, centered=False).translate((x0, y0, z0))


def cyl_x(r, x0, x1):
    return cq.Workplane("YZ").circle(r).extrude(x1 - x0).translate((x0, 0, 0))


def cyl_z(p, d, z0, z1):
    return cq.Workplane("XY").circle(d / 2).extrude(z1 - z0).translate((p[0], p[1], z0))


def support():
    plein = cyl_x(R, X0, X1).faces("<X or >X").chamfer(1.0)
    coque = plein.cut(cyl_x(RI, X0 - 1, X1 + 1))
    # Fond plat et parois basses sur toute la longueur
    s = coque.intersect(boite(X0, X1, -R, R, Z_FOND, Z_PCB - 1))
    s = s.union(plein.intersect(boite(X0, X1, -R, R, Z_FOND, Z_FOND + EP_FOND)))
    # Arceaux de centrage
    for a, b in ARCEAUX:
        s = s.union(coque.intersect(boite(a, b, -R, R, Z_FOND, Z_HAUT)))
    s = s.cut(boite(X0 - 1, X1 + 1, -PASSAGE, PASSAGE, Z_PCB - 1, R))
    # Echancrure pour la fiche USB-C
    xu = USB_X - KX
    s = s.cut(boite(xu - 9, xu + 9, -R - 1, -PCB_W / 2 + 3, Z_PCB - 4, R))
    # Entretoises vissees et appuis
    z_int = Z_FOND + EP_FOND
    for t in TROUS:
        s = s.union(cyl_z(k(t), D_BOSSAGE, z_int - 0.5, Z_PCB))
        s = s.cut(cyl_z(k(t), D_AVANT_TROU, Z_FOND + 1, Z_PCB + 1))
    for t in APPUIS:
        s = s.union(cyl_z(k(t), D_BOSSAGE, z_int - 0.5, Z_PCB))
    # Fentes d'attache-cable (cables des capteurs) et trous de cordelette
    for y in (-10, 0, 10):
        for dy in (-3.5, 3.5):
            s = s.cut(boite(-10, -6, y + dy - 0.9, y + dy + 0.9, Z_FOND - 1, z_int + 1))
    # En haut : cordelette de retrait et attaches du coaxial d'antenne
    s = s.cut(cyl_z((X1 - 4, 0), 4, Z_FOND - 1, z_int + 1))
    for y in (-10, 10):
        for dy in (-3.5, 3.5):
            s = s.cut(boite(X1 - 6.5, X1 - 2.5, y + dy - 0.9, y + dy + 0.9, Z_FOND - 1, z_int + 1))
    # Drainage de la condensation
    for x in (-30, 25, 60, 100):
        s = s.cut(boite(x - 8, x + 8, -2, 2, Z_FOND - 1, z_int + 1))
    return s


def gabarit():
    """Tranche de 10 mm pour verifier l'ajustement avant la piece complete."""
    a, b = ARCEAU_MILIEU
    return support().intersect(boite(a, b, -R, R, -R, R))


if __name__ == "__main__":
    ici = Path(__file__).resolve().parent
    for nom, piece in (("support_pvc_2po", support()), ("gabarit_ajustement", gabarit())):
        assert piece.solids().size() == 1, f"{nom} : piece en plusieurs morceaux"
        a_plat = piece.translate((0, 0, -Z_FOND))
        cq.exporters.export(a_plat, str(ici / f"{nom}.stl"), tolerance=0.03, angularTolerance=0.1)
        if nom.startswith("support"):
            cq.exporters.export(a_plat, str(ici / f"{nom}.step"))
        bb = a_plat.val().BoundingBox()
        print(f"{nom} : {bb.xlen:.1f} x {bb.ylen:.1f} x {bb.zlen:.1f} mm, {piece.val().Volume()/1000:.1f} cm3")
