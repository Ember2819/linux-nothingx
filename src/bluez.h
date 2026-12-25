#pragma once

#include "controlprofile.h"

#include <QDBusConnection>
#include <QDBusObjectPath>
#include <QTimer>
#include <QVariantMap>

using Interfaces = QMap<QString, QVariantMap>;
using Objects = QMap<QDBusObjectPath, Interfaces>;

// Discovery is scoped to this D-Bus client. Pairing and connecting are
// explicit actions. Only a paired, connected B172 opens the control channel.
class Bluez : public QObject {
    Q_OBJECT
  public:
    explicit Bluez(QObject *parent = nullptr);
    ~Bluez() override;
    void start();
    void act();
    void rescan();
    static bool matches(const QVariantMap &device);

    QString connectionId() const { return owner + device; }
    void openControls() { controls.open(owner, device); }
    ControlProfile controls;
    bool servicesResolved = false;
    QString state = "checking";
    QString address, error;

  signals:
    void changed();

  private slots:
    void schedule();
    void properties(const QString &interface, const QVariantMap &values, const QStringList &invalid);

  private:
    void refresh();
    void update(const Objects &objects);
    void stopScan();
    void invoke(const QString &path, const QString &interface, const QString &method,
                const QVariantList &arguments = {});
    QDBusConnection bus = QDBusConnection::systemBus();
    QTimer debounce, scan;
    QString adapter, device, scanningOn, operation, owner;
    bool querying = false, again = false;
};
