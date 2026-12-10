#include "PanelesMapa.h"

#include "Ci_Principal.h"
#include "Mapa/MapaMision.h"
#include "Mapa/PanelCapas.h"
#include "MyQSettings/myqsetting.h"
#include "Rutas.h"
#include "Widgets/PanelFlotante.h"
#include "Widgets/PanelVuelo.h"
#include "Widgets/Widget_Graficas.h"

#include <QAction>
#include <QEvent>
#include <libmapa/MapWidget.h>   // solo para usar MapaMision::mapa() como QWidget

// Claves de [CAPAS] en conf.ini que son listas de ids: se guardan unidas con
// ';' para distinguir "ninguno" (cadena vacia) de "nunca guardado" (sin clave).
static bool esListaDeCapas(const QString &clave)
{
    return clave != QLatin1String("base") && clave != QLatin1String("hibrido")
           && clave != QLatin1String("traza_altura");
}

// Crea los dos paneles (capas y rutas) con lo que dice conf.ini y se pone a
// vigilar el tamano del mapa y de la ventana para recolocarlo todo.
PanelesMapa::PanelesMapa(MapaMision *mapa, QWidget *contenidoRutas, PanelVuelo *panelVuelo,
                         Widget_Graficas *graficas, Ci_Principal *ventana, QObject *padre)
    : QObject(padre), m_mapa(mapa), m_panelVuelo(panelVuelo), m_graficas(graficas)
{
    crearPanelCapas (ventana);
    crearPanelRutas (contenidoRutas, ventana);
    // Los superpuestos (panel de vuelo, graficas, paneles flotantes) se
    // recolocan cuando cambia el tamano del mapa o de la ventana.
    m_mapa->mapa ()->installEventFilter (this);
    connect (ventana, &Ci_Principal::resize, this, &PanelesMapa::colocarSuperpuestos);
}

// Panel de capas a la derecha, como en la demo de libmapa. Recupera de
// conf.ini ([CAPAS]) las capas que se dejaron puestas y ([VENTANAS] capas)
// si el panel estaba abierto; desde entonces, cada cambio de capas se guarda.
void PanelesMapa::crearPanelCapas(Ci_Principal *ventana)
{
    MyQSetting settings;
    const QString ini = Rutas::confIni();
    QStringList claves = {"base", "hibrido", "hibrido_ocultos", "fijas", "traza_altura"};
    for (const CapaMapa &b : m_mapa->capasBase())
        claves.append("ocultos_" + b.id);
    QVariantMap estado;
    for (const QString &clave : claves) {
        const QVariant v = settings.cargarSetting (ini, clave, "CAPAS");
        if (!v.isValid ())
            continue;
        estado.insert (clave, esListaDeCapas (clave)
                                  ? QVariant(v.toString ().split (';', Qt::SkipEmptyParts))
                                  : v);
    }
    if (!estado.isEmpty ())
        m_mapa->restaurarCapas (estado);

    // Flotando a la derecha, encima del mapa (como el panel de rutas).
    m_flotanteCapas = new PanelFlotante(tr("Capas"), m_mapa->mapa ());
    m_panelCapas = new PanelCapas(m_mapa);
    m_flotanteCapas->setContenido (m_panelCapas);
    const bool visible = settings.cargarSetting (ini, "capas", "VENTANAS", false).toBool ();
    m_flotanteCapas->setVisible (visible);

    m_accionCapas = new QAction(tr("Panel de &capas"), ventana);
    m_accionCapas->setCheckable (true);
    m_accionCapas->setChecked (visible);
    m_accionCapas->setShortcut (QKeySequence(tr("Ctrl+L")));
    m_accionCapas->setStatusTip (tr("Muestra u oculta el panel de capas del mapa"));
    connect (m_accionCapas, &QAction::toggled, this, [this](bool v) {
        m_flotanteCapas->setVisible (v);
        colocar ();
        MyQSetting().guardarSettings (Rutas::confIni (), "VENTANAS", {{"capas", v}});
    });
    connect (m_flotanteCapas, &PanelFlotante::cerrado, this, [this]() { m_accionCapas->setChecked (false); });
    connect (m_mapa, &MapaMision::capasCambiadas, this, &PanelesMapa::guardarCapas);
}

// Panel de rutas flotando abajo, ENCIMA del mapa, como el perfil y el editor
// de mision de QGroundControl. El mapa no cambia de tamano al abrirlo o
// cerrarlo: nada se mueve ni se repinta (con un QDockWidget el mapa encogia y
// crecia y lo que se veia saltaba). Se muestra u oculta con Rutas → Panel de
// rutas (Ctrl+R) o con su cruz, y conf.ini ([VENTANAS] rutas) lo recuerda.
void PanelesMapa::crearPanelRutas(QWidget *contenido, Ci_Principal *ventana)
{
    m_flotanteRuta = new PanelFlotante(tr("Rutas"), m_mapa->mapa ());
    m_flotanteRuta->setContenido (contenido);

    m_accionRutas = new QAction(tr("Panel de &rutas"), ventana);
    m_accionRutas->setShortcut (QKeySequence(tr("Ctrl+R")));
    m_accionRutas->setStatusTip (tr("Muestra u oculta el panel de rutas, abajo"));
    m_accionRutas->setCheckable (true);

    const bool visible = MyQSetting().cargarSetting (Rutas::confIni (), "rutas", "VENTANAS", false).toBool ();
    m_flotanteRuta->setVisible (visible);
    m_accionRutas->setChecked (visible);
    connect (m_accionRutas, &QAction::toggled, this, [this](bool v) {
        m_flotanteRuta->setVisible (v);
        colocar ();
        MyQSetting().guardarSettings (Rutas::confIni (), "VENTANAS", {{"rutas", v}});
    });
    connect (m_flotanteRuta, &PanelFlotante::cerrado, this, [this]() { m_accionRutas->setChecked (false); });
    colocar ();
}

// Guarda en conf.ini ([CAPAS]) como estan las capas; en otro hilo y solo si
// algo cambio (MyQSetting).
void PanelesMapa::guardarCapas()
{
    QVariantMap valores = m_mapa->estadoCapas ();
    for (auto it = valores.begin (); it != valores.end (); ++it)
        if (esListaDeCapas (it.key ()))
            it.value () = it.value ().toStringList ().join (';');
    MyQSetting().guardarSettings (Rutas::confIni (), "CAPAS", valores);
}

// Coloca los paneles flotantes sobre el mapa: el de rutas abajo, a todo lo
// ancho; el de capas a la derecha, encima del de rutas si esta abierto. Y le
// dice al mapa cuanto queda tapado, para que encuadrar y centrar usen la parte
// que se ve.
void PanelesMapa::colocar()
{
    const QRect r = m_mapa->mapa ()->rect ();
    const int margen = 8;
    int abajo = 0, derecha = 0;
    int techoRuta = r.height ();
    if (m_flotanteRuta && m_flotanteRuta->isVisible ()) {
        const int alto = qBound (200, m_flotanteRuta->sizeHint ().height (),
                                 qMax (200, int(r.height () * 0.5)));
        techoRuta = r.height () - alto - margen;
        m_flotanteRuta->setGeometry (margen, techoRuta, r.width () - 2 * margen, alto);
        m_flotanteRuta->raise ();
        abajo = alto + margen;
    }
    if (m_flotanteCapas && m_flotanteCapas->isVisible ()) {
        const int ancho = 290;
        const int alto = qMax (120, techoRuta - 2 * margen);
        m_flotanteCapas->setGeometry (r.width () - ancho - margen, margen, ancho, alto);
        m_flotanteCapas->raise ();
        derecha = ancho + margen;
    }
    m_mapa->ponerZonaTapada (abajo, derecha);
    colocarSuperpuestos ();   // el panel de vuelo se centra en lo que queda libre
}

// Panel de vuelo (con su detalle) arriba en el centro de lo que deja libre el
// panel de capas, y graficas arriba a casi todo lo ancho. Son hijos del mapa:
// coordenadas del mapa.
void PanelesMapa::colocarSuperpuestos()
{
    if (m_panelVuelo) {
        const QRect visibleRect = m_mapa->mapa ()->rect();
        int yPos = visibleRect.top() + 8;
        m_panelVuelo->adjustSize();
        // Sin salirse por la izquierda si el mapa es estrecho.
        int libre = visibleRect.width();
        if (m_flotanteCapas && m_flotanteCapas->isVisible ())
            libre = m_flotanteCapas->x ();
        m_panelVuelo->move(qMax(8, (libre - m_panelVuelo->width())/2), yPos);
    }
    if (m_graficas) {
        m_graficas->setFixedWidth (m_mapa->mapa ()->width () * 0.95);
        m_graficas->move (QPoint((m_mapa->mapa ()->width ()- m_graficas->width ())/2, 10));
    }
}

// El mapa ha cambiado de tamano: los superpuestos y los paneles, a su sitio.
bool PanelesMapa::eventFilter(QObject *obj, QEvent *event)
{
    if (obj == m_mapa->mapa () && event->type () == QEvent::Resize) {
        colocarSuperpuestos ();
        colocar ();
    }
    return QObject::eventFilter (obj, event);
}
