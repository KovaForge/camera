// The QR chip's state: what is kept of a code. A stand-in
// NetworkManager on the session bus takes the place of the system one.
#include "controller.h"
#include "fake_nm.h"

#include <QDBusConnectionInterface>
#include <QTest>

using namespace omacam;

// Joins go to the system bus: point it at the session bus. libdbus reads the
// addresses once, so before anything connects.
static const bool redirected = [] {
    const QByteArray session = qgetenv("DBUS_SESSION_BUS_ADDRESS");
    return !session.isEmpty() && qputenv("DBUS_SYSTEM_BUS_ADDRESS", session);
}();

class ControllerTest : public QObject
{
    Q_OBJECT
    FakeManager m_fake;

    // The code stays in the picture long enough to be read, then is touched.
    static void press(Controller &controller, const QString &code)
    {
        controller.showQr(code);
        QTest::qWait(450);
        controller.showQr(code);
        controller.pressQr();
    }

private Q_SLOTS:
    void initTestCase()
    {
        // Only the stand-in may answer there: checked below.
        if (!redirected)
            QSKIP("no session bus");
        qDBusRegisterMetaType<Settings>();
        QDBusConnection server = QDBusConnection::connectToBus(QDBusConnection::SessionBus, "server");
        if (!server.isConnected())
            QSKIP("no session bus");
        const QString name = QStringLiteral("org.freedesktop.NetworkManager");
        QVERIFY(server.registerService(name));
        QVERIFY(server.registerVirtualObject(Root, &m_fake, QDBusConnection::SubPath));
        QCOMPARE(QDBusConnection::systemBus().interface()->serviceOwner(name).value(), server.baseService());
    }

    void aJoinIsForgottenWithItsChip()
    {
        const QString code = QStringLiteral("WIFI:T:WPA;S:Home;P:12345678;;");
        Controller controller(true);
        press(controller, code);
        controller.joinQr();
        QTRY_COMPARE(controller.qrJoin(), Controller::Joined);
        QTRY_VERIFY_WITH_TIMEOUT(controller.qrTitle().isEmpty(), 5000);
        controller.showQr(code);
        QCOMPARE(controller.qrJoin(), Controller::NotJoined);
        m_fake.calls.clear();
        press(controller, code);
        controller.joinQr();
        QTRY_COMPARE(controller.qrJoin(), Controller::Joined);
        QVERIFY(m_fake.calls.contains(QStringLiteral("AddAndActivateConnection")));
    }
};

QTEST_MAIN(ControllerTest)
#include "tst_controller.moc"
