#ifndef CCONTROLADORA_H
#define CCONTROLADORA_H

#include <QObject>
#include "Mapa/MapaMision.h"
class VistaTelemetria;
class BarraEstado;
class MenusEstacion;
class PanelesMapa;
#include "Protocolo/ProyeccionMercator.h"
#include "Protocolo/Tramas.h"
#include "Protocolo/SeguimientoCumplidos.h"
#include "Widgets/PanelVuelo.h"
#include "Ci_Principal.h"
#include "qfi/qfi_EADI.h"
#include <QPixmap>
#include <QGeoCoordinate>
#include "Widgets/Widget_Drones.h"
#include "Widgets/Widget_ControlObjetivo.h"
#include "Widgets/widget_mandos.h"
#include "Widgets/Widget_Conexion.h"
#include "Widgets/Widget_Graficas.h"
#include "Widgets/Widget_Puntos.h"
#include <stddef.h>
#include <stdio.h>
#include "autopiloto/CoordGPSaPosicion.h"
#include "autopiloto/rtwtypes.h"

#include <QTime>


#include "AlturaWorker.h"
#include "LocationValidator.h"

#include "Widgets/Widget_Mandos_Cuadroptero.h"
#include "Widgets/Widget_Estado_Cuadroptero.h"

#include <Widgets/Widget_Ganancias_Control.h>

#include "Estructuras/Estructuras.h"

#include "Vuelos/GrabadorVuelo.h"

class GrabadorVuelo;

class CControladora : public QObject
{
    Q_OBJECT
public:
    explicit CControladora(QObject *parent = nullptr);

    void initPrincipal();
    void initTabOpciones();

    void conecciones();
    void preparaDataBase();

public slots:
    void Conectado(bool conectado);
    void mostrarMuestraReproducida(const MuestraVuelo &m);
    void pintarPlanReproducido(const QVector<PuntoPlan> &plan);

    QList<QPointF> sL_cambiaProyeccion();

    void onNewTramaConstanteReceived(const char a, const char b, const char c, const sTRAMA1 &s_28, const sTRAMA2 &s_34);
    void onNewPlanificacionReceived(sPUNTOXYZ *puntosRecividos, int NumParametros);
    void onEnviaPlan();

    void onNewCuadropteros(const sCUADROPTEROS &s_cuadropteros);

    QPointF sL_cambiaProyeccionPunto(QGeoCoordinate pos);

private slots:
    void on_EliminarPunto(QString s);
    void on_DetenerCO();
    void on_IniciarCO();

private:
    Ci_Principal *mPrincipal;
    // Lo que viste la ventana (Ventana/): menus y barra de herramientas,
    // paneles sobre el mapa y barra de estado.
    MenusEstacion *m_menus = nullptr;
    PanelesMapa *m_paneles = nullptr;
    BarraEstado *m_barraEstado = nullptr;

    MapaMision *m_mapa = nullptr;
    QString dirPaqueteMapa() const;
    void crearMapa();
    void pintarRutaEnMapa(bool visible);

    // Acuses del dron: el plan y los mandos se dan por recibidos solo cuando
    // el dron contesta; si no contesta a tiempo se avisa, y si rechaza el plan
    // se reenvia como mucho kMaxReintentosPlan veces.
    void enviarMandos();
    void crearEsperasDeAcuse();
    QTimer *m_esperaAcusePlan = nullptr;
    QTimer *m_esperaAcuseMandos = nullptr;
    int m_reintentosPlan = 0;
    static constexpr int kMaxReintentosPlan = 3;
    static constexpr int kEsperaAcuseMs = 3000;
    void limpiarVueloEnMapa();

    qfi_EADI *indicador;
    QTabWidget *tabOpciones;

    Widget_Drones *m_wDrones;

    Widget_ControlObjetivo *m_wControlObjetivo = nullptr;
    Widget_Mandos *m_wMandos;
    Widget_Mandos_Cuadroptero *m_wMandosCuadroptero;
    Widget_Conexion *m_wConexion;
    Widget_Graficas *m_wGraficas = nullptr;
    Widget_Puntos *m_wPuntos;
    Widget_Ganancias_Control *m_wGanancias;

    bool m_estadoDronAdoptado = false;   // la pestaña de Mandos ya tomo el regimen del dron
    int m_posicionValida = -1;   // ultima validez avisada en el log (-1: ninguna)
    GrabadorVuelo *m_grabador = nullptr;   // graba el vuelo (casilla "Guardar")
    QList<QPointF> m_planEnDron;           // ultimo plan confirmado por el dron (norte, este)
    // Reproduccion: plan del vuelo grabado en ese momento y sus cumplidos.
    QList<QPointF> m_planReproducido;
    SeguimientoCumplidos m_cumplidosReproducidos;
    int m_puntoReproducido = -1;

    bool m_ControlObjetivo = false;
    bool m_Conectado = false;
    QTime start_time_;
    int vueloID;
    int dronID;
    int tipoDrone = 0;
    QString DronID = "";

    QGeoCoordinate geoPos;
    bool primeraCoordenada = false;

    QList<QPointF> listPuntoF{};
    SeguimientoCumplidos m_cumplidos;      // que puntos del plan ha cumplido el dron
    void marcarCumplidos(const QPointF &cumplir, const QGeoCoordinate &posDron);
    int m_puntoActual = -1;                // punto del plan al que va el dron

    // Panel de vuelo (sobre el mapa).
    PanelVuelo *m_panelVuelo = nullptr;
    // Lo que dice la telemetria se pinta en VistaTelemetria; aqui solo lo que
    // no es pintar (validar, casa, cumplidos, grabar).
    VistaTelemetria *m_vista = nullptr;
    void procesarTelemetria(const MuestraVuelo &m, int tipoDron, bool rumbosComoLibreriaAntigua);
    void refrescarControlObjetivo();
    QVector<PuntoPlan> planConfirmado() const;

    // Puntos de ruta a enviar
    sPUNTOXYZ puntosEnviar[Tramas::kPuntosPlan];

    std::unique_ptr<AlturaWorker> alturaWorkerPTR;

    // Botones de enviar fijos debajo de su pestaña, por el widget del que salieron.
    QHash<QObject *, QPushButton *> m_botonesFijos;


    sMANDOS mandos;

    LocationValidator validator;
    void updateStatus(double lat, double lon, bool isValid);
    bool eventFilter(QObject *obj, QEvent *event) override;

    bool m_esperandoPuntoInicial;
};

#endif // CCONTROLADORA_H
