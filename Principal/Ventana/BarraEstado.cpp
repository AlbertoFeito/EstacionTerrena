#include "BarraEstado.h"

#include "AlturaWorker.h"
#include "SerialPortComboBox/SerialManager.h"
#include "Widgets/PanelVuelo.h"

#include <QApplication>
#include <QDebug>
#include <QFontMetrics>
#include <QLabel>
#include <QStatusBar>
#include <QTimer>
#include <logger/LogHandler.h>

// Ancho en pixeles de \a muestra con la letra de \a w (en negrita si lo pide),
// mas un pequeno margen: para fijar el ancho de los rotulos de la barra de estado.
static int anchoTexto(const QWidget *w, const QString &muestra, bool negrita = false)
{
    QFont f = w->font ();
    f.setBold (negrita);
    return QFontMetrics(f).horizontalAdvance (muestra) + 12;
}

// Pone en la barra, por este orden, el enlace, el tiempo de conexion y la
// posicion del raton (todos con ancho fijo: la barra no debe bailar), cuenta
// las tramas que llegan por \a enlace y arranca el refresco del indicador.
BarraEstado::BarraEstado(QStatusBar *barra, SerialManager *enlace, PanelVuelo *panelVuelo, AlturaWorker *alturas,
                         QObject *padre)
    : QObject(padre), m_panelVuelo(panelVuelo), m_alturas(alturas)
{
    QWidget *ventana = barra->window ();

    // Posicion del raton y cota del terreno (antes iban al log en cada
    // movimiento del raton). Ancho fijo (el del texto mas largo): con el raton
    // moviendose, el numero de cifras cambia y la barra entera se recolocaba
    // sin parar.
    m_lPosicionRaton = new QLabel(ventana);
    m_lPosicionRaton->setFixedWidth (anchoTexto (m_lPosicionRaton,
        QStringLiteral("Lat: -90.000000  Lon: -180.000000  Alt: -99999 m")));
    barra->addPermanentWidget (m_lPosicionRaton);
    // La cota se lee de disco: se pide solo cuando el raton se para (150 ms),
    // no en cada movimiento, para no frenar el arrastre del mapa.
    m_timerCota = new QTimer(this);
    m_timerCota->setSingleShot (true);
    m_timerCota->setInterval (150);
    connect (m_timerCota, &QTimer::timeout, this, [this]() {
        auto alt = m_alturas->obtenerAltura (m_posRaton.latitude (), m_posRaton.longitude ());
        m_lPosicionRaton->setText (QString("Lat: %1  Lon: %2  Alt: %3 m")
                                   .arg (m_posRaton.latitude (), 0, 'f', 6)
                                   .arg (m_posRaton.longitude (), 0, 'f', 6)
                                   .arg (alt));
    });

    m_reloj.start ();
    m_lEnlace = new QLabel(ventana);
    // Ancho fijo, como el resto de la barra: el texto cambia cuatro veces por
    // segundo («última hace 0,1 s», tramas/s) y la barra no debe bailar.
    m_lEnlace->setFixedWidth (anchoTexto (m_lEnlace,
        QStringLiteral("tcp 255.255.255.255:65535 · 100 tramas/s · última hace 10,0 s"), true) + 16);
    barra->insertPermanentWidget (0, m_lEnlace);
    // Al lado, cuanto lleva abierto el enlace (y, al cerrarlo, cuanto duro).
    m_lTiempoConexion = new QLabel(ventana);
    m_lTiempoConexion->setToolTip (tr("Tiempo que lleva abierto el enlace con el dron"));
    m_lTiempoConexion->setStyleSheet (QStringLiteral("QLabel { padding: 1px 8px; font-weight: bold; }"));
    m_lTiempoConexion->setFixedWidth (anchoTexto (m_lTiempoConexion,
        QStringLiteral("Última conexión 000:00:00"), true) + 16);
    barra->insertPermanentWidget (1, m_lTiempoConexion);

    connect (enlace, &SerialManager::newTramaConstanteReceived, this,
             [this]() { m_monitor.registrarTrama (m_reloj.elapsed ()); });
    connect (enlace, &SerialManager::newCuadropteros, this,
             [this]() { m_monitor.registrarTrama (m_reloj.elapsed ()); });

    m_timerEnlace = new QTimer(this);
    connect (m_timerEnlace, &QTimer::timeout, this, &BarraEstado::refrescar);
    m_timerEnlace->start (250);
    refrescar ();
}

// Apunta en el monitor que el enlace se abre o se cierra; al cerrarlo, cuanto
// duro queda en la ventana del log, en log.txt y en la barra de estado.
void BarraEstado::enlaceCambiado(bool conectado, const QString &puerto)
{
    const QString descripcionEnlace = m_monitor.descripcion ();
    const bool estabaConectado = m_monitor.msConectado (0) != -1;
    m_monitor.setConectado (conectado, puerto, m_reloj.isValid () ? m_reloj.elapsed () : 0);
    if (!conectado && estabaConectado) {
        const QString nota = "Enlace cerrado (" + descripcionEnlace + ") tras "
            + MonitorEnlace::formatoDuracion (m_monitor.duracionUltima ()) + " conectado";
        LogHandler::getInstance ().appendLogMessage (nota);
        qInfo ().noquote () << nota;
    }
    refrescar ();
}

// Latitud y longitud al momento; la cota, cuando el raton se pare.
void BarraEstado::posicionRaton(const QGeoCoordinate &pos)
{
    m_posRaton = pos;
    m_lPosicionRaton->setText (QString("Lat: %1  Lon: %2")
                               .arg (pos.latitude (), 0, 'f', 6)
                               .arg (pos.longitude (), 0, 'f', 6));
    m_timerCota->start ();
}

// Texto y color del indicador segun el estado del enlace. Al perder los datos
// (mas de 3 s sin tramas): rojo, aviso en el panel de vuelo, pitido (y otro
// cada 5 s mientras dure) y nota en el log; al recuperarlos, nota en el log.
void BarraEstado::refrescar()
{
    const qint64 ahora = m_reloj.elapsed ();
    const MonitorEnlace::Estado e = m_monitor.estado (ahora);

    QString fondo = QStringLiteral("#616161"), letra = QStringLiteral("white");
    switch (e) {
    case MonitorEnlace::Estado::Desconectado: break;
    case MonitorEnlace::Estado::Esperando:
    case MonitorEnlace::Estado::Lento:   fondo = QStringLiteral("#ffb300"); letra = QStringLiteral("black"); break;
    case MonitorEnlace::Estado::Bien:    fondo = QStringLiteral("#2e7d32"); break;
    case MonitorEnlace::Estado::Perdido: fondo = QStringLiteral("#c62828"); break;
    }
    m_lEnlace->setText (m_monitor.texto (ahora));
    m_lTiempoConexion->setText (m_monitor.textoTiempo (ahora));
    m_lEnlace->setStyleSheet (QStringLiteral("QLabel { background: %1; color: %2; padding: 1px 8px;"
                                             " border-radius: 3px; font-weight: bold; }")
                                  .arg (fondo, letra));

    LogHandler& logHandler = LogHandler::getInstance ();
    if (e == MonitorEnlace::Estado::Perdido) {
        m_panelVuelo->setAviso (tr("SIN DATOS DEL DRON hace %1 s")
                                    .arg (m_monitor.msDesdeUltima (ahora) / 1000));
        if (m_estadoEnlace != MonitorEnlace::Estado::Perdido || ahora - m_ultimoPitido > 5000) {
            QApplication::beep ();
            m_ultimoPitido = ahora;
        }
        if (m_estadoEnlace != MonitorEnlace::Estado::Perdido)
            logHandler.appendLogMessage ("Enlace: sin datos del dron (" + m_monitor.descripcion () + ")");
    } else {
        m_panelVuelo->setAviso (QString());
        if (m_estadoEnlace == MonitorEnlace::Estado::Perdido && e == MonitorEnlace::Estado::Bien)
            logHandler.appendLogMessage ("Enlace: datos recuperados");
    }
    m_estadoEnlace = e;
}
