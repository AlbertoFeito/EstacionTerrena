// Arma "docs/Manual de usuario EstacionTerrena.docx" con los bloques que saca
// manual_docx.py de docs/MANUAL.html. Usa los estilos de Word (Titulo 1, 2 y
// 3, Descripcion, listas con numeracion propia) para que el documento se
// pueda seguir editando en Word: el indice es un campo que Word actualiza.
//
// Uso: python3 herramientas/manual_docx.py docs/MANUAL.html > bloques.json
//      node herramientas/manual_docx.js bloques.json "docs/Manual de usuario EstacionTerrena.docx"
const fs = require("fs");
const path = require("path");
const {
  Document, Packer, Paragraph, TextRun, ImageRun, Table, TableRow, TableCell, WidthType,
  BorderStyle, ShadingType, AlignmentType, HeadingLevel, LevelFormat, TableOfContents,
  Footer, PageNumber, PageBreak, LineRuleType,
} = require("docx");

const [, , entrada, salida] = process.argv;
const bloques = JSON.parse(fs.readFileSync(entrada, "utf8"));

const FUENTE = "Calibri";
const MONO = "Consolas";
const ACENTO = "1F6FEB";
const TINTA = "1C2430";
const SUAVE = "5A6675";
const LINEA = "D8DEE6";
const ANCHO_UTIL = 9638;          // A4 (11906) menos 2 cm a cada lado, en DXA
const CAJAS = { nota: ["EEF5FF", ACENTO], aviso: ["FFF4E5", "C27C0E"], truco: ["EAF7EF", "2E8B57"] };

let figura = 0;          // numero de figura
let instanciaLista = 0;  // cada lista numerada empieza en 1

// Trozos con formato -> TextRun.
function runs(trozos, extra = {}) {
  return trozos.map((t) => new TextRun({
    text: t.text,
    bold: t.b || extra.bold,
    italics: t.i || extra.italics,
    color: t.color || extra.color,
    font: t.code || t.kbd ? MONO : undefined,
    size: t.code || t.kbd ? 19 : extra.size,
    shading: t.kbd ? { type: ShadingType.CLEAR, color: "auto", fill: "ECEFF3" } : undefined,
  }));
}

// Lista (con sus sublistas) -> parrafos con numeracion o vinetas.
function lista(b, nivel = 0, instancia = null) {
  const inst = b.ordered ? (instancia ?? ++instanciaLista) : 0;
  const out = [];
  for (const it of b.items) {
    out.push(new Paragraph({
      children: runs(it.runs),
      numbering: b.ordered ? { reference: "pasos", level: nivel, instance: inst }
                           : { reference: "vinetas", level: nivel },
      spacing: { after: 60 },
    }));
    for (const s of it.sub)
      out.push(...lista(s, nivel + 1));
  }
  return out;
}

// Imagen centrada y su pie numerado.
function imagen(b) {
  figura += 1;
  const out = [new Paragraph({
    alignment: AlignmentType.CENTER,
    keepNext: true,
    spacing: { before: 120, after: 60 },
    children: [new ImageRun({
      type: b.type === "jpeg" ? "jpg" : b.type,
      data: fs.readFileSync(b.src),
      transformation: { width: b.w, height: b.h },
      altText: { title: `Figura ${figura}`, description: b.caption.map((t) => t.text).join(""), name: path.basename(b.src) },
    })],
  })];
  out.push(new Paragraph({
    style: "Caption",
    alignment: AlignmentType.CENTER,
    children: [new TextRun({ text: `Figura ${figura}. `, bold: true }), ...runs(b.caption)],
  }));
  return out;
}

// Tabla con cabecera sombreada; anchos segun lo que ocupa cada columna.
function tabla(b) {
  const nCol = Math.max(...b.rows.map((r) => r.length));
  const largo = Array(nCol).fill(4);
  for (const fila of b.rows)
    fila.forEach((c, i) => {
      const n = c.map((t) => t.text).join("").length;
      largo[i] = Math.max(largo[i], Math.min(n, 60));
    });
  const suma = largo.reduce((a, x) => a + x, 0);
  const anchos = largo.map((x) => Math.round((ANCHO_UTIL * x) / suma));
  anchos[nCol - 1] += ANCHO_UTIL - anchos.reduce((a, x) => a + x, 0);
  const borde = { style: BorderStyle.SINGLE, size: 4, color: LINEA };
  const bordes = { top: borde, bottom: borde, left: borde, right: borde };
  const filas = b.rows.map((fila, f) => new TableRow({
    tableHeader: b.header && f === 0,
    cantSplit: true,
    children: anchos.map((w, i) => new TableCell({
      width: { size: w, type: WidthType.DXA },
      borders: bordes,
      margins: { top: 60, bottom: 60, left: 100, right: 100 },
      shading: b.header && f === 0 ? { type: ShadingType.CLEAR, color: "auto", fill: "F4F7FA" } : undefined,
      children: [new Paragraph({ children: runs(fila[i] || [], { bold: b.header && f === 0, size: 20 }) })],
    })),
  }));
  return [new Table({ width: { size: ANCHO_UTIL, type: WidthType.DXA }, columnWidths: anchos, rows: filas }),
          new Paragraph({ spacing: { after: 60 }, children: [] })];
}

// Recuadro de nota: parrafo con fondo y raya a la izquierda (se edita como
// texto normal).
function caja(b) {
  const [fondo, raya] = CAJAS[b.kind];
  return b.blocks.map((p) => new Paragraph({
    children: runs(p.runs),
    shading: { type: ShadingType.CLEAR, color: "auto", fill: fondo },
    border: { left: { style: BorderStyle.SINGLE, size: 24, color: raya, space: 8 } },
    indent: { left: 160, right: 160 },
    spacing: { before: 120, after: 160 },
  }));
}

// Portada al estilo del manual anterior (CID MECATRONICS) con la vista general.
function portada(b) {
  const lineaCentrada = (text, opts) => new Paragraph({
    alignment: AlignmentType.CENTER, spacing: { after: 120 },
    children: [new TextRun({ text, ...opts })],
  });
  const sub = b.blocks.find((x) => x.t === "p");
  const general = bloques.flatMap((x) => (x.t === "img" ? [x] : [])).find((x) => x.src.includes("00_general"));
  const out = [
    new Paragraph({ spacing: { before: 1200 }, children: [] }),
    lineaCentrada("MANUAL DEL USUARIO", { bold: true, size: 44, color: TINTA }),
    lineaCentrada("ESTACIÓN DE CONTROL TERRESTRE", { bold: true, size: 32, color: ACENTO }),
    lineaCentrada("EstacionTerrena · ECT v1.2", { size: 26, color: SUAVE }),
    new Paragraph({ spacing: { after: 360 }, children: [] }),
  ];
  if (general)
    out.push(new Paragraph({
      alignment: AlignmentType.CENTER, spacing: { after: 360 },
      children: [new ImageRun({ type: "jpg", data: fs.readFileSync(general.src),
        transformation: { width: 560, height: Math.round((general.h * 560) / general.w) },
        altText: { title: "Portada", description: "Vista general de la estación", name: "portada" } })],
    }));
  if (sub)
    out.push(new Paragraph({ alignment: AlignmentType.CENTER, spacing: { after: 600 },
      children: runs(sub.runs, { color: SUAVE }) }));
  out.push(lineaCentrada("CID MECATRONICS", { bold: true, size: 24, color: TINTA }));
  out.push(lineaCentrada(String(new Date().getFullYear()), { size: 24, color: SUAVE }));
  // Indice en su pagina: campo TOC que Word rellena al abrir (o con F9).
  out.push(new Paragraph({ children: [new PageBreak()] }));
  out.push(new Paragraph({ style: "TituloIndice", children: [new TextRun("Índice")] }));
  out.push(new TableOfContents("Índice", { hyperlink: true, headingStyleRange: "1-2" }));
  return out;
}

// Todos los bloques en orden.
const hijos = [];
for (const b of bloques) {
  switch (b.t) {
    case "portada": hijos.push(...portada(b)); break;
    case "h2": hijos.push(new Paragraph({ heading: HeadingLevel.HEADING_1, pageBreakBefore: true, children: runs(b.runs) })); break;
    case "h3": hijos.push(new Paragraph({ heading: HeadingLevel.HEADING_2, children: runs(b.runs) })); break;
    case "h4": hijos.push(new Paragraph({ heading: HeadingLevel.HEADING_3, children: runs(b.runs) })); break;
    case "p": hijos.push(new Paragraph({ children: runs(b.runs), spacing: { after: 120 } })); break;
    case "list": hijos.push(...lista(b)); break;
    case "img": hijos.push(...imagen(b)); break;
    case "table": hijos.push(...tabla(b)); break;
    case "box": hijos.push(...caja(b)); break;
    case "pre":
      for (const l of b.lines.filter((x, i, a) => x.trim() || (i > 0 && i < a.length - 1)))
        hijos.push(new Paragraph({ spacing: { after: 0 }, shading: { type: ShadingType.CLEAR, color: "auto", fill: "F4F7FA" },
          children: [new TextRun({ text: l, font: MONO, size: 18 })] }));
      hijos.push(new Paragraph({ spacing: { after: 120 }, children: [] }));
      break;
    default: break;
  }
}

// Niveles de numeracion: 1., a., i. y vinetas por nivel.
const niveles = (formatos) => formatos.map(([format, text], level) => ({
  level, format, text, alignment: AlignmentType.LEFT,
  style: { paragraph: { indent: { left: 400 + level * 360, hanging: 300 } } },
}));

const doc = new Document({
  creator: "EstacionTerrena",
  title: "Manual de usuario — EstacionTerrena",
  description: "Manual de usuario por módulos y acciones",
  features: { updateFields: true },
  styles: {
    // El interlineado va en el estilo Normal y no en el valor por defecto del
    // documento: ahi docx-js pierde el lineRule y LibreOffice lo toma como
    // "exacto", que recorta las imagenes a una linea de alto.
    default: { document: { run: { font: FUENTE, size: 22, color: TINTA } } },
    paragraphStyles: [
      { id: "Normal", name: "Normal", quickFormat: true,
        run: { font: FUENTE, size: 22, color: TINTA },
        paragraph: { spacing: { line: 276, lineRule: LineRuleType.AUTO } } },
      { id: "Heading1", name: "Heading 1", basedOn: "Normal", next: "Normal", quickFormat: true,
        run: { font: FUENTE, size: 34, bold: true, color: TINTA },
        paragraph: { spacing: { before: 0, after: 200 }, keepNext: true, outlineLevel: 0,
          border: { bottom: { style: BorderStyle.SINGLE, size: 18, color: ACENTO, space: 4 } } } },
      { id: "Heading2", name: "Heading 2", basedOn: "Normal", next: "Normal", quickFormat: true,
        run: { font: FUENTE, size: 27, bold: true, color: TINTA },
        paragraph: { spacing: { before: 320, after: 120 }, keepNext: true, outlineLevel: 1 } },
      { id: "Heading3", name: "Heading 3", basedOn: "Normal", next: "Normal", quickFormat: true,
        run: { font: FUENTE, size: 22, bold: true, color: SUAVE, allCaps: true },
        paragraph: { spacing: { before: 240, after: 80 }, keepNext: true, outlineLevel: 2 } },
      { id: "Caption", name: "Caption", basedOn: "Normal", next: "Normal", quickFormat: true,
        run: { font: FUENTE, size: 18, italics: true, color: SUAVE },
        paragraph: { spacing: { before: 0, after: 200 } } },
      { id: "TituloIndice", name: "Título del índice", basedOn: "Normal", next: "Normal",
        run: { font: FUENTE, size: 34, bold: true, color: TINTA },
        paragraph: { spacing: { before: 0, after: 240 } } },
    ],
  },
  numbering: {
    config: [
      { reference: "pasos", levels: niveles([[LevelFormat.DECIMAL, "%1."], [LevelFormat.LOWER_LETTER, "%2."], [LevelFormat.LOWER_ROMAN, "%3."]]) },
      { reference: "vinetas", levels: niveles([[LevelFormat.BULLET, "•"], [LevelFormat.BULLET, "–"], [LevelFormat.BULLET, "·"]]) },
    ],
  },
  sections: [{
    properties: { page: { size: { width: 11906, height: 16838 }, margin: { top: 1134, bottom: 1134, left: 1134, right: 1134 } } },
    footers: {
      default: new Footer({ children: [new Paragraph({ alignment: AlignmentType.RIGHT, children: [
        new TextRun({ text: "EstacionTerrena — Manual de usuario · página ", size: 16, color: SUAVE }),
        new TextRun({ children: [PageNumber.CURRENT], size: 16, color: SUAVE }),
      ] })] }),
    },
    children: hijos,
  }],
});

Packer.toBuffer(doc).then((buf) => {
  fs.writeFileSync(salida, buf);
  console.log(`${salida}: ${figura} figuras, ${(buf.length / 1048576).toFixed(1)} MB`);
});
