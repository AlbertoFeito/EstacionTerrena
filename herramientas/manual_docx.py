#!/usr/bin/env python3
# Pasa docs/MANUAL.html a una lista de bloques en JSON (titulos, parrafos,
# listas, imagenes con su tamano, tablas, recuadros de nota) para que
# manual_docx.js arme el .docx. Solo entiende el HTML del manual, no HTML en
# general: es para no escribir el manual dos veces.
#
# Uso: python3 herramientas/manual_docx.py docs/MANUAL.html > bloques.json
import json
import sys
from pathlib import Path

from bs4 import BeautifulSoup, NavigableString, Tag
from PIL import Image

COLORES = {"verde": "2E8B57", "ambar": "C27C0E", "rojo": "C0392B", "gris": "777777"}
# Ancho maximo de cada clase de figura, en pixeles a 96 ppp (el ancho util de
# A4 con margenes de 2 cm son unos 640).
ANCHOS = {"peq": 300, "med": 480}
ANCHO_UTIL = 640


# Trozos de texto con formato de un elemento: negrita, cursiva, codigo,
# tecla y color, heredados hacia dentro.
def trozos(nodo, fmt=None):
    fmt = dict(fmt or {})
    salida = []
    for hijo in nodo.children:
        if isinstance(hijo, NavigableString):
            texto = " ".join(str(hijo).split())
            if str(hijo)[:1].isspace() and texto:
                texto = " " + texto
            if str(hijo)[-1:].isspace() and texto and not texto.endswith(" "):
                texto += " "
            if not texto and str(hijo).strip() == "" and len(str(hijo)) > 0:
                texto = " "
            if texto:
                salida.append(dict(fmt, text=texto))
            continue
        if not isinstance(hijo, Tag) or hijo.name in ("ul", "ol", "figure", "table", "div", "pre"):
            continue
        f = dict(fmt)
        if hijo.name == "b":
            f["b"] = True
        elif hijo.name == "i":
            f["i"] = True
        elif hijo.name == "code":
            f["code"] = True
        elif hijo.name == "kbd":
            f["kbd"] = True
        elif hijo.name == "span":
            clases = hijo.get("class", [])
            if "num" in clases:
                f.update(b=True, color="B7791F")
            for c in clases:
                if c in COLORES:
                    f.update(color=COLORES[c], b=True)
        elif hijo.name == "td" or hijo.name == "th":
            pass
        salida += trozos(hijo, f)
    # Sin espacios dobles ni al principio y al final.
    limpio = []
    for t in salida:
        if limpio and limpio[-1]["text"].endswith(" ") and t["text"].startswith(" "):
            t = dict(t, text=t["text"].lstrip())
        if t["text"]:
            limpio.append(t)
    if limpio:
        limpio[0]["text"] = limpio[0]["text"].lstrip()
        limpio[-1]["text"] = limpio[-1]["text"].rstrip()
    return [t for t in limpio if t["text"]]


# Lista (ul/ol) con sus sublistas.
def lista(nodo):
    items = []
    for li in nodo.find_all("li", recursive=False):
        sub = [lista(s) for s in li.find_all(["ul", "ol"], recursive=False)]
        items.append({"runs": trozos(li), "sub": sub})
    return {"t": "list", "ordered": nodo.name == "ol", "items": items}


# Figura: imagen con su ancho en pantalla y su pie.
def figura(nodo, base, maximo=None):
    img = nodo.find("img")
    ruta = base / img["src"]
    ancho, alto = Image.open(ruta).size
    clases = nodo.get("class", [])
    tope = maximo or ANCHO_UTIL
    for c in clases:
        tope = min(tope, ANCHOS.get(c, tope))
    w = min(ancho, tope)
    pie = nodo.find("figcaption")
    return {"t": "img", "src": str(ruta), "type": ruta.suffix.lstrip(".").replace("jpg", "jpg"),
            "w": w, "h": round(alto * w / ancho), "caption": trozos(pie) if pie else []}


# Tabla: filas de celdas, la primera de cabecera si es de th.
def tabla(nodo):
    filas = []
    for tr in nodo.find_all("tr"):
        filas.append([trozos(c) for c in tr.find_all(["th", "td"])])
    return {"t": "table", "rows": filas, "header": bool(nodo.find("th"))}


# Recorre los hijos de un contenedor y devuelve sus bloques.
def bloques(nodo, base, en_menus=False):
    salida = []
    for hijo in nodo.children:
        if not isinstance(hijo, Tag):
            continue
        n = hijo.name
        clases = hijo.get("class", [])
        if n in ("h1", "h2", "h3", "h4"):
            salida.append({"t": n, "runs": trozos(hijo), "nueva_pagina": n == "h2" and "sin-salto" not in clases})
        elif n == "p":
            salida.append({"t": "p", "runs": trozos(hijo), "sub": "sub" in clases})
        elif n in ("ul", "ol"):
            if "indice" in clases:
                continue   # el indice lo pone Word (campo TOC)
            salida.append(lista(hijo))
        elif n == "figure":
            salida.append(figura(hijo, base, 300 if en_menus else None))
        elif n == "table":
            salida.append(tabla(hijo))
        elif n == "pre":
            salida.append({"t": "pre", "lines": hijo.get_text().split("\n")})
        elif n == "div":
            caja = next((c for c in ("nota", "aviso", "truco") if c in clases), None)
            if caja:
                salida.append({"t": "box", "kind": caja, "blocks": bloques_caja(hijo)})
            elif "portada" in clases:
                salida.append({"t": "portada", "blocks": bloques(hijo, base)})
            else:
                salida += bloques(hijo, base, en_menus or "menus" in clases)
    return salida


# Un recuadro de nota: su texto como parrafo (y lo que lleve dentro).
def bloques_caja(nodo):
    return [{"t": "p", "runs": trozos(nodo)}]


def main():
    html = Path(sys.argv[1])
    sopa = BeautifulSoup(html.read_text(encoding="utf-8"), "html.parser")
    json.dump(bloques(sopa.find("main"), html.parent), sys.stdout, ensure_ascii=False, indent=1)


if __name__ == "__main__":
    main()
