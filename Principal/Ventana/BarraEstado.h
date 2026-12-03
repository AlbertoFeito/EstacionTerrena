#ifndef BARRAESTADO_H
#define BARRAESTADO_H

#include "Protocolo/MonitorEnlace.h"

#include <QElapsedTimer>
#include <QGeoCoordinate>
#include <QObject>

class AlturaWorker;
class PanelVuelo;
class QLabel;
class QStatusBar;
class QTimer;
class SerialManager;

/*!
 * \brief Lo fijo de la barra de estado de la ventana: el indicador del
 *        enlace, el tiempo de conexion y la posicion del raton con la cota.
 *
 * Antes vivia dentro de CControladora. El indicador cuenta las tramas de
 * telemetria que llegan y cada 250 ms dice como va el enlace (gris sin
 * enlace, ambar esperando o lento, verde bien, rojo sin datos); al perder los
 * datos avisa en el panel de vuelo, pita y lo apunta en el log. Los mensajes
 * de paso (acuses, grabacion...) los sigue poniendo cada cual en la barra.
 */
class BarraEstado : public QObject
{
    Q_OBJECT
public:
    BarraEstado(QStatusBar *barra, SerialManager *enlace, PanelVuelo *panelVuelo, AlturaWorker *alturas,
                QObject *padre = nullptr);

    //! Se ha abierto o cerrado el enlace por \a puerto. Al cerrarlo, cuanto
    //! duro queda en el log, en log.txt y en la barra.
    void enlaceCambiado(bool conectado, const QString &puerto);

public slots:
    //! El raton esta sobre \a pos: latitud y longitud ya, y la cota cuando se pare.
    void posicionRaton(const QGeoCoordinate &pos);

private:
    void refrescar();

    PanelVuelo *m_panelVuelo = nullptr;
    AlturaWorker *m_alturas = nullptr;

    QLabel *m_lEnlace = nullptr;
    QLabel *m_lTiempoConexion = nullptr;   // "Conectado 00:12:34"
    QLabel *m_lPosicionRaton = nullptr;
    QTimer *m_timerEnlace = nullptr;
    QTimer *m_timerCota = nullptr;         // la cota se pide al parar el raton
    QGeoCoordinate m_posRaton;

    MonitorEnlace m_monitor;
    QElapsedTimer m_reloj;
    MonitorEnlace::Estado m_estadoEnlace = MonitorEnlace::Estado::Desconectado;
    qint64 m_ultimoPitido = 0;
};

#endif // BARRAESTADO_H
