#include "CControladora.h"
#include "Iconos/Iconos.h"
#include "Vuelos/BaseDatos.h"
#include "Vuelos/GrabadorVuelo.h"
#include "Vuelos/ReproductorVuelo.h"
#include "Protocolo/Telemetria.h"
#include "VistaTelemetria.h"
#include "Ventana/BarraEstado.h"
#include "Ventana/MenusEstacion.h"
#include "Ventana/PanelesMapa.h"

#include <cmath>
#include <QCoreApplication>
#include <QDir>
#include <QScrollArea>
#include <QScrollBar>
#include <logger/LogHandler.h>
#include <libmapa/MapWidget.h>   // solo para usar MapaMision::mapa() como QWidget
#include <QMessageBox>
#include <QStatusBar>
#include "MyQSettings/myqsetting.h"
#include "Rutas.h"
#include "Protocolo/PlanDron.h"


CControladora::CControladora(QObject *parent) :
    QObject(parent),
    alturaWorkerPTR(std::make_unique<AlturaWorker>(parent)),
    m_esperandoPuntoInicial(false)

{
    initPrincipal();
}

void CControladora::initPrincipal()
{
    mPrincipal = new Ci_Principal();

indicador = new qfi_EADI(mPrincipal);
    indicador->setFixedSize (300,300);
    indicador->setEnabled (false);

    indicador->setVerticalScrollBarPolicy (Qt::ScrollBarAlwaysOff);
    indicador->setHorizontalScrollBarPolicy (Qt::ScrollBarAlwaysOff);

tabOpciones = new QTabWidget(mPrincipal);
    tabOpciones->setFixedWidth (300);
    // Pestanas a la izquierda, en vertical: con nombres cortos caben todas y
    // enteras (arriba no cabian en 300 px y salian cortadas con flechas).
    tabOpciones->setTabPosition (QTabWidget::West);
    tabOpciones->setTabShape (QTabWidget::Rounded);


    crearMapa();
    initTabOpciones();
    preparaDataBase();
    m_wConexion->cBDrones ()->setCurrentIndex (0);


    m_wGraficas = new Widget_Graficas(m_mapa->mapa ());
    m_wGraficas->raise();
    m_wGraficas->setVisible (false);

    // Panel de vuelo con el detalle tecnico (ganancias, actuadores) plegado
    // debajo: un solo panel en lugar de dos.
    m_panelVuelo = new PanelVuelo(m_mapa->mapa ());
    m_panelVuelo->raise();
    m_panelVuelo->adjustSize();
    // Lo que dice la telemetria (en vivo o reproducida) se pinta por aqui.
    m_vista = new VistaTelemetria(indicador, m_panelVuelo, m_mapa, m_wGraficas, this);
    m_vista->ponerACero (0);

    auto vLine = new QFrame();
    vLine->setFrameShape (QFrame::VLine);

    auto hLine = new QFrame();
    hLine->setFrameShape (QFrame::HLine);

    QGridLayout *gridLayout = new QGridLayout;
    gridLayout->addWidget (indicador,0,0);
    gridLayout->addWidget (hLine,1,0);
    gridLayout->addWidget (tabOpciones,2,0);

    gridLayout->addWidget (vLine,0,1,3,1);
    gridLayout->addWidget (m_mapa->mapa (),0,2,3,1);

    gridLayout->setHorizontalSpacing (3);
    gridLayout->setVerticalSpacing (3);
    gridLayout->setContentsMargins(0, 0, 0, 0);

    mPrincipal->centralWidget ()->setLayout (gridLayout);




    // Crear widget de puntos con el worker de alturas
    m_wPuntos = new Widget_Puntos(alturaWorkerPTR.get(), mPrincipal);

    // Lo que viste la ventana: paneles sobre el mapa, menus y barra de
    // herramientas (Ventana/). La barra de estado, en conecciones (necesita el enlace).
    m_paneles = new PanelesMapa(m_mapa, m_wPuntos, m_panelVuelo, m_wGraficas, mPrincipal, this);
    m_menus = new MenusEstacion(mPrincipal, m_mapa, m_wPuntos, m_panelVuelo, m_wGraficas, m_paneles, this);
    conecciones ();

    mPrincipal->setWindowTitle ("ECT v.1.2 - Estación de Control Terrestre (CID3)");
    mPrincipal->showMaximized ();
    QTimer::singleShot (0, this, [this]() { m_paneles->colocarSuperpuestos (); });
}

// Botones de enviar sacados de su widget (initTabOpciones): copian su estado.
bool CControladora::eventFilter(QObject *obj, QEvent *event)
{
    // Botones de enviar sacados de su widget (initTabOpciones): copian su estado.
    if (QPushButton *b = m_botonesFijos.value (obj)) {
        const auto tipo = event->type ();
        if (tipo == QEvent::EnabledChange || tipo == QEvent::Show || tipo == QEvent::Hide) {
            auto *w = static_cast<QWidget *> (obj);
            b->setEnabled (w->isEnabled ());
            b->setVisible (!w->isHidden ());
        }
    }
    return QObject::eventFilter(obj, event);
}

void CControladora::initTabOpciones()
{
QWidget *w1 = new QWidget();
    QGridLayout *LayOutDrones = new QGridLayout;
    m_wDrones = new Widget_Drones();
    LayOutDrones->addWidget (m_wDrones);
    LayOutDrones->setVerticalSpacing (0);
    LayOutDrones->setHorizontalSpacing (0);
    w1->setLayout (LayOutDrones);


QWidget *w2 = new QWidget();
    QGridLayout *LayOutCObjetivo = new QGridLayout;
    m_wControlObjetivo = new Widget_ControlObjetivo();
    LayOutCObjetivo->addWidget (m_wControlObjetivo);
    w2->setLayout (LayOutCObjetivo);


    QWidget *w3 = new QWidget();
    QGridLayout *LayOutMandos = new QGridLayout;
    m_wMandos = new Widget_Mandos(&mandos);
    m_wMandosCuadroptero = new Widget_Mandos_Cuadroptero();
    LayOutMandos->setContentsMargins (0, 0, 0, 0);
    LayOutMandos->addWidget (m_wMandos);
    LayOutMandos->addWidget (m_wMandosCuadroptero);
    w3->setLayout (LayOutMandos);

QWidget *w4 = new QWidget();
    QGridLayout *LayOutGanancias = new QGridLayout;
    m_wGanancias = new Widget_Ganancias_Control(&mandos);
    LayOutGanancias->addWidget (m_wGanancias);
    w4->setLayout (LayOutGanancias);

    QWidget *w5 = new QWidget();
    QGridLayout *LayOutConexion = new QGridLayout;
    m_wConexion = new Widget_Conexion();
    LayOutConexion->addWidget (m_wConexion);
    w5->setLayout (LayOutConexion);

    const struct { QWidget *pagina; const char *nombre; const char *ayuda; } pestanas[] = {
        {w5, "Enlace", "Configuración: dron, enlace y conexión"},
        {w1, "Drones", "Datos de los drones"},
        {w3, "Mandos", "Régimen, misión, navegación y casa"},
        {w4, "Ganancias", "Ganancias del control"},
        {w2, "Objetivo", "Control de objetivo"},
    };
    // Cada pagina, con barra de desplazamiento si no cabe: sin ella la pagina
    // mas alta obligaba a la ventana a medir 800 px de alto y, en una pantalla
    // de 768 (o con la escala de Windows al 125-150 %), no se podia maximizar.
    for (const auto &p : pestanas) {
        auto *desplazable = new QScrollArea;
        desplazable->setWidget (p.pagina);
        desplazable->setWidgetResizable (true);
        desplazable->setFrameShape (QFrame::NoFrame);
        desplazable->setHorizontalScrollBarPolicy (Qt::ScrollBarAlwaysOff);
        // El boton de enviar (Mandos, Ganancias) va fijo debajo, fuera de lo
        // que se desplaza: con el panel de rutas abierto quedaba fuera de la
        // vista y habia que bajar para mandar.
        QWidget *pestana = desplazable;
        const auto enviar = p.pagina->findChildren<QPushButton *> (QStringLiteral("pB_Enviar"));
        if (!enviar.isEmpty ()) {
            pestana = new QWidget;
            auto *caja = new QVBoxLayout(pestana);
            caja->setContentsMargins (0, 0, 0, 4);
            caja->setSpacing (4);
            caja->addWidget (desplazable, 1);
            for (QPushButton *b : enviar) {
                // Su widget de origen (hijo directo de la pagina): el boton sigue
                // su estado, activo sin enlace o no, y oculto si se oculta.
                QWidget *duenio = b;
                while (duenio->parentWidget () && duenio->parentWidget () != p.pagina)
                    duenio = duenio->parentWidget ();
                for (QLayout *l : p.pagina->findChildren<QLayout *> ())
                    l->removeWidget (b);
                caja->addWidget (b);
                m_botonesFijos.insert (duenio, b);
                duenio->installEventFilter (this);
                b->setEnabled (duenio->isEnabled ());
                b->setVisible (!duenio->isHidden ());
            }
        }
        const int i = tabOpciones->addTab (pestana, tr(p.nombre));
        tabOpciones->setTabToolTip (i, tr(p.ayuda));
    }

    mPrincipal->installEventFilter(this);
}

void CControladora::preparaDataBase()
{
    BaseDatos::asegurarTablaDrones ();

    // La tabla de vuelos (y su indice) la crea el grabador, que es quien escribe en ella.
    m_grabador = new GrabadorVuelo(BaseDatos::fichero (), this);
    if (!m_grabador->asegurarTabla ())
        LogHandler::getInstance ().appendLogMessage ("Vuelos: " + m_grabador->error ());
    m_wConexion->cBDrones ()->addItems (BaseDatos::nombresDrones ());
    m_wConexion->cBDrones ()->setCurrentIndex(0);
    DronID = m_wConexion->cBDrones ()->currentText ();
}



void CControladora::Conectado(bool conectado)
{
    primeraCoordenada = conectado;
    m_posicionValida = -1;   // en cada conexion se vuelve a decir si la posicion es valida
    m_wConexion->chB_Guardar ()->setChecked (false);
    m_Conectado = conectado;
    // Cuanto duro el enlace queda en la ventana del log, en log.txt y en la
    // barra de estado.
    if (m_barraEstado)
        m_barraEstado->enlaceCambiado (conectado, m_wConexion->serialManager ()->currentPort ());
    if (!conectado && m_panelVuelo) {
        m_panelVuelo->limpiar ();
        m_puntoActual = -1;
    }
    // La pestaña de Mandos adopta lo que diga la primera trama de este enlace.
    m_estadoDronAdoptado = false;
    if (!conectado && m_wMandos)
        m_wMandos->olvidarEstadoDron ();
    if (!conectado)
        refrescarControlObjetivo ();
    if (m_wPuntos)
        m_wPuntos->setEnlaceDisponible (conectado);
    if (!conectado && m_esperaAcusePlan) {
        m_esperaAcusePlan->stop ();
        m_esperaAcuseMandos->stop ();
    }
    if(m_wConexion->cBDrones ()->currentIndex () != -1)
    {
        m_wConexion->cBDrones ()->setEnabled (!conectado);
        m_wConexion->chB_Guardar ()->setEnabled (conectado);
        if(conectado)
        {

            //            m_wEstado->setEnabled (true);
            start_time_ = QTime::currentTime ();
            m_wGraficas->getLEdron ()->setVisible (false);
            m_wGraficas->getLEvuelo ()->setVisible (false);
            m_wGraficas->getMpBCerrar ()->setVisible (false);
            const BaseDatos::Dron dron = BaseDatos::dron (DronID);
            dronID = dron.id;
            tipoDrone = dron.tipo == "Ala fija" ? 0 : 1;
            vueloID = dron.vuelos;
            m_wConexion->serialManager ()->setTipo_dron (tipoDrone);
        }
        else
        {
            m_vista->ponerACero (tipoDrone);
            limpiarVueloEnMapa();



        }
    }

}




void CControladora::conecciones()
{
    // Cada pestaña se reconoce por el widget que contiene, no por su texto: al
    // acortar los nombres de las pestañas, las comparaciones con el texto
    // dejaron de cumplirse (p. ej. Control de objetivo no cargaba los drones).
    connect (tabOpciones,&QTabWidget::currentChanged, [this](int index)
    {
        QWidget *pagina = tabOpciones->widget (index);
        auto es = [pagina](QWidget *w) { return pagina && w && pagina->isAncestorOf (w); };
        if(es (m_wConexion))
        {
            const QStringList nombres = BaseDatos::nombresDrones ();
            for (const QString &str : nombres)
                if(m_wConexion->cBDrones ()->findText (str) < 0)
                    m_wConexion->cBDrones ()->addItem(str);
            if (!nombres.isEmpty ()) {
                if(DronID.isEmpty ())
                    m_wConexion->cBDrones ()->setCurrentIndex(0);
                else
                    m_wConexion->cBDrones ()->setCurrentIndex(m_wConexion->cBDrones ()->findText (DronID));
                m_wConexion->setEnabled (true);
            }
            else
            {
                m_wConexion->setEnabled (false);
            }
        }

        if(es (m_wControlObjetivo))
        {
            m_wControlObjetivo->setEnabled (!m_Conectado);

            refrescarControlObjetivo ();


        }

        if(es (m_wDrones))
        {
            m_wDrones->setEnabled (!m_Conectado);
            m_wDrones->actualizaTabla ();
        }

        if(es (m_wMandos))
        {
            m_wMandos->setEnabled (m_Conectado);
            m_wMandosCuadroptero->hide ();
            if(m_Conectado)
                switch (tipoDrone) {
                case 0:
                    m_wMandos->show ();

                    m_wMandosCuadroptero->hide ();
                    break;
                case 1:
                    m_wMandosCuadroptero->show ();

                    m_wMandos->hide ();
                    break;
                default:
                    break;
                }
        }

        if(es (m_wGanancias))
        {
            m_wGanancias->setEnabled (m_Conectado);
            m_wMandosCuadroptero->hide ();
            if(m_Conectado)
                switch (tipoDrone) {
                case 0:
                    m_wGanancias->show ();

                    m_wMandosCuadroptero->hide ();
                    break;
                case 1:
                    m_wMandosCuadroptero->show ();

                    m_wGanancias->hide ();
                    break;
                default:
                    break;
                }
        }

    });

    connect(m_wConexion->cBDrones (), &QComboBox::currentTextChanged,[=](QString text)
    {
        DronID = text;
    });

    // Grabar el vuelo: el grabador da de alta el vuelo en el momento (antes se
    // pedia el numero de vuelo de forma asincrona y las primeras tramas podian
    // ir al vuelo anterior).
    connect(m_wConexion->chB_Guardar (), &QCheckBox::toggled,[=](bool checked)
    {
        if (!checked) {
            m_grabador->terminar ();
            refrescarControlObjetivo ();   // el vuelo recien grabado ya sale en la lista
            return;
        }
        if (!m_grabador->empezar (DronID)) {
            LogHandler::getInstance ().appendLogMessage ("Grabar vuelo: " + m_grabador->error ());
            mPrincipal->statusBar ()->showMessage (tr("⚠ No se puede grabar el vuelo: %1")
                                                       .arg (m_grabador->error ()), 8000);
            const QSignalBlocker sinSenal(m_wConexion->chB_Guardar ());
            m_wConexion->chB_Guardar ()->setChecked (false);
            return;
        }
        dronID = m_grabador->dron ();
        vueloID = m_grabador->vuelo ();
        // El plan que el dron ya tenia (confirmado en esta sesion) va con el vuelo.
        if (!m_planEnDron.isEmpty ())
            m_grabador->anotarPlan (planConfirmado ());
        mPrincipal->statusBar ()->showMessage (tr("Grabando el vuelo %1 de %2").arg (vueloID).arg (DronID), 5000);
    });

    // Reproduccion de un vuelo grabado: cada fotograma y el plan de cada momento.
    connect (m_wControlObjetivo->reproductor (), &ReproductorVuelo::fotograma,
             this, &CControladora::mostrarMuestraReproducida);
    connect (m_wControlObjetivo->reproductor (), &ReproductorVuelo::planCambiado,
             this, &CControladora::pintarPlanReproducido);

    connect (m_wControlObjetivo,&Widget_ControlObjetivo::limpiarDatoContolObjetivo,this,&CControladora::on_EliminarPunto);

    connect (m_wControlObjetivo,&Widget_ControlObjetivo::detenerDatoContolObjetivo ,this,&CControladora::on_DetenerCO );

    connect (m_wControlObjetivo,&Widget_ControlObjetivo::iniciarDatoContolObjetivo ,this,&CControladora::on_IniciarCO);

    connect (m_wConexion,&Widget_Conexion::conectado, this,&CControladora::Conectado );

    crearEsperasDeAcuse();
    m_barraEstado = new BarraEstado(mPrincipal->statusBar (), m_wConexion->serialManager (), m_panelVuelo,
                                    alturaWorkerPTR.get (), this);
    connect (m_wMandos,&Widget_Mandos::enviaMandosDron, this, &CControladora::enviarMandos);
    connect (m_wGanancias,&Widget_Ganancias_Control::enviaMandosDron, this, &CControladora::enviarMandos);

    // Clic derecho en el mapa
    connect(m_mapa, &MapaMision::clicDerecho,
            [this](const QGeoCoordinate &puntoG) {
        if (m_esperandoPuntoInicial) {
            if (m_wPuntos) {
                m_wPuntos->agregarPuntoInicialYGenerarResto(puntoG);
            }
        }
    });

    // El dron rechazo el plan (acuse "uvw" negativo): se reenvia unas pocas veces.
    connect(m_wConexion->serialManager (),&SerialManager::siVolverEnviar,[this](){
        m_esperaAcusePlan->stop ();
        if (++m_reintentosPlan <= kMaxReintentosPlan) {
            mPrincipal->statusBar ()->showMessage (
                tr("El dron rechazó el plan: reenviando (%1 de %2)")
                    .arg (m_reintentosPlan).arg (kMaxReintentosPlan), 5000);
            onEnviaPlan ();
        } else {
            m_reintentosPlan = 0;
            QMessageBox::warning (mPrincipal, tr("Plan de vuelo"),
                                  tr("El dron ha rechazado el plan %1 veces. Revisa el enlace "
                                     "y vuelve a enviar la ruta.").arg (kMaxReintentosPlan));
        }
    });

    connect(m_wConexion->serialManager (),&SerialManager::newTramaConstanteReceived,this,&CControladora::onNewTramaConstanteReceived );

    connect(m_wConexion->serialManager (),&SerialManager::newCuadropteros, this,&CControladora::onNewCuadropteros);

    connect(m_wConexion->serialManager (),&SerialManager::newPlanificacionReceived,this,&CControladora::onNewPlanificacionReceived);

    connect(m_wConexion->serialManager (),&SerialManager::si_AcuseReciboXYZ,m_wMandos,&Widget_Mandos::on_AcuseRecibo);

    connect(m_wConexion->serialManager (),&SerialManager::si_AcuseReciboXYZ,m_wGanancias,&Widget_Ganancias_Control::on_AcuseRecibo);

    connect (mPrincipal,&Ci_Principal::visibleLog,[](bool visible){
        LogHandler& logHandler = LogHandler::getInstance();
        logHandler.appendLogMessage("Visibilidad");
        logHandler.setVisible (visible);
    });

    // Posicion del raton y cota del terreno en la barra de estado.
    connect(m_mapa, &MapaMision::posicionRaton, m_barraEstado, &BarraEstado::posicionRaton);

    connect(m_mapa, &MapaMision::puntoRutaMovido,
            m_wPuntos, &Widget_Puntos::onPointMoved);

    // Acuse de recibo del plan de vuelo
    connect(m_wConexion->serialManager(), &SerialManager::si_AcuseReciboUVW,
            m_wPuntos, &Widget_Puntos::on_AcuseRecibo);

    // Pintar ruta en el mapa
    connect(m_wPuntos, &Widget_Puntos::sI_pintaRuta, [this](bool visible) {
        pintarRutaEnMapa(visible);
    });

    // Envío de la ruta (coordenadas simples)
    connect(m_wPuntos, &Widget_Puntos::sI_Ruta, [this](QList<QPair<double, double>> ruta) {
        if (m_Conectado) {
        }
    });

    // Envío de la ruta completa (objeto E_Punto): un plan nuevo, sin reintentos aún.
    connect(m_wPuntos, &Widget_Puntos::sI_Ruta2, [this](QList<E_Punto>) {
        if (m_Conectado) {
            m_reintentosPlan = 0;
            onEnviaPlan();   // onEnviaPlan() tomará los puntos del modelo
        }
    });

    // Cerrar ventana → desmarcar acción de menú
    // Doble clic en un punto de la tabla: el mapa se centra en el.
    connect(m_wPuntos, &Widget_Puntos::sI_centrarEnPunto, this, [this](const QGeoCoordinate &pos) {
        m_mapa->centrarEn (pos);
    });
    connect(m_wPuntos, &Widget_Puntos::sI_rutaPropuesta, this, [this](const QVector<QGeoCoordinate> &camino) {
        m_mapa->ponerPropuesta(camino);
    });
    connect(m_wPuntos, &Widget_Puntos::sI_pasilloPropuesto, this, [this](const QVector<QGeoCoordinate> &contorno) {
        m_mapa->ponerPasillo(contorno);
    });
    // Las zonas que «Proponer ruta» intenta no cruzar: los poligonos dibujados.
    m_wPuntos->setFuenteZonas([this]() { return m_mapa->zonasDibujadas(); });
    connect(m_wPuntos, &Widget_Puntos::sI_encuadrarRuta, this, [this]() {
        m_mapa->encuadrarRuta ();
    });

    connect(m_wPuntos, &Widget_Puntos::sI_iniciarSeleccionPuntoInicial, [this]() {
        m_esperandoPuntoInicial = true;
        // Opcional: cambiar cursor del mapa
    });

    connect(m_wPuntos, &Widget_Puntos::sI_cancelarSeleccionPuntoInicial, [this]() {
        m_esperandoPuntoInicial = false;
    });
}

// Vuelve a pedir los drones de Control de objetivo, y con ellos los vuelos
// grabados. Se llama al abrir la pestaña, al desconectar y al dejar de grabar.
// Antes no se hacia mientras habia una reproduccion empezada, y en pausa eso
// era para siempre: un vuelo recien grabado no salia hasta cerrar la estacion.
// Durante una reproduccion la pestaña conserva el vuelo que se esta viendo.
void CControladora::refrescarControlObjetivo()
{
    if (!m_wControlObjetivo)
        return;
    m_wControlObjetivo->setDrones (BaseDatos::nombresDrones ());
}

// Un instante de un vuelo grabado, mostrado como en vivo (VistaTelemetria):
// instrumentos, panel y detalle, el dron del color del regimen con su traza,
// las lineas de rumbo y los puntos del plan que va cumpliendo.
void CControladora::mostrarMuestraReproducida(const MuestraVuelo &m)
{
    if (m.lat == 0)
        return;
    geoPos = QGeoCoordinate (m.lat, m.lon);

    // Punto al que iba (norte, este como en el plan) y cumplidos.
    const QPointF cumplir (m.puntoNorte, m.puntoEste);
    m_puntoReproducido = m_planReproducido.lastIndexOf (cumplir);
    if (m.regimen == 2 && !m_planReproducido.isEmpty ()) {
        const QPointF me = ProyeccionMercator::aMetros (geoPos);
        for (int i : m_cumplidosReproducidos.actualizar (cumplir, QPointF (me.y (), me.x ()),
                                                         mandos.Radio_Acercamiento))
            m_mapa->marcarPuntoCumplido (i);
    }

    m_vista->mostrar (m, m_wControlObjetivo->tipoDron (),
                      {m_puntoReproducido, m_cumplidosReproducidos.cuantos (), m_planReproducido.size ()});
    m_wMandos->setPosicionDron (geoPos);
}

// El plan que tenia el dron en ese momento del vuelo grabado: su ruta en el
// mapa y la cuenta de cumplidos desde cero (vacio: el vuelo no lo guardo).
void CControladora::pintarPlanReproducido(const QVector<PuntoPlan> &plan)
{
    QVector<PuntoRutaMapa> puntos;
    m_planReproducido.clear ();
    for (const PuntoPlan &p : plan) {
        puntos.append ({QGeoCoordinate (p.lat, p.lon, p.altura), p.nombre});
        m_planReproducido.append (QPointF (p.norte, p.este));
    }
    m_cumplidosReproducidos.setPlan (m_planReproducido);
    m_mapa->pintarRuta (puntos, !puntos.isEmpty ());
}

// Plan confirmado por el dron (el que tiene ahora), con los nombres, alturas
// y velocidades de la ruta y los metros Mercator tal como se le mandaron.
QVector<PuntoPlan> CControladora::planConfirmado() const
{
    QVector<PuntoPlan> plan;
    if (!m_wPuntos || !m_wPuntos->getModelo ())
        return plan;
    const QList<E_Punto> &ruta = m_wPuntos->getModelo ()->obtenerLista ();
    for (int i = 0; i < ruta.size () && i < m_planEnDron.size (); ++i) {
        PuntoPlan p;
        p.nombre = ruta.at (i).nombre;
        p.lat = ruta.at (i).pos.latitude ();
        p.lon = ruta.at (i).pos.longitude ();
        p.altura = ruta.at (i).altura;
        p.velocidad = ruta.at (i).velocidad;
        p.norte = m_planEnDron.at (i).x ();
        p.este = m_planEnDron.at (i).y ();
        plan.append (p);
    }
    return plan;
}

QList<QPointF> CControladora::sL_cambiaProyeccion()
{
    QList<QPointF> listPunto;
    // Norte primero y truncado a metros enteros, como espera el autopiloto y
    // como luego se compara con Cumplir_Punto (ver PlanDron::metros).
    for (const E_Punto &punto : m_wPuntos->getModelo ()->obtenerLista ())
        listPunto.append(PlanDron::metros(punto.pos));
    return listPunto;
}

QPointF CControladora::sL_cambiaProyeccionPunto(QGeoCoordinate pos)
{
    QPointF pointf = ProyeccionMercator::aMetros(pos);
    return pointf;
}

// Trama de telemetria del ala fija ("abc"): a MuestraVuelo y al camino comun.
void CControladora::onNewTramaConstanteReceived(const char a, const char b, const char c, const sTRAMA1 &s_28, const sTRAMA2 &s_34)
{
    if (a == 'a' && b == 'b' && c == 'c')
        procesarTelemetria (Telemetria::desdeAlaFija (s_28, s_34), 0, false);
}

// Lo comun a las tramas de los dos tipos de dron: la posicion tiene que estar
// en el area de trabajo; la primera valida es la casa; despues, los puntos
// cumplidos, la vista (horizonte, panel, mapa y graficas), la pestaña de
// Mandos y, con «Grabar el vuelo», la grabacion.
void CControladora::procesarTelemetria(const MuestraVuelo &m, int tipoDron, bool rumbosComoLibreriaAntigua)
{
    const bool valida = validator.validateLocation (m.lat, m.lon);
    updateStatus (m.lat, m.lon, valida);
    if (!valida)
        return;
    if (primeraCoordenada) {
        m_wMandos->getDsB_Lat ()->setValue (m.lat);
        m_wMandos->getDsB_Lon ()->setValue (m.lon);
        m_mapa->ponerHome (QGeoCoordinate (m.lat, m.lon));
        primeraCoordenada = false;
        LogHandler::getInstance ().appendLogMessage (
            QStringLiteral("Casa: Lat %1  Lon %2").arg (m.lat).arg (m.lon));
        return;
    }
    geoPos = QGeoCoordinate (m.lat, m.lon);

    if (m.regimen == 2 && m.lat != 0)
        marcarCumplidos (QPointF (m.puntoNorte, m.puntoEste), geoPos);
    m_vista->mostrar (m, tipoDron, {m_puntoActual, m_cumplidos.cuantos (), listPuntoF.size ()},
                      rumbosComoLibreriaAntigua);
    m_wMandos->setPosicionDron (geoPos);
    m_wMandos->setEstadoDron (m.regimen, m.mision, !m_estadoDronAdoptado);
    m_estadoDronAdoptado = true;
    m_vista->graficar (m, tipoDron, start_time_.msecsTo (QTime::currentTime ()) / 1000.0);
    if (m_wConexion->chB_Guardar ()->isChecked ())
        m_grabador->anotar (m);
}

void CControladora::onNewPlanificacionReceived(sPUNTOXYZ *puntosRecividos, int NumParametros)
{
    for (int i = 0; i < NumParametros; ++i) {
    }
}

void CControladora::onEnviaPlan()
{
    if (!m_wPuntos || !m_wPuntos->getModelo())
        return;

    const QList<E_Punto> &puntos = m_wPuntos->getModelo()->obtenerLista();
    // Los puntos como van en la trama (PlanDron): norte y este en metros
    // enteros, altura y velocidad en m/s (en km/h solo se muestra). Si la ruta
    // no cabe en la trama (no son 10 puntos, un modo fuera de 0..4...), no se
    // manda y se dice por que.
    QString motivo;
    if (!PlanDron::armar(puntos, puntosEnviar, &motivo)) {
        LogHandler::getInstance().appendLogMessage("Plan no enviado: " + motivo);
        if (puntos.size() == Tramas::kPuntosPlan)
            QMessageBox::warning(mPrincipal, tr("Enviar ruta"), tr("La ruta no se puede mandar al dron:\n%1").arg(motivo));
        return;
    }
    listPuntoF = sL_cambiaProyeccion();   // lo que se compara con los cumplidos

    m_wConexion->serialManager()->serieWrite(Tramas::plan(puntosEnviar));
    m_esperaAcusePlan->start();
}

// Trama del cuadroptero: a MuestraVuelo y al camino comun. Las lineas de rumbo
// van como las pasaba la libreria antigua al cuadroptero (cambiadas).
void CControladora::onNewCuadropteros(const sCUADROPTEROS &s_cuadropteros)
{
    procesarTelemetria (Telemetria::desdeCuadroptero (s_cuadropteros), 1, true);
}

// Se borro un punto: instrumentos y panel a cero y fuera el dron del mapa.
void CControladora::on_EliminarPunto(QString s)
{
    Q_UNUSED(s);
    m_vista->ponerACero (tipoDrone);
    limpiarVueloEnMapa();
}

// Fin de la reproduccion: fuera la ruta del vuelo grabado y vuelve la de
// planificacion (si estaba a la vista) con sus cumplidos.
void CControladora::on_DetenerCO()
{
    m_ControlObjetivo = false;
    m_planReproducido.clear ();
    m_cumplidosReproducidos.setPlan (m_planReproducido);
    if (m_wPuntos && m_wPuntos->isRouteVisible ())
        pintarRutaEnMapa (true);
    else
        m_mapa->pintarRuta (QVector<PuntoRutaMapa>(), false);
    m_vista->instrumentosACero ();
}

void CControladora::on_IniciarCO()
{
    m_ControlObjetivo = true;
}







// Avisa en el log cuando la posicion del dron entra o sale del area de
// trabajo (y la primera vez). Antes escribia una linea en cada trama: a 10 Hz
// el log crecia sin fin y frenaba la estacion.
void CControladora::updateStatus(double lat, double lon, bool isValid) {
    if (m_posicionValida == int(isValid))
        return;
    m_posicionValida = int(isValid);
    QString status = QString("Posición del dron %1: Lat %2°, Lon %3°")
            .arg(isValid ? "VÁLIDA" : "INVÁLIDA")
            .arg(lat, 0, 'f', 4)
            .arg(lon, 0, 'f', 4);
    if(!isValid)
        status += " ¡ALERTA! Fuera del área de trabajo";
    LogHandler::getInstance().appendLogMessage (status);
}

// Paquete de datos del mapa: la ruta de su mapa.json (o la carpeta que lo
// contiene). Por orden: el primer argumento de la linea de ordenes
// (EstacionTerrena D:/QtPro/Recursos/mapa.json), conf.ini (seccion [MAPA],
// clave paquete) o la de siempre, <carpeta de trabajo>/../Recursos.
QString CControladora::dirPaqueteMapa() const
{
    const QStringList args = QCoreApplication::arguments();
    for (int i = 1; i < args.size(); ++i) {
        if (!args.at(i).startsWith('-'))
            return QDir::fromNativeSeparators(args.at(i));
    }

    MyQSetting settings;
    const QString fichero = Rutas::confIni();
    const QString defecto = Rutas::carpetaRecursos();
    return settings.cargarSetting(fichero, "paquete", "MAPA", defecto).toString();
}

// Crea el mapa (libmapa) sobre el paquete de datos y le da al worker de
// alturas de donde leer la cota. Los dibujos del operador se guardan en
// Recursos/data/dibujos.sqlitedb, fuera del paquete (que no se toca).
void CControladora::crearMapa()
{
    const QString paquete = dirPaqueteMapa();
    m_mapa = new MapaMision(paquete, mPrincipal, Rutas::carpetaDatos() + QStringLiteral("/dibujos.sqlitedb"));
    alturaWorkerPTR->setMapa(m_mapa);

    LogHandler& logHandler = LogHandler::getInstance();
    if (!m_mapa->listo()) {
        logHandler.appendLogMessage("Mapa: no se pudo abrir " + paquete + ": " + m_mapa->error());
        QMessageBox::warning(mPrincipal, tr("Mapa"),
                             tr("No se pudo abrir el paquete de mapas en %1:\n%2\n\n"
                                "Pasa la ruta de su mapa.json como argumento "
                                "(EstacionTerrena D:/QtPro/Recursos/mapa.json) "
                                "o indícala en conf.ini, sección [MAPA], clave paquete.")
                             .arg(QDir::toNativeSeparators(paquete), m_mapa->error()));
        return;
    }
    for (const QString &aviso : m_mapa->avisos())
        logHandler.appendLogMessage("Mapa: " + aviso);
}





// Pinta (u oculta) en el mapa la ruta del modelo de Widget_Puntos.
void CControladora::pintarRutaEnMapa(bool visible)
{
    QVector<PuntoRutaMapa> puntos;
    for (const auto &punto : m_wPuntos->getModelo()->obtenerLista())
        puntos.append({punto.pos, punto.nombre});
    m_mapa->pintarRuta(puntos, visible);
    // Por donde iria el dron con sus caracteristicas: el radio de acercamiento
    // va en metros Mercator (como al autopiloto) y la simulacion, en metros
    // sobre el terreno: por cos(lat).
    // La revision de los giros usa el mismo radio (si cambia, el modelo
    // avisa y esto se repite una vez, ya sin cambio).
    if (!puntos.isEmpty())
        m_wPuntos->getModelo()->ponerRadioAcercamiento(
            m_mapa->radioAcercamiento() * std::cos(qDegreesToRadians(puntos.first().pos.latitude())));
    if (visible && puntos.size() >= 2) {
        const double radio = m_mapa->radioAcercamiento() * std::cos(qDegreesToRadians(puntos.first().pos.latitude()));
        m_mapa->ponerTrayectoria(m_wPuntos->getModelo()->trayectoriaProbable(radio));
    } else {
        m_mapa->ponerTrayectoria({});
    }
    // Los cumplidos son del plan que confirmo el dron: si la ruta que se ve ya
    // no es ese plan (se ha movido un punto, se ha abierto otra), van en rojo.
    if (sL_cambiaProyeccion () != m_planEnDron) {
        m_mapa->olvidarCumplidos ();
        return;
    }
    for (int i = 0; i < puntos.size(); ++i)
        if (m_cumplidos.cumplido (i))
            m_mapa->marcarPuntoCumplido (i);
}

// Al desconectar o limpiar el control de objetivo: fuera el dron, sus rumbos y la casa.
void CControladora::limpiarVueloEnMapa()
{
    m_mapa->limpiarVuelo();
}

// Manda los mandos de la pantalla de Mandos o de Ganancias (la misma
// estructura) y espera su acuse. El radio de acercamiento se ve ya en el mapa.
void CControladora::enviarMandos()
{
    m_wConexion->sL_EnviaMandosDron (Tramas::mandos (mandos));
    m_mapa->ponerRadioAcercamiento (mandos.Radio_Acercamiento);
    if (m_mapa->rutaVisible ())
        pintarRutaEnMapa (true);   // la trayectoria probable depende del radio
    if (m_Conectado)
        m_esperaAcuseMandos->start ();
}

// Esperas de los acuses del plan y de los mandos: el acuse para la espera y lo
// dice en la barra de estado; si no llega a tiempo, se avisa. Con el plan
// confirmado se repinta la ruta (sin puntos cumplidos) y se empieza de nuevo a
// contar los cumplidos.
void CControladora::crearEsperasDeAcuse()
{
    m_esperaAcusePlan = new QTimer(this);
    m_esperaAcusePlan->setSingleShot (true);
    m_esperaAcusePlan->setInterval (kEsperaAcuseMs);
    connect (m_esperaAcusePlan, &QTimer::timeout, this, [this]() {
        m_reintentosPlan = 0;
        LogHandler::getInstance ().appendLogMessage ("Plan: el dron no contesto");
        QMessageBox::warning (mPrincipal, tr("Plan de vuelo"),
                              tr("El dron no ha confirmado el plan en %1 s. Revisa el enlace "
                                 "y vuelve a enviar la ruta.").arg (kEsperaAcuseMs / 1000));
    });

    m_esperaAcuseMandos = new QTimer(this);
    m_esperaAcuseMandos->setSingleShot (true);
    m_esperaAcuseMandos->setInterval (kEsperaAcuseMs);
    connect (m_esperaAcuseMandos, &QTimer::timeout, this, [this]() {
        LogHandler::getInstance ().appendLogMessage ("Mandos: el dron no contesto");
        mPrincipal->statusBar ()->showMessage (tr("⚠ El dron no ha confirmado los mandos"), 8000);
    });

    SerialManager *enlace = m_wConexion->serialManager ();
    connect (enlace, &SerialManager::si_AcuseReciboUVW, this, [this]() {
        m_esperaAcusePlan->stop ();
        m_reintentosPlan = 0;
        m_cumplidos.setPlan (listPuntoF);
        m_planEnDron = listPuntoF;
        if (m_grabador->grabando ())
            m_grabador->anotarPlan (planConfirmado ());
        if (m_wPuntos && m_wPuntos->isRouteVisible ())
            pintarRutaEnMapa (true);
        mPrincipal->statusBar ()->showMessage (tr("✓ El dron ha confirmado el plan"), 5000);
    });
    connect (enlace, &SerialManager::si_AcuseReciboXYZ, this, [this]() {
        m_esperaAcuseMandos->stop ();
        // La "H" del mapa es la casa que el dron acaba de aceptar (norte, este).
        if (mandos.Home[0] != 0.0f || mandos.Home[1] != 0.0f)
            m_mapa->ponerHome (ProyeccionMercator::aGeo (QPointF(mandos.Home[1], mandos.Home[0])));
        mPrincipal->statusBar ()->showMessage (tr("✓ El dron ha confirmado los mandos"), 5000);
    });
}

// Pinta de verde los puntos del plan que el dron ya ha cumplido: los
// anteriores al que va (\a cumplir, Cumplir_Punto: norte, este) y el propio
// punto en cuanto el dron entra en su radio de acercamiento (asi se marca
// tambien el ultimo).
void CControladora::marcarCumplidos(const QPointF &cumplir, const QGeoCoordinate &posDron)
{
    m_puntoActual = listPuntoF.lastIndexOf (cumplir);
    const QPointF m = ProyeccionMercator::aMetros (posDron);
    const auto nuevos = m_cumplidos.actualizar (cumplir, QPointF(m.y (), m.x ()),
                                                mandos.Radio_Acercamiento);
    for (int i : nuevos)
        m_mapa->marcarPuntoCumplido (i);
}


