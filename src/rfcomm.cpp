#include "rfcomm.h"

#include <sys/socket.h>
#include <unistd.h>
#include <bluetooth/bluetooth.h>
#include <bluetooth/rfcomm.h>

Rfcomm::Rfcomm(QObject *parent) : QObject(parent) {
    deadline.setSingleShot(true);
    connect(&deadline, &QTimer::timeout, this, [this] { fail(ETIMEDOUT); });
}

Rfcomm::~Rfcomm() {
    close();
}

void Rfcomm::open(const QString &address) {
    close();
    sockaddr_rc destination{};
    destination.rc_family = AF_BLUETOOTH;
    destination.rc_channel = 15; // Fallback for B172 when BlueZ profile lookup fails.
    if (str2ba(address.toLatin1().constData(), &destination.rc_bdaddr) != 0)
        return fail(EINVAL);
    fd = ::socket(AF_BLUETOOTH, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, BTPROTO_RFCOMM);
    if (fd < 0)
        return fail(errno);
    if (::connect(fd, reinterpret_cast<sockaddr *>(&destination), sizeof destination) == 0)
        return ready();
    if (errno != EINPROGRESS)
        return fail(errno);
    connecting = true;
    watch(QSocketNotifier::Write);
    deadline.start(6000);
}

void Rfcomm::adopt(int socket) {
    close();
    fd = socket;
    ready();
}

void Rfcomm::watch(QSocketNotifier::Type type) {
    if (type == QSocketNotifier::Read) {
        reader = new QSocketNotifier(fd, type, this);
        connect(reader, &QSocketNotifier::activated, this, &Rfcomm::read);
        return;
    }
    if (!writer) {
        writer = new QSocketNotifier(fd, type, this);
        connect(writer, &QSocketNotifier::activated, this, [this] {
            writer->setEnabled(false);
            if (connecting) {
                int error = 0;
                socklen_t size = sizeof error;
                if (getsockopt(fd, SOL_SOCKET, SO_ERROR, &error, &size) != 0)
                    return fail(errno);
                if (error)
                    return fail(error);
                ready();
            } else {
                flush();
            }
        });
    }
    writer->setEnabled(true);
}

void Rfcomm::ready() {
    deadline.stop();
    connecting = false;
    watch(QSocketNotifier::Read);
    emit connected();
}

void Rfcomm::fail(int code) {
    close();
    emit failed(QString::fromLocal8Bit(strerror(code)));
}

void Rfcomm::close() {
    deadline.stop();
    for (auto *notifier : {reader, writer}) {
        if (notifier) {
            notifier->setEnabled(false);
            notifier->disconnect(this);
            notifier->deleteLater();
        }
    }
    reader = writer = nullptr;
    connecting = false;
    outgoing.clear();
    if (fd >= 0)
        ::close(fd);
    fd = -1;
}

void Rfcomm::read() {
    char data[4096];
    const ssize_t count = ::recv(fd, data, sizeof data, MSG_DONTWAIT);
    if (count > 0)
        emit received(QByteArray(data, count));
    else if (count == 0 || (errno != EAGAIN && errno != EINTR))
        fail(count == 0 ? ECONNRESET : errno);
}

bool Rfcomm::send(const QByteArray &data) {
    if (fd < 0 || connecting)
        return false;
    outgoing += data;
    return flush();
}

bool Rfcomm::flush() {
    while (!outgoing.isEmpty()) {
        const ssize_t count = ::send(fd, outgoing.constData(), outgoing.size(), MSG_NOSIGNAL | MSG_DONTWAIT);
        if (count < 0 && errno == EINTR)
            continue;
        if (count < 0 && errno == EAGAIN) {
            watch(QSocketNotifier::Write);
            return true;
        }
        if (count <= 0) {
            fail(count == 0 ? EPIPE : errno);
            return false;
        }
        outgoing.remove(0, count);
    }
    return true;
}
