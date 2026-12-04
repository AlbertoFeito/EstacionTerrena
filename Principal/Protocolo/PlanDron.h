#ifndef PLANDRON_H
#define PLANDRON_H

#include "Estructuras/E_Punto.h"
#include "Estructuras/Estructuras.h"
#include "Protocolo/Tramas.h"

#include <QList>
#include <QPointF>
#include <QStringList>

/*!
 * \brief La ruta tal y como viaja al dron en la trama del plan ("uvw").
 *
 * Antes la conversion vivia dentro de CControladora (sL_cambiaProyeccion y
 * onEnviaPlan) y nadie mas podia usarla. Aqui la usan la estacion al enviar y
 * el planificador para comprobar que una ruta propuesta, tal como la recibira
 * el dron, sigue cumpliendo. NO cambia los bytes: Mercator de
 * ProyeccionMercator, norte primero, truncado a metros enteros, modo, altura
 * (z) y velocidad en m/s, y parametro_00..02 a 0. Los bytes los arma Tramas.
 */
namespace PlanDron {

//! Mayor modo de punto que admite la trama (0..4, ver sPUNTOXYZ).
constexpr int kModoMaximo = 4;

//! Metros Mercator que van al dron por \a pos: x = NORTE, y = ESTE, truncados
//! a enteros (hacia cero), como siempre. Es tambien con lo que se comparan los
//! puntos cumplidos que devuelve el dron.
QPointF metros(const QGeoCoordinate &pos);

//! La posicion que entiende el dron de verdad por \a pos (tras truncar): puede
//! estar hasta ~1,4 m de la planificada.
QGeoCoordinate comoLlega(const QGeoCoordinate &pos);

//! Un punto de la ruta como va en la trama.
sPUNTOXYZ punto(const E_Punto &p);

//! Lo que la trama no puede llevar en esta ruta, una frase por problema
//! (vacio si cumple): 10 puntos, modo 0..4 y numeros finitos.
QStringList incumplimientos(const QList<E_Punto> &ruta);

//! Los 10 puntos de la trama. false (y el motivo) si la ruta no cumple.
bool armar(const QList<E_Punto> &ruta, sPUNTOXYZ (&salida)[Tramas::kPuntosPlan], QString *motivo = nullptr);

} // namespace PlanDron

#endif // PLANDRON_H
