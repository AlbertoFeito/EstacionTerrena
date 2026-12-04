#include "MenusEstacion.h"

#include "Ci_Principal.h"
#include "Iconos/Iconos.h"
#include "Mapa/MapaMision.h"
#include "PanelesMapa.h"
#include "Widgets/PanelVuelo.h"
#include "Widgets/Widget_Graficas.h"
#include "Widgets/Widget_Puntos.h"

#include <QAction>
#include <QActionGroup>
#include <QApplication>
#include <QMenuBar>
#include <QSqlQuery>
#include <QStatusBar>
#include <QMessageBox>
#include <QPushButton>
#include <QToolBar>
#include <logger/LogHandler.h>

// Crea las acciones, los menus y la barra de herramientas, los llena con lo
// que hay (capas del paquete, rutas guardadas) y los engancha al mapa, al
// panel de rutas y a los paneles.
MenusEstacion::MenusEstacion(Ci_Principal *ventana, MapaMision *mapa, Widget_Puntos *puntos, PanelVuelo *panelVuelo,
                             Widget_Graficas *graficas, PanelesMapa *paneles, QObject *padre)
    : QObject(padre), m_ventana(ventana), m_mapa(mapa), m_puntos(puntos), m_panelVuelo(panelVuelo),
      m_graficas(graficas), m_paneles(paneles)
{
    crearAcciones ();
    crearMenus ();
    crearBarraHerramientas ();
    conectarMapa ();
    conectarRutas ();
    actualizarMenuCapas ();
    actualizarMenuRutas ();
}

// Las acciones fijas de los menus y lo que hace cada una.
void MenusEstacion::crearAcciones()
{
    aCerrar = new QAction(tr("&Cerrar"), m_ventana);
    aCerrar->setShortcuts(QKeySequence::Quit);
    aCerrar->setStatusTip(tr("Cierra la aplicacion"));
    connect(aCerrar, &QAction::triggered, []() { QApplication::closeAllWindows (); });

    // Las capas base salen del paquete: sus acciones las pone actualizarMenuCapas.
    aG_Capas = new QActionGroup(m_ventana);

    aClaro = new QAction(tr("&Claro"), m_ventana);
    aClaro->setShortcut (QKeySequence(tr("Ctrl+T+C")));
    aClaro->setStatusTip(tr("Seleciona tema Claro"));
    aClaro->setCheckable (true);
    aClaro->setChecked (false);
    connect (aClaro, &QAction::triggered, this, [this]() { m_ventana->ponerTema (true); });
    aOscuro = new QAction(tr("&Oscuro"), m_ventana);
    aOscuro->setShortcut (QKeySequence(tr("Ctrl+T+O")));
    aOscuro->setStatusTip(tr("Seleciona tema Oscuro"));
    aOscuro->setCheckable (true);
    aOscuro->setChecked (true);
    connect (aOscuro, &QAction::triggered, this, [this]() { m_ventana->ponerTema (false); });
    auto *aG_Tema = new QActionGroup(m_ventana);
    aG_Tema->addAction (aClaro);
    aG_Tema->addAction (aOscuro);

    aEstadoDrone = new QAction(tr("&Datos de vuelo"), m_ventana);
    aEstadoDrone->setShortcut (QKeySequence(tr("Ctrl+E+D")));
    aEstadoDrone->setStatusTip(tr("Ver estado del drone activo"));
    aEstadoDrone->setCheckable (true);
    aEstadoDrone->setChecked (true);

    aVerGraficaDrone = new QAction(tr("&Gráficas"), m_ventana);
    aVerGraficaDrone->setShortcut (QKeySequence(tr("Ctrl+E+G")));
    aVerGraficaDrone->setStatusTip(tr("Ver gráficas del drone activo"));
    aVerGraficaDrone->setCheckable (true);
    aVerGraficaDrone->setChecked (false);

    aGestionarDrones = new QAction(tr("&Gestionar Drones..."), this);
    aGestionarDrones->setStatusTip(tr("Abrir el gestor de drones"));
    connect(aGestionarDrones, &QAction::triggered, this, [this]() {
        DroneDialog dialog(DroneDialog::MANAGE_DRONES, m_ventana);
        dialog.exec();
    });

    aDetalleTecnico = new QAction(tr("Detalle &técnico (ganancias y actuadores)"), m_ventana);
    aDetalleTecnico->setStatusTip(tr("Ver todos los datos del autopiloto"));
    aDetalleTecnico->setCheckable (true);
    aDetalleTecnico->setChecked (false);

    // Datos de vuelo y detalle tecnico se pueden ver a la vez; las graficas
    // ocupan su sitio, asi que los esconden.
    connect (aEstadoDrone, &QAction::triggered, this, [this]() {
        m_panelVuelo->setVisible (aEstadoDrone->isChecked ());
        m_graficas->setVisible (false);
        aVerGraficaDrone->setChecked (false);
        m_paneles->colocarSuperpuestos ();
    });

    // El detalle va dentro del panel de vuelo: abrirlo lo muestra tambien.
    connect (aDetalleTecnico, &QAction::triggered, this, [this]() {
        m_panelVuelo->setDetalleVisible (aDetalleTecnico->isChecked ());
        if (aDetalleTecnico->isChecked ()) {
            m_panelVuelo->setVisible (true);
            aEstadoDrone->setChecked (true);
        }
        m_graficas->setVisible (false);
        aVerGraficaDrone->setChecked (false);
        m_paneles->colocarSuperpuestos ();
    });
    // Y si se abre o cierra desde el propio panel, el menu lo sigue.
    connect (m_panelVuelo, &PanelVuelo::detalleConmutado, this, [this](bool abierto) {
        aDetalleTecnico->setChecked (abierto);
        m_paneles->colocarSuperpuestos ();
    });

    connect (aVerGraficaDrone, &QAction::triggered, this, [this]() {
        m_graficas->setVisible (aVerGraficaDrone->isChecked ());
        m_panelVuelo->setVisible (false);
        aEstadoDrone->setChecked (false);
    });

    aLogger = new QAction(tr("&Logger"), m_ventana);
    aLogger->setStatusTip(tr("Logger de la app"));
    connect(aLogger, &QAction::triggered, []() {
        LogHandler& logHandler = LogHandler::getInstance();
        logHandler.appendLogMessage("Visibilidad");
        logHandler.setLogHandlerVisible (logHandler.isHidden ());
    });
    connect (m_ventana, &Ci_Principal::visibleLog, [](bool visible) {
        LogHandler& logHandler = LogHandler::getInstance();
        logHandler.appendLogMessage("Visibilidad");
        logHandler.setVisible (visible);
    });
}

// La barra de menus, en el orden de siempre.
void MenusEstacion::crearMenus()
{
    QMenuBar *barra = m_ventana->menuBar ();
    barra->addMenu (tr("&Menu"))->addAction (aCerrar);

    mCapas = barra->addMenu (tr("&Capas"));   // lo llena actualizarMenuCapas

    QMenu *mTema = barra->addMenu (tr("&Tema"));
    mTema->addAction (aClaro);
    mTema->addAction (aOscuro);

    QMenu *mEstadoDrone = barra->addMenu (tr("&Estado_Drone"));
    mEstadoDrone->addAction (aEstadoDrone);
    mEstadoDrone->addAction (aDetalleTecnico);
    mEstadoDrone->addAction (aVerGraficaDrone);

    QMenu *mRuta = barra->addMenu(tr("&Rutas"));
    mRuta->addAction(m_paneles->accionRutas ());
    mRuta->addAction(aGestionarDrones);
    mRuta->addSeparator();
    // Submenu con las rutas guardadas, exclusivas (lo llena actualizarMenuRutas).
    mMostrarRutas = mRuta->addMenu(tr("Mostrar ruta"));
    m_grupoRutas = new QActionGroup(this);
    m_grupoRutas->setExclusive(true);
    connect(m_grupoRutas, &QActionGroup::triggered, this, &MenusEstacion::rutaElegida);
    mRuta->addSeparator();

    barra->addMenu (tr("&Logger"))->addAction (aLogger);
}

// Barra de herramientas del mapa: medir, ampliar por recuadro, acercar,
// alejar y dibujar un poligono. Medir y ampliar se excluyen.
void MenusEstacion::crearBarraHerramientas()
{
    QToolBar *toolBar = m_ventana->addToolBar ("Barra de Herramientas");
    toolBar->setMovable (false);

    aDistancia = toolBar->addAction (Iconos::regla(), "Distancia");
    aDistancia->setCheckable (true);
    aDistancia->setChecked (false);
    toolBar->addSeparator ();

    aLupa = toolBar->addAction (Iconos::lupaArea(), "ZoomArea");
    aLupa->setCheckable (true);
    aLupa->setChecked (false);
    aLupaMas = toolBar->addAction (Iconos::lupaMas(), "ZoomMas");
    aLupaMen = toolBar->addAction (Iconos::lupaMenos(), "ZoomMen");
    toolBar->addSeparator ();

    aPoligono = toolBar->addAction (Iconos::poligono(), "Polígono");
    aPoligono->setToolTip (tr("Dibujar un polígono (zona a evitar): clic en cada vértice, doble clic o Intro lo cierra"));
    aEditarDibujos = toolBar->addAction (Iconos::editarDibujos(), tr("Editar dibujos"));
    aEditarDibujos->setCheckable (true);
    aEditarDibujos->setToolTip (tr("Editar los polígonos dibujados: clic para elegir uno, arrastrar para moverlo "
                                   "o mover un vértice, Supr para borrar el vértice o el polígono"));
    aBorrarDibujos = toolBar->addAction (Iconos::papelera(), tr("Borrar todos los dibujos"));
    aBorrarDibujos->setToolTip (tr("Borrar todos los polígonos dibujados"));

    aDistancia->setToolTip (tr("Medir distancia y azimut entre dos clics"));
    aLupa->setToolTip (tr("Ampliar el recuadro que se arrastre"));
    aLupaMas->setToolTip (tr("Acercar"));
    aLupaMen->setToolTip (tr("Alejar"));
}

// Lo que hace cada herramienta en el mapa, la medida en la barra de estado y
// el menu Capas al dia cuando cambian las capas.
void MenusEstacion::conectarMapa()
{
    connect (aDistancia, &QAction::triggered, this, [this](bool checked) {
        m_mapa->medirDistancia (checked);
        aLupa->setChecked (false);
    });
    connect (aLupa, &QAction::triggered, this, [this](bool checked) {
        m_mapa->zoomArea (checked);
        aDistancia->setChecked (false);
    });
    connect (m_mapa, &MapaMision::zoomAreaTerminado, this, [this]() { aLupa->setChecked (false); });
    connect (aLupaMas, &QAction::triggered, this, [this]() { m_mapa->zoomMas (); });
    connect (aLupaMen, &QAction::triggered, this, [this]() { m_mapa->zoomMenos (); });
    connect (aPoligono, &QAction::triggered, this, [this]() {
        m_mapa->dibujarPoligono ();
        aDistancia->setChecked (false);
        aLupa->setChecked (false);
    });
    connect (aEditarDibujos, &QAction::triggered, this, [this](bool checked) {
        m_mapa->editarDibujos (checked);
        aDistancia->setChecked (false);
        aLupa->setChecked (false);
    });
    connect (m_mapa, &MapaMision::edicionDibujosTerminada, this, [this]() { aEditarDibujos->setChecked (false); });
    connect (aBorrarDibujos, &QAction::triggered, this, &MenusEstacion::borrarDibujos);
    // Lo que libmapa no deja hacer al editar ("se quedaria con menos vertices
    // de los necesarios"...), en la barra de estado.
    connect (m_mapa, &MapaMision::avisoEdicion, this, [this](const QString &motivo) {
        m_ventana->statusBar ()->showMessage (motivo, 5000);
    });
    connect (m_mapa, &MapaMision::medidaTerminada, this, [this](double rumbo, double distancia) {
        m_ventana->statusBar ()->showMessage (QString("Azimut: %1°  Distancia: %2 m")
                                              .arg (rumbo, 0, 'f', 1)
                                              .arg (distancia, 0, 'f', 1));
    });
    // En cola: el aviso puede llegar desde una accion del propio menu, que
    // actualizarMenuCapas borra al rehacerlo.
    connect (m_mapa, &MapaMision::capasCambiadas, this, &MenusEstacion::actualizarMenuCapas,
             Qt::QueuedConnection);
}

// Borra todos los dibujos del operador, preguntando antes: no se puede
// deshacer desde la estacion y quita las zonas que evita «Proponer ruta».
void MenusEstacion::borrarDibujos()
{
    const int n = m_mapa->numeroDibujos();
    if (n == 0) {
        QMessageBox::information (m_ventana, tr("Borrar dibujos"), tr("No hay nada dibujado en el mapa."));
        return;
    }
    QString texto = n == 1 ? tr("¿Borrar el polígono dibujado?\n\nDejará de ser una zona a evitar para «Proponer ruta».")
                           : tr("¿Borrar los %1 polígonos dibujados?\n\nDejarán de ser zonas a evitar para "
                                "«Proponer ruta». Para quitar solo uno, usa «Editar dibujos» y Supr.").arg (n);
    // Botones propios: los estandar salen en ingles si Qt no trae su traduccion.
    QMessageBox pregunta (QMessageBox::Question, tr("Borrar dibujos"), texto, QMessageBox::NoButton, m_ventana);
    QPushButton *borrar = pregunta.addButton (tr("Borrar"), QMessageBox::DestructiveRole);
    pregunta.setDefaultButton (pregunta.addButton (tr("Cancelar"), QMessageBox::RejectRole));
    pregunta.exec ();
    if (pregunta.clickedButton () == borrar)
        m_mapa->borrarDibujos ();
}

// Rutas → Mostrar ruta sigue al panel de rutas: que ruta se ve, si se oculta
// y cuando se guarda o borra una.
void MenusEstacion::conectarRutas()
{
    // Cambio de visibilidad desde el boton del panel de rutas.
    connect(m_puntos, &Widget_Puntos::sI_visibilidadCambiada,
            this, [this](const QString &routeName, bool visible) {
        if (routeName == m_puntos->getModelo()->getCurrentRouteName()) {
            for (auto it = m_accionARuta.begin(); it != m_accionARuta.end(); ++it)
                it.key()->setChecked(it.value() == routeName && visible);
            // "Ocultar ruta": marcada si la ruta esta oculta.
            if (aOcultarRuta)
                aOcultarRuta->setChecked(!visible);
        }
    });
    // Ruta elegida en el combo del panel de rutas.
    connect(m_puntos, &Widget_Puntos::sI_rutaSeleccionada, this, [this](const QString &routeName) {
        const bool visible = m_puntos->isRouteVisible();
        for (auto it = m_accionARuta.begin(); it != m_accionARuta.end(); ++it)
            it.key()->setChecked(it.value() == routeName && visible);
    });
    connect(m_puntos, &Widget_Puntos::sI_rutasModificadas, this, &MenusEstacion::actualizarMenuRutas);
}

// Menu Capas: una accion por capa base del paquete (la activa marcada) y, al
// final, el panel de capas. Se conservan los atajos de siempre para la
// satelital (Ctrl+S) y OSM (Ctrl+O); el resto, Ctrl+1, Ctrl+2...
void MenusEstacion::actualizarMenuCapas()
{
    mCapas->clear ();
    int n = 0;
    for (const CapaMapa &b : m_mapa->capasBase()) {
        QAction *a = mCapas->addAction (b.nombre);
        a->setCheckable (true);
        a->setChecked (b.visible);
        a->setStatusTip (tr("Mapa base: %1").arg (b.nombre));
        aG_Capas->addAction (a);
        if (b.id == QLatin1String("satelital"))
            a->setShortcut (QKeySequence(tr("Ctrl+S")));
        else if (b.id == QLatin1String("osm"))
            a->setShortcut (QKeySequence(tr("Ctrl+O")));
        else if (++n <= 9)
            a->setShortcut (QKeySequence(QStringLiteral("Ctrl+%1").arg (n)));
        const QString id = b.id;
        connect (a, &QAction::triggered, this, [this, id]() { m_mapa->ponerCapaBaseId (id); });
    }
    mCapas->addSeparator ();
    mCapas->addAction (m_paneles->accionCapas ());
}

// Rutas → Mostrar ruta: "Ocultar ruta" y una accion por ruta guardada en la
// base (sus tablas, sin las internas), con la que se ve marcada.
void MenusEstacion::actualizarMenuRutas()
{
    mMostrarRutas->clear();
    for (QAction *a : m_grupoRutas->actions()) {
        m_grupoRutas->removeAction(a);
        delete a;
    }
    m_accionARuta.clear();

    aOcultarRuta = new QAction(tr("Ocultar ruta"), this);
    aOcultarRuta->setCheckable(true);
    aOcultarRuta->setActionGroup(m_grupoRutas);
    mMostrarRutas->addAction(aOcultarRuta);
    mMostrarRutas->addSeparator();

    QSqlQuery query("SELECT name FROM sqlite_master "
                    "WHERE type='table' AND name NOT LIKE 'sqlite_%' "
                    "AND name NOT LIKE 'drones' AND name NOT LIKE 'rutas_metadata'");
    while (query.next()) {
        const QString routeName = query.value(0).toString();
        QAction *action = new QAction(routeName, this);
        action->setCheckable(true);
        action->setActionGroup(m_grupoRutas);
        mMostrarRutas->addAction(action);
        m_accionARuta[action] = routeName;
    }

    // La ruta cargada, marcada si se ve; "Ocultar ruta", si hay una y esta oculta.
    const QString currentRoute = m_puntos->getModelo()->getCurrentRouteName();
    bool anyVisible = false;
    if (!currentRoute.isEmpty()) {
        anyVisible = m_puntos->isRouteVisible();
        for (auto it = m_accionARuta.begin(); it != m_accionARuta.end(); ++it)
            it.key()->setChecked(it.value() == currentRoute && anyVisible);
    }
    aOcultarRuta->setChecked(!anyVisible && !currentRoute.isEmpty());
}

// Una ruta del menu: se carga si no es la actual, se pone en el combo del
// panel y se ve. "Ocultar ruta" la quita del mapa.
void MenusEstacion::rutaElegida(QAction *accion)
{
    if (!accion)
        return;
    if (accion == aOcultarRuta) {
        m_puntos->setRouteVisible(false);
        return;
    }
    const QString routeName = m_accionARuta.value(accion);
    if (routeName.isEmpty())
        return;
    if (m_puntos->getModelo()->getCurrentRouteName() != routeName)
        m_puntos->cargarRuta(routeName);
    m_puntos->setCurrentRouteInCombo(routeName, true);
    m_puntos->setRouteVisible(true);
}
