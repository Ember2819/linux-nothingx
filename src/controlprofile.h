#pragma once

#include <QDBusConnection>
#include <QDBusContext>
#include <QDBusObjectPath>
#include <QDBusUnixFileDescriptor>
#include <QTimer>
#include <QVariantMap>

// BlueZ resolves the vendor service on the selected adapter and hands us its
// socket. Register only a client, for the lifetime of this control session.
class ControlProfile : public QObject, protected QDBusContext {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.bluez.Profile1")
  public:
    ControlProfile();
    ~ControlProfile() override;
    void open(const QString &owner, const QString &device);
    void close();

  signals:
    void opened(int socket);
    void failed(const QString &reason);

  public slots:
    void NewConnection(const QDBusObjectPath &device, const QDBusUnixFileDescriptor &socket,
                       const QVariantMap &properties);
    void RequestDisconnection(const QDBusObjectPath &device);
    void Release();

  private:
    void deliver();
    bool fromBluez() const;
    QDBusConnection bus = QDBusConnection::systemBus();
    QString owner, device, path;
    QDBusUnixFileDescriptor pending;
    QTimer deadline;
    quint64 attempt = 0;
    bool accepted = false;
};
