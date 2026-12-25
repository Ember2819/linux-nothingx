#include "backend.h"
#include "finishprovider.h"
#include "theme.h"
#include "translator.h"

#include <QDBusMessage>
#include <QDBusMetaType>
#include <QDBusPendingReply>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QtTest>
#include <sys/socket.h>
#include <unistd.h>
#include <bluetooth/bluetooth.h>
#include <bluetooth/rfcomm.h>

// The test owns a private bus. The linker's socket wrappers also keep the
// direct RFCOMM fallback entirely inside this process.
namespace {
const QString radio = "/org/bluez/hci0";
const QString path = radio + "/dev_00_11_22_33_44_55";
const QString service = "aeac4a03-dff5-498f-843a-34487cf133eb";
int directChannel = 0;
bool refuseDirect = true;
QDBusUnixFileDescriptor directPeer;

int makePair(QDBusUnixFileDescriptor &peer) {
    int fds[2];
    if (::socketpair(AF_UNIX, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0, fds))
        qFatal("socketpair failed");
    peer.giveFileDescriptor(fds[0]);
    return fds[1];
}

void answerBattery(int socket) {
    char bytes[256];
    QTRY_VERIFY(::recv(socket, bytes, sizeof bytes, MSG_DONTWAIT | MSG_PEEK) > 0);
    const auto count = ::recv(socket, bytes, sizeof bytes, MSG_DONTWAIT);
    QVERIFY(count > 0);
    const auto requests = Buds::Decoder().feed(QByteArray(bytes, count));
    QCOMPARE(requests.size(), 1);
    QCOMPARE(requests.first().command, Buds::Battery);
    auto response = Buds::encode({0x4007, QByteArray::fromHex("020264035f"), requests.first().sequence});
    QCOMPARE(::send(socket, response.constData(), response.size(), MSG_NOSIGNAL), response.size());
}
} // namespace

extern "C" int __real_socket(int, int, int);
extern "C" int __wrap_socket(int family, int type, int protocol) {
    return family == AF_BLUETOOTH ? makePair(directPeer) : __real_socket(family, type, protocol);
}

extern "C" int __real_connect(int, const sockaddr *, socklen_t);
extern "C" int __wrap_connect(int fd, const sockaddr *address, socklen_t size) {
    if (address->sa_family != AF_BLUETOOTH)
        return __real_connect(fd, address, size);
    directChannel = reinterpret_cast<const sockaddr_rc *>(address)->rc_channel;
    if (!refuseDirect)
        return 0;
    errno = ECONNREFUSED;
    return -1;
}

class FakeAdapter : public QObject {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.bluez.Adapter1")
  public:
    bool scanning = false;
  public slots:
    void StartDiscovery() { scanning = true; }
    void StopDiscovery() { scanning = false; }
};

class FakeProfiles : public QObject, protected QDBusContext {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.bluez.ProfileManager1")
  public:
    QString owner, profile, uuid;
    QVariantMap options;
  public slots:
    void RegisterProfile(const QDBusObjectPath &target, const QString &id, const QVariantMap &settings) {
        owner = message().service();
        profile = target.path();
        uuid = id;
        options = settings;
    }
    void UnregisterProfile(const QDBusObjectPath &target) {
        if (target.path() == profile)
            profile.clear();
    }
};

class FakeBuds : public QObject, protected QDBusContext {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.bluez.Device1")
  public:
    bool paired = false, connected = false, resolved = true, refuse = false, deferSocket = false;
    int connects = 0, profiles = 0;
    FakeProfiles registration;
    QDBusUnixFileDescriptor peer;
    QString requested;
    void notify(const QVariantMap &properties) {
        auto signal = QDBusMessage::createSignal(path, "org.freedesktop.DBus.Properties", "PropertiesChanged");
        signal << "org.bluez.Device1" << properties << QStringList{};
        QVERIFY(QDBusConnection::sessionBus().send(signal));
    }
    QDBusPendingCall offer(const QString &device) {
        auto call = QDBusMessage::createMethodCall(registration.owner, registration.profile, "org.bluez.Profile1",
                                                   "NewConnection");
        QDBusUnixFileDescriptor socket;
        socket.giveFileDescriptor(makePair(peer));
        call << QDBusObjectPath(device) << QVariant::fromValue(socket) << QVariantMap{};
        return QDBusConnection::sessionBus().asyncCall(call);
    }
  public slots:
    void Pair() { paired = true; }
    void Connect() {
        ++connects;
        connected = paired;
    }
    void ConnectProfile(const QString &id) {
        ++profiles;
        requested = id;
        if (refuse)
            return sendErrorReply("org.bluez.Error.Failed", "Connection refused");
        if (deferSocket)
            return;
        // As in BlueZ, the client must accept the descriptor before the
        // ConnectProfile call completes.
        setDelayedReply(true);
        const auto request = message();
        auto *offerCall = new QDBusPendingCallWatcher(offer(path), this);
        connect(offerCall, &QDBusPendingCallWatcher::finished, this, [request](auto *call) {
            QDBusPendingReply<> result = *call;
            call->deleteLater();
            QDBusConnection::sessionBus().send(result.isError() ? request.createErrorReply(result.error())
                                                                : request.createReply());
        });
    }
};

class Manager : public QObject {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.freedesktop.DBus.ObjectManager")
  public:
    FakeBuds buds;
    FakeAdapter adapter;
    bool present = false, powered = true;
    bool publish() {
        auto bus = QDBusConnection::sessionBus();
        return bus.registerObject("/", this,
                                  QDBusConnection::ExportAllSlots | QDBusConnection::ExportAllSignals) &&
               bus.registerObject(radio, &adapter, QDBusConnection::ExportAllSlots) &&
               bus.registerObject(path, &buds, QDBusConnection::ExportAllSlots) &&
               bus.registerObject("/org/bluez", &buds.registration, QDBusConnection::ExportAllSlots);
    }
  public slots:
    Objects GetManagedObjects() {
        Objects result;
        result[QDBusObjectPath(radio)]["org.bluez.Adapter1"] = {{"Powered", powered}};
        if (present)
            result[QDBusObjectPath(path)]["org.bluez.Device1"] = {{"Name", "CMF Buds Pro 2"},
                                                                  {"Address", "00:11:22:33:44:55"},
                                                                  {"Connected", buds.connected},
                                                                  {"ServicesResolved", buds.resolved},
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
    void initTestCase() {
        auto bus = QDBusConnection::sessionBus();
        QVERIFY(bus.isConnected());
        qDBusRegisterMetaType<Interfaces>();
        qDBusRegisterMetaType<Objects>();
        QVERIFY(bus.registerService("org.bluez"));
    }
    void init() {
        directChannel = 0;
        refuseDirect = true;
        directPeer = {};
    }
    void adapterPairingAndDisconnection() {
        Manager manager;
        QVERIFY(manager.publish());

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
        manager.buds.notify({{"Connected", false}});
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

    void connectedWhileControlsAreRefused() {
        Manager manager;
        auto &buds = manager.buds;
        manager.present = buds.paired = buds.connected = buds.refuse = true;
        buds.resolved = false;
        QVERIFY(manager.publish());

        QTemporaryDir dir;
        Translator translator(dir.path() + "/language");
        Theme theme(dir.path());
        Backend backend;
        QQmlApplicationEngine engine;
        engine.addImageProvider("finish", new FinishProvider);
        engine.rootContext()->setContextProperty("translator", &translator);
        engine.rootContext()->setContextProperty("theme", &theme);
        engine.rootContext()->setContextProperty("backend", &backend);
        engine.load(QUrl("qrc:/Main.qml"));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window);
        auto *status = window->findChild<QQuickItem *>("connectionStatus");
        auto *heading = window->findChild<QQuickItem *>("connectionHeading");
        auto *button = window->findChild<QQuickItem *>("connect");
        QVERIFY(status && heading && button);

        backend.start();
        QTRY_COMPARE(backend.stage(), "linking");
        QVERIFY(backend.bluetoothConnected());
        QCOMPARE(status->property("text").toString(), "Bluetooth connected");
        QCOMPARE(buds.profiles, 0);
        buds.resolved = true;
        buds.notify({{"ServicesResolved", true}});
        QTRY_COMPARE_WITH_TIMEOUT(backend.stage(), "failed", 6500);
        QCOMPARE(buds.profiles, 2);
        QCOMPARE(buds.registration.uuid, service);
        QCOMPARE(buds.registration.options["Role"].toString(), "client");
        QCOMPARE(buds.requested, service);
        QCOMPARE(directChannel, 15);
        QCOMPARE(buds.connects, 0);
        QCOMPARE(backend.error(), "Connection refused");
        QCOMPARE(status->property("text").toString(), "Bluetooth connected");
        QCOMPARE(heading->property("text").toString(), "Controls unavailable");
        QCOMPARE(button->property("text").toString(), "Retry controls");
        QVERIFY(backend.values().isEmpty());
        QTest::qWait(100);
        if (qEnvironmentVariableIsSet("NOTHINGX_TEST_SHOTS"))
            QVERIFY(window->grabWindow().save(qEnvironmentVariable("NOTHINGX_TEST_SHOTS") + "/refused.png"));

        buds.refuse = false;
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                          button->mapToScene(button->boundingRect().center()).toPoint());
        QTRY_VERIFY(buds.peer.isValid());
        answerBattery(buds.peer.fileDescriptor());
        QTRY_COMPARE(backend.stage(), "ready");
        QCOMPARE(backend.values()["battery3"].toInt(), 95);
        QCOMPARE(status->property("text").toString(), "Connected");
        QCOMPARE(buds.connects, 0);
        QVERIFY(backend.error().isEmpty());

        buds.connected = false;
        buds.notify({{"Connected", false}});
        QTRY_COMPARE(backend.stage(), "paired");
        QTRY_VERIFY(buds.registration.profile.isEmpty());
        QCOMPARE(status->property("text").toString(), "Disconnected");
        QVERIFY(!backend.bluetoothConnected());
        QVERIFY(backend.values().isEmpty());
    }

    void directFallbackWhenProfileUnavailable() {
        Manager manager;
        manager.present = manager.buds.paired = manager.buds.connected = manager.buds.refuse = true;
        QVERIFY(manager.publish());
        refuseDirect = false;
        Backend backend;
        backend.start();
        QTRY_COMPARE(directChannel, 15);
        answerBattery(directPeer.fileDescriptor());
        QTRY_COMPARE(backend.stage(), "ready");
        QCOMPARE(manager.buds.profiles, 1);
        QCOMPARE(manager.buds.connects, 0);
        QVERIFY(manager.buds.registration.profile.isEmpty());
        QVERIFY(backend.bluetoothConnected());
    }

    void rejectUnrelatedAndStaleSockets() {
        Manager manager;
        auto &buds = manager.buds;
        manager.present = buds.paired = buds.connected = buds.deferSocket = true;
        QVERIFY(manager.publish());
        Backend backend;
        backend.start();
        QTRY_COMPARE(buds.profiles, 1);
        const auto previous = buds.registration.profile;
        QDBusPendingReply<> unrelated = buds.offer(radio + "/dev_11_22_33_44_55_66");
        QTRY_VERIFY(unrelated.isFinished());
        QCOMPARE(unrelated.error().name(), "org.bluez.Error.Rejected");
        QCOMPARE(backend.stage(), "linking");

        buds.connected = false;
        buds.notify({{"Connected", false}});
        QTRY_COMPARE(backend.stage(), "paired");
        QTRY_VERIFY(buds.registration.profile.isEmpty());
        buds.connected = true;
        buds.notify({{"Connected", true}});
        QTRY_COMPARE(buds.profiles, 2);
        const auto current = buds.registration.profile;
        QVERIFY(previous != current);
        buds.registration.profile = previous;
        QDBusPendingReply<> stale = buds.offer(path);
        QTRY_VERIFY(stale.isFinished());
        QVERIFY(stale.isError());
        buds.registration.profile = current;
        QDBusPendingReply<> valid = buds.offer(path);
        QTRY_VERIFY(valid.isFinished());
        QVERIFY(!valid.isError());
        answerBattery(buds.peer.fileDescriptor());
        QTRY_COMPARE(backend.stage(), "ready");
        QCOMPARE(directChannel, 0);
    }
};

int main(int argc, char **argv) {
    if (!qEnvironmentVariableIsSet("DBUS_SESSION_BUS_ADDRESS"))
        return 1;
    qputenv("DBUS_SYSTEM_BUS_ADDRESS", qgetenv("DBUS_SESSION_BUS_ADDRESS"));
    QStandardPaths::setTestModeEnabled(true);
    QGuiApplication app(argc, argv);
    QCoreApplication::setOrganizationName("nothingx-tests");
    QQuickStyle::setStyle("Material");
    BluezTests tests;
    return QTest::qExec(&tests, argc, argv);
}
#include "bluez_tests.moc"
