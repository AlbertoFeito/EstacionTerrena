#ifndef MENUSESTACION_H
#define MENUSESTACION_H

#include <QMap>
#include <QObject>

class Ci_Principal;
class MapaMision;
class PanelVuelo;
class PanelesMapa;
class QAction;
class QActionGroup;
class QMenu;
class Widget_Graficas;
class Widget_Puntos;

/*!
 * \brief Los menus y la barra de herramientas de la ventana principal.
 *
 * Antes vivian dentro de CControladora. Menu (cerrar), Capas (una accion por
 * capa base del paquete y el panel de capas), Tema, Estado_Drone (datos de
 * vuelo, detalle tecnico y graficas), Rutas (panel de rutas, drones y la ruta
 * que se ve) y Logger; y la barra de herramientas del mapa (medir, ampliar por
 * recuadro, acercar, alejar y poligono). Lo que hacen lo hacen los demas: el
 * mapa por MapaMision, las rutas por Widget_Puntos y los paneles por
 * PanelesMapa; aqui solo se crean las acciones y se mantienen al dia.
 */
class MenusEstacion : public QObject
{
    Q_OBJECT
public:
    MenusEstacion(Ci_Principal *ventana, MapaMision *mapa, Widget_Puntos *puntos, PanelVuelo *panelVuelo,
                  Widget_Graficas *graficas, PanelesMapa *paneles, QObject *padre = nullptr);

private:
    void crearAcciones();
    void crearMenus();
    void crearBarraHerramientas();
    void conectarMapa();
    void conectarRutas();
    void actualizarMenuCapas();
    void actualizarMenuRutas();
    void rutaElegida(QAction *accion);
    void borrarDibujos();

    Ci_Principal *m_ventana = nullptr;
    MapaMision *m_mapa = nullptr;
    Widget_Puntos *m_puntos = nullptr;
    PanelVuelo *m_panelVuelo = nullptr;
    Widget_Graficas *m_graficas = nullptr;
    PanelesMapa *m_paneles = nullptr;

    QAction *aCerrar = nullptr;
    QAction *aClaro = nullptr, *aOscuro = nullptr;
    QAction *aEstadoDrone = nullptr, *aDetalleTecnico = nullptr, *aVerGraficaDrone = nullptr;
    QAction *aGestionarDrones = nullptr;
    QAction *aLogger = nullptr;
    QAction *aDistancia = nullptr, *aLupa = nullptr, *aLupaMas = nullptr, *aLupaMen = nullptr,
            *aPoligono = nullptr, *aEditarDibujos = nullptr, *aBorrarDibujos = nullptr;

    // Menu Capas: una accion por capa base del paquete (se rehace con
    // actualizarMenuCapas) y el interruptor del panel de capas.
    QMenu *mCapas = nullptr;
    QActionGroup *aG_Capas = nullptr;

    // Rutas → Mostrar ruta: "Ocultar ruta" y una accion por ruta guardada,
    // exclusivas (se rehace con actualizarMenuRutas).
    QMenu *mMostrarRutas = nullptr;
    QActionGroup *m_grupoRutas = nullptr;
    QMap<QAction *, QString> m_accionARuta;
    QAction *aOcultarRuta = nullptr;
};

#endif // MENUSESTACION_H
