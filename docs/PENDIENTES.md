# Pendientes

Lo que queda por hacer, con lo que ya se sabe para no repetir el análisis. Al
hacer una, se borra de aquí y se cuenta en `BITACORA.md`.

## Preguntas para quien programa el autopiloto

- Qué hace en **Circular** (el simulador da vueltas de 300 m sobre el punto al
  que iba). Al terminar la misión **Puntos** vuelve a casa y da vueltas (lo
  decidió el usuario, §6); confirmar que el autopiloto hace lo mismo.
- Qué significa **Distancia de encuentro** (DistEnc): el simulador no la usa.
- En el **cuadróptero**, la estación pasa al mapa el rumbo actual y el deseado
  cambiados (como la librería antigua, §27). ¿Es a propósito o un error?
- Si hay una trama en la que el dron devuelve el plan (`newPlanificacionReceived`
  existe en la estación, pero nada la emite).
- **Qué altura espera el autopiloto en `z`** de cada punto del plan: la estación
  manda la altura sobre el nivel del mar (§31) y el simulador no tiene terreno
  (trata el suelo como 0). Si espera altura sobre el terreno o sobre el punto
  de despegue, hay que convertirla al armar la trama, no en la ruta.
- **Distancia máxima entre puntos** del ala fija: los datos de «Ala Fija
  Standard» dicen 500 m, y con 10 puntos eso limita la ruta a 4.500 m (§34).
  ¿Es un límite real del autopiloto (alcance de la radio, guiado) o un valor
  por defecto? Si el dron admite más, basta con subirlo en sus datos.
- La columna **Radio** de cada punto de la ruta no se manda: la trama del plan
  (`sPUNTOXYZ`) no la lleva (`parametro_00..02` van a 0) y el acercamiento es el
  radio de Mandos, uno para todos. ¿El autopiloto usa algún radio por punto? Si
  no, la columna sobra (§30: ya no se revisa).
- **En qué metros mide el autopiloto la distancia entre puntos** (la mínima
  y la máxima del dron): la estación mide sobre el terreno, pero el plan va en
  metros Mercator, que en Cuba son un ~9 % más largos (1/cos 23°). Si el
  autopiloto mide en Mercator, una ruta de tramos de 480 m le parecerá de 520.
  (Visto al hacer §39.)
- **Pérdida de enlace**: cómo la detecta el autopiloto. La estación solo
  manda algo cuando el operador envía mandos o una ruta (no hay una trama
  periódica de «sigo aquí»), así que tiene que ser por la radio o por tiempo
  sin recibir. Y qué devuelve en la telemetría mientras vuelve a casa sin
  enlace (el simulador sigue diciendo el régimen y la misión de antes), y si
  sale de ahí con unos mandos nuevos, como hace el simulador (§11).

## Rutas

- En **Repetir misión** el dron vuelve de P10 a P1 y empieza otra vez: la
  revisión (§30) no mira ese tramo de cierre ni los giros en P10 y P1. Se puede
  añadir cuando se sepa qué hace el autopiloto al acabar cada vuelta.
- La revisión supone que el dron gira al llegar al punto. Con el radio de
  acercamiento de Mandos empieza antes; si se le pasa ese radio, el aviso de
  giro cerrado sería más justo.

- **Proponer ruta** (§33; afinado, zonas a evitar y protocolo en §39), lo que queda:
  - una búsqueda por toda la rejilla (A*, con el rumbo si hace falta el radio de
    giro) para desvíos grandes que no caben en el pasillo;
  - las capas fijas del paquete como zonas a evitar: hoy solo cuentan los
    polígonos que dibuja el operador. Falta decidir cuáles del paquete son
    zonas prohibidas (no todas lo son: aguas, corredores...);
  - ajustar los pesos de las tres prioridades con vuelos reales.
- **Borrar u ocultar los polígonos dibujados** (visto al hacer el manual, §40):
  se guardan solos (§37) y Proponer ruta los evita (§39), pero la estación no
  tiene herramienta de editar ni la capa «Dibujos» sale en el panel de capas, así
  que un polígono puesto por error se queda para siempre. libmapa ya lo sabe
  hacer (herramienta de editar + Supr); falta exponerlo en MapaMision y en la
  barra, y quizá la capa en el panel para ocultarla.

## Fase 2: mejora del código (por orden)

1. ~~Orden del repo~~: hecho en §12.
2. ~~Fallos vistos~~: hechos en §13.
3. ~~Protocolo en un módulo aparte con tests~~: hecho en §4 (`Protocolo/Tramas`).
4. ~~Partir las clases grandes~~: `CControladora` (UI, menús, protocolo,
   gráficas y BD en una) y `Widget_Puntos` (unas 3.900 líneas). Hecho:
   - ~~Telemetría~~: sacada en §27 (`Protocolo/Telemetria` y `VistaTelemetria`;
     con ella se fue el vector de índices `m_ParametrosValues`).
   - ~~Menús y paneles de `CControladora`~~: sacados en §36 (`Ventana/MenusEstacion`,
     `PanelesMapa` y `BarraEstado`).
   - ~~`Widget_Puntos`~~: partido en §28 (`Planificacion/RoutePlanner`,
     `ModeloRuta` y `CaracteristicasDron`).
5. ~~Código muerto~~: quitado en §17 (`Reporte/` se queda: lo usa «Imprimir»).
6. ~~Rendimiento~~: los `appendLogMessage` de cada trama, quitados en §13.
