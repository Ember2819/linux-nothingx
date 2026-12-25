#include "bluez.h"

#include <QDBusMetaType>
#include <QDBusPendingReply>
#include <QDBusServiceWatcher>
#include <QRegularExpression>

namespace {
const QString service = "org.bluez";
const QString adapterInterface = "org.bluez.Adapter1";
const QString deviceInterface = "org.bluez.Device1";
const QString propertiesInterface = "org.freedesktop.DBus.Properties";
const QString manager = "org.freedesktop.DBus.ObjectManager";

QDBusMessage methodCall(const QString &path, const QString &interface, const QString &method) {
    return QDBusMessage::createMethodCall(service, path, interface, method);
}
} // namespace

Bluez::Bluez(QObject *parent) : QObject(parent) {
    qDBusRegisterMetaType<Interfaces>();
    qDBusRegisterMetaType<Objects>();
    debounce.setSingleShot(true);
    scan.setSingleShot(true);
    connect(&debounce, &QTimer::timeout, this, &Bluez::refresh);
    connect(&scan, &QTimer::timeout, this, [this] {
        stopScan();
        if (state == "scanning")
            error = tr("No buds found. Check pairing mode and search again.");
        refresh();
    });
}

Bluez::~Bluez() {
    stopScan();
}

void Bluez::start() {
    auto *watcher = new QDBusServiceWatcher(service, bus, QDBusServiceWatcher::WatchForOwnerChange, this);
    connect(watcher, &QDBusServiceWatcher::serviceOwnerChanged, this,
            [this](const QString &, const QString &, const QString &next) {
                owner = next;
                schedule();
            });
    bus.connect(service, "/", manager, "InterfacesAdded", this, SLOT(schedule()));
    bus.connect(service, "/", manager, "InterfacesRemoved", this, SLOT(schedule()));
    bus.connect(service, {}, propertiesInterface, "PropertiesChanged", this,
                SLOT(properties(QString, QVariantMap, QStringList)));
    // Only accept profile callbacks from the unique owner of org.bluez.
    auto lookup = QDBusMessage::createMethodCall("org.freedesktop.DBus", "/org/freedesktop/DBus",
                                                 "org.freedesktop.DBus", "GetNameOwner");
    lookup << service;
    auto *call = new QDBusPendingCallWatcher(bus.asyncCall(lookup, 3000), this);
    connect(call, &QDBusPendingCallWatcher::finished, this, [this, call] {
        QDBusPendingReply<QString> reply = *call;
        call->deleteLater();
        if (!reply.isError() && owner.isEmpty())
            owner = reply.value();
        refresh();
    });
}

bool Bluez::matches(const QVariantMap &device) {
    static const QRegularExpression name(
        R"(^cmf[\s_-]*(?:by nothing[\s_-]+)?buds[\s_-]*pro[\s_-]*2(?:\s*\(\d+\))?$)",
        QRegularExpression::CaseInsensitiveOption);
    // A local alias can be unrelated to the name advertised by the buds.
    return name.match(device["Name"].toString().trimmed()).hasMatch() ||
           name.match(device["Alias"].toString().trimmed()).hasMatch();
}

void Bluez::schedule() {
    if (!debounce.isActive())
        debounce.start(70);
}

void Bluez::properties(const QString &interface, const QVariantMap &values, const QStringList &invalid) {
    if (interface != deviceInterface && interface != adapterInterface)
        return;
    for (const auto &key : {"Connected", "Paired", "Name", "Alias", "Powered", "ServicesResolved"})
        if (values.contains(key) || invalid.contains(key))
            schedule();
}

void Bluez::refresh() {
    if (querying) {
        again = true;
        return;
    }
    querying = true;
    auto *call =
        new QDBusPendingCallWatcher(bus.asyncCall(methodCall("/", manager, "GetManagedObjects"), 4000), this);
    connect(call, &QDBusPendingCallWatcher::finished, this, [this, call, requestedOwner = owner] {
        QDBusPendingReply<Objects> reply = *call;
        call->deleteLater();
        querying = false;
        if (requestedOwner != owner) {
            again = true;
        } else if (reply.isError()) {
            state = "unavailable";
            address.clear();
            error = reply.error().message();
            emit changed();
        } else {
            update(reply.value());
        }
        if (again) {
            again = false;
            schedule();
        }
    });
}

void Bluez::update(const Objects &objects) {
    if (!operation.isEmpty())
        return;
    bool powered = false;
    adapter.clear();
    for (auto it = objects.begin(); it != objects.end(); ++it) {
        if (!it->contains(adapterInterface))
            continue;
        if (!powered || it.key().path() == scanningOn) {
            adapter = it.key().path();
            powered = it->value(adapterInterface)["Powered"].toBool();
        }
    }
    QString next = adapter.isEmpty() ? "missing" : !powered ? "off" : scan.isActive() ? "scanning" : "unpaired";
    QString path, mac;
    servicesResolved = false;
    int best = 0;
    for (auto it = objects.begin(); powered && it != objects.end(); ++it) {
        const auto d = it->value(deviceInterface);
        if (d.isEmpty() || !matches(d) || d["Address"].toString().isEmpty())
            continue;
        const bool paired = d["Paired"].toBool();
        const bool connected = d["Connected"].toBool() && paired;
        if (!paired && !scan.isActive() && it.key().path() != device)
            continue;
        const int rank = (connected ? 6 : paired ? 4 : 2) + (it.key().path() == device);
        if (rank <= best)
            continue;
        best = rank;
        path = it.key().path();
        mac = d["Address"].toString();
        servicesResolved = connected && d.value("ServicesResolved", true).toBool();
        next = connected ? "online" : paired ? "paired" : "found";
    }
    if (next != "scanning")
        stopScan();
    if (next == "online" || (next == "found" && state == "scanning") || state == "unavailable")
        error.clear();
    device = path;
    address = mac;
    state = next;
    emit changed();
}

void Bluez::stopScan() {
    scan.stop();
    if (!scanningOn.isEmpty()) {
        bus.call(methodCall(scanningOn, adapterInterface, "StopDiscovery"), QDBus::NoBlock);
        scanningOn.clear();
    }
}

void Bluez::invoke(const QString &path, const QString &interface, const QString &method, const QVariantList &args) {
    auto message = methodCall(path, interface, method);
    message.setArguments(args);
    operation = method;
    auto *call = new QDBusPendingCallWatcher(bus.asyncCall(message, 30000), this);
    connect(call, &QDBusPendingCallWatcher::finished, this, [this, call, method, path] {
        QDBusPendingReply<> reply = *call;
        call->deleteLater();
        operation.clear();
        if (reply.isError()) {
            error = reply.error().message();
        } else if (method == "StartDiscovery") {
            scanningOn = path;
            scan.start(12000);
        } else if (method == "Pair") {
            state = "connecting";
            invoke(path, deviceInterface, "Connect");
            return;
        }
        refresh();
    });
    emit changed();
}

void Bluez::rescan() {
    if (!operation.isEmpty())
        return;
    error.clear();
    stopScan();
    refresh();
}

void Bluez::act() {
    if (!operation.isEmpty())
        return;
    error.clear();
    if (state == "off") {
        state = "checking";
        invoke(adapter, propertiesInterface, "Set",
               {adapterInterface, "Powered", QVariant::fromValue(QDBusVariant(true))});
    } else if (state == "unpaired") {
        state = "scanning";
        invoke(adapter, adapterInterface, "StartDiscovery");
    } else if (state == "found" || state == "paired") {
        const bool pair = state == "found";
        state = pair ? "pairing" : "connecting";
        invoke(device, deviceInterface, pair ? "Pair" : "Connect");
    } else {
        rescan();
    }
}
