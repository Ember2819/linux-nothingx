#include "controlprofile.h"

#include <QDBusPendingReply>

namespace {
const QString uuid = "aeac4a03-dff5-498f-843a-34487cf133eb";
const QString manager = "org.bluez.ProfileManager1";
} // namespace

ControlProfile::ControlProfile() {
    deadline.setSingleShot(true);
    connect(&deadline, &QTimer::timeout, this, [this] { emit failed(tr("The control service timed out.")); });
}

ControlProfile::~ControlProfile() {
    close();
}

void ControlProfile::open(const QString &bluezOwner, const QString &devicePath) {
    close();
    owner = bluezOwner;
    device = devicePath;
    if (owner.isEmpty())
        return emit failed(tr("Bluetooth unavailable"));
    // A late reply from a previous attempt must never replace a newer socket.
    const QString request = "/org/nothingx/control_" + QString::number(++attempt);
    if (!bus.registerObject(request, this, QDBusConnection::ExportAllSlots))
        return emit failed(bus.lastError().message());
    path = request;
    deadline.start(8000);
    auto registration = QDBusMessage::createMethodCall(owner, "/org/bluez", manager, "RegisterProfile");
    registration << QDBusObjectPath(path) << uuid
                 << QVariantMap{{"Role", "client"}, {"AutoConnect", false}, {"RequireAuthentication", true}};
    auto *registrationCall = new QDBusPendingCallWatcher(bus.asyncCall(registration, 3000), this);
    connect(registrationCall, &QDBusPendingCallWatcher::finished, this, [this, request](auto *call) {
        call->deleteLater();
        if (path != request)
            return;
        QDBusPendingReply<> reply = *call;
        if (reply.isError())
            return emit failed(reply.error().message());
        auto connectProfile = QDBusMessage::createMethodCall(owner, device, "org.bluez.Device1", "ConnectProfile");
        connectProfile << uuid;
        auto *connection = new QDBusPendingCallWatcher(bus.asyncCall(connectProfile, 8000), this);
        connect(connection, &QDBusPendingCallWatcher::finished, this, [this, request](auto *call) {
            call->deleteLater();
            if (path != request)
                return;
            QDBusPendingReply<> reply = *call;
            if (reply.isError())
                return emit failed(reply.error().message());
            accepted = true;
            deliver();
        });
    });
}

void ControlProfile::close() {
    deadline.stop();
    pending = {};
    accepted = false;
    if (path.isEmpty())
        return;
    bus.unregisterObject(path);
    auto remove = QDBusMessage::createMethodCall(owner, "/org/bluez", manager, "UnregisterProfile");
    remove << QDBusObjectPath(path);
    bus.call(remove, QDBus::NoBlock);
    path.clear();
}

bool ControlProfile::fromBluez() const {
    return calledFromDBus() && message().service() == owner && message().path() == path;
}

void ControlProfile::NewConnection(const QDBusObjectPath &target, const QDBusUnixFileDescriptor &socket,
                                   const QVariantMap &) {
    if (!fromBluez() || target.path() != device || !deadline.isActive() || pending.isValid() || !socket.isValid())
        return sendErrorReply("org.bluez.Error.Rejected", "Unexpected control connection");
    pending.setFileDescriptor(socket.fileDescriptor());
    deliver();
}

void ControlProfile::deliver() {
    // NewConnection and the method reply can arrive in either order.
    if (accepted && pending.isValid()) {
        deadline.stop();
        emit opened(pending.takeFileDescriptor());
    }
}

void ControlProfile::RequestDisconnection(const QDBusObjectPath &target) {
    if (!fromBluez() || target.path() != device)
        return sendErrorReply("org.bluez.Error.Rejected", "Unexpected device");
    emit failed(tr("The control service closed the connection."));
}

void ControlProfile::Release() {
    if (!fromBluez())
        return sendErrorReply("org.bluez.Error.Rejected", "Unexpected sender");
    emit failed(tr("The control service closed the connection."));
}
