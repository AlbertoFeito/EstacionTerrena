#ifndef PANELESMAPA_H
#define PANELESMAPA_H

#include <QObject>

class Ci_Principal;
class MapaMision;
class PanelCapas;
class PanelFlotante;
class PanelVuelo;
class QAction;
class Widget_Graficas;

/*!
 * \brief Lo que flota encima del mapa y donde va: los paneles de rutas
 *        (abajo) y de capas (a la derecha), el panel de vuelo y las graficas.
 *
 * Antes vivia dentro de CControladora. Los paneles flotan ENCIMA del mapa,
 * como en QGroundControl: el mapa no cambia de tamano al abrirlos o cerrarlos,
 * asi que nada se mueve ni se repinta. Se abren y cierran con sus acciones
 * (las pone MenusEstacion en los menus) o con su cruz, y conf.ini recuerda
 * si estaban abiertos ([VENTANAS]) y como estaban las capas ([CAPAS]).
 * Al mapa se le dice cuanto queda tapado, para que encuadrar y centrar usen
 * la parte que se ve. Solo usa el mapa por MapaMision.
 */
class PanelesMapa : public QObject
{
    Q_OBJECT
public:
    //! \a contenidoRutas es el panel de rutas (Widget_Puntos); \a ventana, la
    //! ventana principal (duena de las acciones; al cambiar de tamano se
    //! recolocan los paneles).
    PanelesMapa(MapaMision *mapa, QWidget *contenidoRutas, PanelVuelo *panelVuelo, Widget_Graficas *graficas,
                Ci_Principal *ventana, QObject *padre = nullptr);

    //! Abre o cierra el panel de rutas (Ctrl+R).
    QAction *accionRutas() const { return m_accionRutas; }
    //! Abre o cierra el panel de capas (Ctrl+L).
    QAction *accionCapas() const { return m_accionCapas; }

    //! Coloca los paneles flotantes y luego el panel de vuelo y las graficas.
    void colocar();
    //! Recoloca el panel de vuelo (arriba, centrado en lo que deja libre el
    //! panel de capas) y las graficas.
    void colocarSuperpuestos();

protected:
    //! El mapa ha cambiado de tamano: todo a su sitio.
    bool eventFilter(QObject *obj, QEvent *event) override;

private:
    void crearPanelCapas(Ci_Principal *ventana);
    void crearPanelRutas(QWidget *contenido, Ci_Principal *ventana);
    void guardarCapas();

    MapaMision *m_mapa = nullptr;
    PanelVuelo *m_panelVuelo = nullptr;
    Widget_Graficas *m_graficas = nullptr;
    PanelFlotante *m_flotanteRuta = nullptr;
    PanelFlotante *m_flotanteCapas = nullptr;
    PanelCapas *m_panelCapas = nullptr;
    QAction *m_accionRutas = nullptr;
    QAction *m_accionCapas = nullptr;
};

#endif // PANELESMAPA_H
