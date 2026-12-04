// Pruebas de la ventana del log (LogHandler).
#include "logger/LogHandler.h"

#include <QDir>
#include <QTemporaryDir>
#include <QTextBlock>
#include <QThread>
#include <QtTest>

class TestLog : public QObject
{
    Q_OBJECT
private slots:
    void initTestCase();
    void mensajesDeOtroHiloPasanPorLaInterfaz();

private:
    QTemporaryDir m_dir;
};

// Cuenta las lineas de la ventana que contienen \a texto.
static int lineasCon(const LogHandler &log, const QString &texto)
{
    int n = 0;
    for (QTextBlock b = log.document()->begin(); b.isValid(); b = b.next())
        n += b.text().contains(texto) ? 1 : 0;
    return n;
}

// El log escribe log/log.txt en la carpeta de trabajo: a una temporal.
void TestLog::initTestCase()
{
    QVERIFY(m_dir.isValid());
    QDir::setCurrent(m_dir.path());
    LogHandler &log = LogHandler::getInstance();
    log.uninstallMessageHandler();
    log.installMessageHandler();
}

// Lo que se escribe desde otro hilo (qDebug, como el lector de teselas de
// libmapa, o appendLogMessage) no toca la ventana desde ese hilo: queda
// encolado y entra cuando el hilo de la interfaz atiende sus eventos. Antes
// entraba al momento desde el otro hilo y corrompia la memoria (bitacora §38).
void TestLog::mensajesDeOtroHiloPasanPorLaInterfaz()
{
    LogHandler &log = LogHandler::getInstance();
    const int n = 200;
    QThread *hilo = QThread::create([&log, n]() {
        for (int i = 0; i < n; ++i) {
            qDebug() << "desde el hilo" << i;
            log.appendLogMessage(QStringLiteral("anotado desde el hilo %1").arg(i));
        }
    });
    hilo->start();
    // Mientras, el hilo de la interfaz tambien escribe (sin atender eventos).
    for (int i = 0; i < n; ++i)
        log.appendLogMessage(QStringLiteral("desde la interfaz %1").arg(i));
    QVERIFY(hilo->wait(10000));
    delete hilo;

    QCOMPARE(lineasCon(log, QStringLiteral("desde la interfaz")), n);
    QCOMPARE(lineasCon(log, QStringLiteral("desde el hilo")), 0);
    QCOMPARE(lineasCon(log, QStringLiteral("anotado desde el hilo")), 0);

    QCoreApplication::processEvents();
    QCOMPARE(lineasCon(log, QStringLiteral("desde el hilo")), 2 * n);
    QCOMPARE(lineasCon(log, QStringLiteral("anotado desde el hilo")), n);

    // Y lo del hilo de la interfaz entra al momento, como siempre.
    qInfo() << "desde la interfaz, por qInfo";
    QCOMPARE(lineasCon(log, QStringLiteral("por qInfo")), 1);
}

QTEST_MAIN(TestLog)
#include "test_log.moc"
