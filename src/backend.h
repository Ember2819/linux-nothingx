#pragma once

#include "bluez.h"
#include "protocol.h"
#include "rfcomm.h"

class Backend : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString stage READ stage NOTIFY changed)
    Q_PROPERTY(QString address READ address NOTIFY changed)
    Q_PROPERTY(QString error READ error NOTIFY changed)
    Q_PROPERTY(QVariantMap values READ values NOTIFY changed)
    Q_PROPERTY(QVariantList actions READ actions CONSTANT)
    Q_PROPERTY(bool preview READ preview NOTIFY changed)
    Q_PROPERTY(bool bluetoothConnected READ bluetoothConnected NOTIFY changed)
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(bool fitting READ fitting NOTIFY changed)
    Q_PROPERTY(int ringing READ ringing NOTIFY changed)

  public:
    explicit Backend(QObject *parent = nullptr);
    ~Backend() override;
    void start(bool demo = false);
    void attach(int fd);

    QString stage() const { return phase; }
    QString address() const { return bluez && !preview() ? bluez->address : QString(); }
    QString error() const { return message; }
    QVariantMap values() const { return data; }
    QVariantList actions() const { return Buds::actions(); }
    bool preview() const { return phase == "preview"; }
    bool bluetoothConnected() const { return !preview() && bluez && bluez->state == "online"; }
    bool busy() const { return pending.has_value(); }
    bool fitting() const { return fitTimer.isActive(); }
    int ringing() const { return ringSide; }

    Q_INVOKABLE void connectDevice();
    Q_INVOKABLE void refresh();
    Q_INVOKABLE void togglePreview();
    Q_INVOKABLE void dismissError();
    Q_INVOKABLE void set(const QString &key, int value);
    Q_INVOKABLE void undo(bool redo = false);
    Q_INVOKABLE void ring(int side);
    Q_INVOKABLE void fitTest();

  signals:
    void changed();

  private:
    void sync();
    void openControls();
    void reset();
    void linkFailed(const QString &reason);
    void queryAll();
    void sendNext();
    void receive(const Buds::Packet &packet);
    void complete(const QVariantMap &result);
    void update(const QVariantMap &result);
    void apply(const QString &key, int value, int direction);
    void finishChange(bool confirmed);
    void stopRing();
    quint8 nextId();

    struct Edit {
        QString key;
        int before, after;
    };
    struct Pending {
        Buds::Change change;
        Edit edit;
        int direction;
    };
    bool startOnExit = false;
    bool servicesReady = false;
    Bluez *bluez = nullptr;
    Rfcomm channel;
    Buds::Decoder decoder;
    QString phase = "unpaired", message, connectedTo;
    QVariantMap data;
    QList<Buds::Packet> queue;
    std::optional<Buds::Packet> sent;
    std::optional<Pending> pending;
    QList<Edit> history;
    int cursor = 0, retries = 0, ringSide = 0;
    quint8 sequence = 0, fitSequence = 0;
    QTimer timeout, retry, ringTimer, fitTimer, sampleFit;
};
