#include "bluez.h"

#include <QDBusMetaType>
#include <QDBusMessage>
#include <QtTest>

// The test owns a private bus. It never asks the host Bluetooth daemon to scan,
// pair, or change the adapter's power state.
namespace {
const QString radio = "/org/bluez/hci0";
const QString path = radio + "/dev_00_11_22_33_44_55";
} // namespace

class FakeAdapter : public QObject {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.bluez.Adapter1")
  public:
    bool scanning = false;
  public slots:
    void StartDiscovery() { scanning = true; }
    void StopDiscovery() { scanning = false; }
};

class FakeBuds : public QObject {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.bluez.Device1")
  public:
    bool paired = false, connected = false;
  public slots:
    void Pair() { paired = true; }
    void Connect() { connected = paired; }
};

class Manager : public QObject {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.freedesktop.DBus.ObjectManager")
  public:
    FakeBuds buds;
    FakeAdapter adapter;
    bool present = false, powered = true;
  public slots:
    Objects GetManagedObjects() {
        Objects result;
        result[QDBusObjectPath(radio)]["org.bluez.Adapter1"] = {{"Powered", powered}};
        if (present)
            result[QDBusObjectPath(path)]["org.bluez.Device1"] = {{"Name", "CMF Buds Pro 2"},
                                                                  {"Address", "00:11:22:33:44:55"},
                                                                  {"Connected", buds.connected},
                                                                  {"Paired", buds.paired}};
        return result;
    }
  signals:
    void InterfacesAdded(const QDBusObjectPath &path, const Interfaces &interfaces);
    void InterfacesRemoved(const QDBusObjectPath &path, const QStringList &interfaces);
};

class BluezTests : public QObject {
    Q_OBJECT
  private slots:
    void adapterPairingAndDisconnection() {
        auto bus = QDBusConnection::sessionBus();
        QVERIFY(bus.isConnected());
        qDBusRegisterMetaType<Interfaces>();
        qDBusRegisterMetaType<Objects>();
        Manager manager;
        QVERIFY(bus.registerService("org.bluez"));
        QVERIFY(
            bus.registerObject("/", &manager, QDBusConnection::ExportAllSlots | QDBusConnection::ExportAllSignals));
        QVERIFY(bus.registerObject(radio, &manager.adapter, QDBusConnection::ExportAllSlots));
        QVERIFY(bus.registerObject(path, &manager.buds, QDBusConnection::ExportAllSlots));

        Bluez bluez;
        bluez.start();
        QTRY_COMPARE(bluez.state, "unpaired");
        bluez.act();
        QTRY_VERIFY(manager.adapter.scanning);
        manager.present = true;
        emit manager.InterfacesAdded(QDBusObjectPath(path), manager.GetManagedObjects()[QDBusObjectPath(path)]);
        QTRY_COMPARE(bluez.state, "found");
        QTRY_VERIFY(!manager.adapter.scanning);
        QCOMPARE(bluez.address, "00:11:22:33:44:55");
        QVERIFY(!manager.buds.paired);
        bluez.act();
        QTRY_COMPARE(bluez.state, "online");
        QVERIFY(manager.buds.paired);
        QVERIFY(manager.buds.connected);
        manager.buds.connected = false;
        auto signal = QDBusMessage::createSignal(path, "org.freedesktop.DBus.Properties", "PropertiesChanged");
        signal << "org.bluez.Device1" << QVariantMap{{"Connected", false}} << QStringList{};
        QVERIFY(bus.send(signal));
        QTRY_COMPARE(bluez.state, "paired");
        bluez.act();
        QTRY_COMPARE(bluez.state, "online");
        manager.present = false;
        emit manager.InterfacesRemoved(QDBusObjectPath(path), {"org.bluez.Device1"});
        QTRY_COMPARE(bluez.state, "unpaired");
        QVERIFY(bluez.address.isEmpty());
        manager.powered = false;
        bluez.rescan();
        QTRY_COMPARE(bluez.state, "off");
    }
};

int main(int argc, char **argv) {
    if (!qEnvironmentVariableIsSet("DBUS_SESSION_BUS_ADDRESS"))
        return 1;
    qputenv("DBUS_SYSTEM_BUS_ADDRESS", qgetenv("DBUS_SESSION_BUS_ADDRESS"));
    QCoreApplication app(argc, argv);
    BluezTests tests;
    return QTest::qExec(&tests, argc, argv);
}
#include "bluez_tests.moc"
