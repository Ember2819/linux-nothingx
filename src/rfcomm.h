#pragma once

#include <QSocketNotifier>
#include <QTimer>

class Rfcomm : public QObject {
    Q_OBJECT
  public:
    explicit Rfcomm(QObject *parent = nullptr);
    ~Rfcomm() override;
    void open(const QString &address);
    void adopt(int socket);
    bool send(const QByteArray &data);
    void close();

  signals:
    void connected();
    void received(const QByteArray &data);
    void failed(const QString &detail);

  private:
    void ready();
    void fail(int code);
    void read();
    bool flush();
    void watch(QSocketNotifier::Type type);
    int fd = -1;
    QSocketNotifier *reader = nullptr, *writer = nullptr;
    QTimer deadline;
    QByteArray outgoing;
    bool connecting = false;
};
