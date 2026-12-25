#pragma once

#include <QByteArray>
#include <QVariantMap>
#include <optional>

namespace Buds {
enum Command : quint16 {
    Battery = 0xc007,
    Features = 0xc00e,
    Gestures = 0xc018,
    Noise = 0xc01e,
    Dual = 0xc027,
    Devices = 0xc028,
    Codec = 0xc029,
    Lag = 0xc041,
    Firmware = 0xc042,
    Bands = 0xc044,
    Bass = 0xc04e,
    Spatial = 0xc04f,
    Preset = 0xc050,
    Ring = 0xf002,
    Fit = 0xf014,
    BatteryEvent = 0xe001,
    NoiseEvent = 0xe003,
    FitEvent = 0xe00d
};

struct Packet {
    quint16 command;
    QByteArray data;
    quint8 sequence = 0;
};

struct Change {
    Packet write;
    Command read;
    QVariantMap expected;
};

QByteArray encode(const Packet &packet);
class Decoder {
  public:
    QList<Packet> feed(const QByteArray &chunk);

  private:
    QByteArray buffer;
};

Packet query(Command command);
QVariantMap parse(quint16 command, const QByteArray &data);
std::optional<Change> change(const QVariantMap &state, const QString &key, int value);
QVariantList actions();
} // namespace Buds
