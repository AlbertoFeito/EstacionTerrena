#include "PlanDron.h"

#include "Protocolo/ProyeccionMercator.h"

#include <cmath>

namespace PlanDron {

// Mercator y truncado a enteros con el norte primero. Es lo que hacia
// CControladora con QPoint(norte, este): la conversion de double a int de
// QPoint trunca hacia cero, y aqui se hace igual a proposito.
QPointF metros(const QGeoCoordinate &pos)
{
    const QPointF m = ProyeccionMercator::aMetros(pos);
    return QPointF(double(int(m.y())), double(int(m.x())));
}

// La vuelta de metros(): la posicion que vuela el dron.
QGeoCoordinate comoLlega(const QGeoCoordinate &pos)
{
    const QPointF m = metros(pos);
    return ProyeccionMercator::aGeo(QPointF(m.y(), m.x()));
}

// Campo a campo como en onEnviaPlan: modo, norte, este, altura y velocidad en
// m/s (los parametros quedan a 0, los valores por defecto de sPUNTOXYZ).
sPUNTOXYZ punto(const E_Punto &p)
{
    const QPointF m = metros(p.pos);
    sPUNTOXYZ s;
    s.modo = char(p.modo);
    s.x = float(m.x());
    s.y = float(m.y());
    s.z = p.altura;
    s.velocidad = p.velocidad;
    return s;
}

// Lo que impediria mandar la ruta tal cual: el numero de puntos fijo de la
// trama, el modo que cabe en su byte y que no haya numeros sin sentido.
QStringList incumplimientos(const QList<E_Punto> &ruta)
{
    QStringList fallos;
    if (ruta.size() != Tramas::kPuntosPlan)
        fallos << QStringLiteral("La trama del plan lleva %1 puntos y la ruta tiene %2.")
                      .arg(Tramas::kPuntosPlan).arg(ruta.size());
    for (int i = 0; i < ruta.size(); ++i) {
        const E_Punto &p = ruta[i];
        const QString nombre = QStringLiteral("P%1").arg(i + 1);
        if (p.modo < 0 || p.modo > kModoMaximo)
            fallos << QStringLiteral("%1: modo %2, y la trama admite de 0 a %3.").arg(nombre).arg(p.modo).arg(kModoMaximo);
        if (!p.pos.isValid())
            fallos << QStringLiteral("%1: posición sin dato.").arg(nombre);
        if (!std::isfinite(p.altura) || !std::isfinite(p.velocidad))
            fallos << QStringLiteral("%1: altura o velocidad sin dato.").arg(nombre);
    }
    return fallos;
}

// Rellena la trama si la ruta cumple; si no, deja \a salida sin tocar.
bool armar(const QList<E_Punto> &ruta, sPUNTOXYZ (&salida)[Tramas::kPuntosPlan], QString *motivo)
{
    const QStringList fallos = incumplimientos(ruta);
    if (!fallos.isEmpty()) {
        if (motivo)
            *motivo = fallos.join(QLatin1Char('\n'));
        return false;
    }
    for (int i = 0; i < Tramas::kPuntosPlan; ++i)
        salida[i] = punto(ruta[i]);
    return true;
}

} // namespace PlanDron
