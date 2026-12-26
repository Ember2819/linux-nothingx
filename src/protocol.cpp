#include "protocol.h"

#include <QtEndian>
#include <algorithm>
#include <cmath>

namespace Buds {
namespace {

quint16 checksum(QByteArrayView bytes) {
    quint16 crc = 0xffff;
    for (quint8 byte : bytes) {
        crc ^= byte;
        for (int i = 0; i < 8; ++i)
            crc = (crc >> 1) ^ ((crc & 1) ? 0xa001 : 0);
    }
    return crc;
}

QByteArray bytes(std::initializer_list<int> values) {
    QByteArray result;
    for (int value : values)
        result.append(char(value));
    return result;
}

// Gesture order is shared with the controls page. Context 9 applies during calls.
// The hold gesture is always written to both earbuds in one transaction.
struct Gesture {
    int side, context, kind;
    QList<int> options;
};

const QList<int> press = {2, 9, 8, 11, 17, 1};
const QList<Gesture> controls = [] {
    QList<Gesture> result;
    for (int side : {2, 3}) {
        result.append({side, 1, 2, {2, 8, 9, 11, 1}});
        result.append({side, 1, 3, {8, 9, 11, 1}});
        result.append({side, 1, 7, {10, 20, 21, 22, 11, 1}});
        result.append({side, 1, 9, {18, 19, 11, 1}});
    }
    result.append({4, 1, 10, {23, 1}});
    result.append({4, 1, 1, press});
    result.append({4, 1, 2, press});
    result.append({4, 1, 3, press});
    result.append({4, 1, 7, {10, 20, 21, 22, 11, 17, 1}});
    result.append({4, 9, 2, {3, 25, 1}});
    result.append({4, 9, 3, {26, 1}});
    return result;
}();

QString gestureKey(int i) {
    return "gesture" + QString::number(i);
}
const QStringList bands{"bassGain", "midGain", "highGain"};

QByteArray equalizer(const QVariantMap &state) {
    // The B172 sends peak, high shelf, low shelf, with enough headroom for
    // the strongest boost. Each record starts with its actual band number.
    constexpr float hz[] = {140, 980, 3500}, q[] = {0.8f, 0.66f, 1};
    const float gains[] = {state[bands[0]].toFloat(), state[bands[1]].toFloat(), state[bands[2]].toFloat()};
    QByteArray result(53, 0);
    result[0] = 3;
    qToLittleEndian(-std::max({0.f, gains[0], gains[1], gains[2]}), result.data() + 1);
    int pos = 5;
    for (int i : {1, 2, 0}) {
        result[pos] = char(i);
        qToLittleEndian(gains[i], result.data() + pos + 1);
        qToLittleEndian(hz[i], result.data() + pos + 5);
        qToLittleEndian(q[i], result.data() + pos + 9);
        pos += 13;
    }
    return result;
}

bool validNoise(int v) {
    return (v >= 1 && v <= 5) || v == 7;
}

} // namespace

QByteArray encode(const Packet &packet) {
    QByteArray wire = bytes({0x55, 0x60, 1, packet.command, packet.command >> 8, int(packet.data.size()),
                             int(packet.data.size() >> 8), packet.sequence});
    wire += packet.data;
    const int crc = checksum(wire);
    return wire + bytes({crc, crc >> 8});
}

QList<Packet> Decoder::feed(const QByteArray &chunk) {
    buffer += chunk;
    QList<Packet> packets;
    while (buffer.size() >= 8) {
        int sync = buffer.indexOf(char(0x55));
        if (sync < 0) {
            buffer.clear();
            break;
        }
        buffer.remove(0, sync);
        if (buffer.size() < 8)
            break;
        const auto *p = reinterpret_cast<const quint8 *>(buffer.constData());
        const int size = qFromLittleEndian<quint16>(p + 5);
        // Bit 5 of the first flag byte marks a trailing checksum. Replies use
        // 60 01. Pushed events use 20 00, or 00 01 without a checksum.
        const bool checked = (p[1] == 0x60 || p[1] == 0x20) && p[2] <= 1;
        if ((!checked && (p[1] != 0 || p[2] != 1)) || size > 4096) {
            buffer.remove(0, 1);
            continue;
        }
        const int length = 8 + size + (checked ? 2 : 0);
        if (buffer.size() < length)
            break;
        const QByteArray data = buffer.mid(8, size);
        if (checked) {
            // Replies normally cover only the payload. Some firmware also
            // includes the header.
            const quint16 crc = qFromLittleEndian<quint16>(p + 8 + size);
            if (crc != checksum(data) && crc != checksum(QByteArrayView(buffer).first(8 + size))) {
                buffer.remove(0, 1);
                continue;
            }
        }
        packets.append({qFromLittleEndian<quint16>(p + 3), data, p[7]});
        buffer.remove(0, length);
    }
    return packets;
}

Packet query(Command command) {
    if (command == Noise)
        return {command, bytes({3})};
    if (command == Devices)
        return {command, bytes({0})};
    return {command, {}};
}

QVariantList actions() {
    QVariantList result;
    for (const auto &control : controls)
        result.append(QVariant::fromValue(control.options));
    return result;
}

QVariantMap parse(quint16 command, const QByteArray &data) {
    QVariantMap out;
    if (data.isEmpty())
        return out;
    const auto *p = reinterpret_cast<const quint8 *>(data.constData());
    const int n = data.size(), first = p[0];
    // Read replies clear bit 15 of the query. Push updates keep it set.
    switch (command | 0x8000) {
    case Battery:
    case BatteryEvent: {
        if (n != 1 + first * 2)
            break;
        for (int i = 1; i < n; i += 2) {
            const int slot = p[i] == 5 ? 4 : p[i];
            if (slot < 2 || slot > 4)
                continue;
            const int level = p[i + 1] & 0x7f;
            const QString key = QString::number(slot);
            out["battery" + key] = level <= 100 ? level : -1;
            out["charging" + key] = level <= 100 && bool(p[i + 1] & 0x80);
        }
        break;
    }
    case Noise:
    case NoiseEvent:
        for (int i = 0; i + 1 < n; i += 3) {
            if (p[i] == 1 && validNoise(p[i + 1]))
                out["noise"] = p[i + 1];
            if (p[i] == 2 && p[i + 1] >= 1 && p[i + 1] <= 4)
                out["strength"] = p[i + 1];
        }
        if (out.contains("noise") && out["noise"].toInt() <= 4)
            out["strength"] = out["noise"];
        break;
    case Firmware:
        if (n <= 64)
            out["firmware"] = QString::fromLatin1(data).remove(QChar(0)).trimmed();
        break;
    case Bass:
        if (n >= 2 && first <= 1 && p[1] <= 10) {
            out["bass"] = first;
            out["level"] = p[1];
        }
        break;
    case Features:
        if (n == 1 + first * 2)
            for (int i = 1; i < n; i += 2)
                if (p[i] == 1 && p[i + 1] <= 1)
                    out["wear"] = p[i + 1];
        break;
    case Devices: {
        if (n < 3 || first != 1 || p[1] != 0)
            break;
        // The buds include each host address in little-endian order. Only
        // show the names and connection state and never store the addresses.
        QVariantList devices;
        int pos = 3;
        for (int i = 0; i < p[2]; ++i) {
            if (pos + 8 > n)
                return {};
            const int length = p[pos + 7];
            if (pos + 8 + length > n)
                return {};
            const QString name =
                QString::fromUtf8(data.constData() + pos + 8, length).remove(QChar(0)).simplified();
            if (!name.isEmpty())
                devices.append(QVariantMap{{"name", name}, {"linked", bool(p[pos] & 0x10)}});
            pos += 8 + length;
        }
        out["devices"] = devices;
        break;
    }
    case Dual:
    case Spatial:
        if (first <= 1)
            out[(command | 0x8000) == Dual ? "dual" : "spatial"] = first;
        break;
    case Lag:
        if (first == 1 || first == 2)
            out["lag"] = int(first == 1);
        break;
    case Codec:
        if (first == 0 || first == 2)
            out["ldac"] = first / 2;
        break;
    case Preset:
        if (first <= 6)
            out["preset"] = first;
        break;
    case Bands:
        if (n >= 44 && first == 3) {
            for (int i = 5; i < 44; i += 13) {
                const float db = qFromLittleEndian<float>(p + i + 1);
                if (p[i] > 2 || !std::isfinite(db) || std::abs(db) > 6 || std::round(db) != db)
                    return {};
                out[bands[p[i]]] = int(db);
            }
            if (out.size() != 3)
                return {};
        }
        break;
    case Gestures:
        if (n != 1 + first * 4)
            break;
        for (int i = 1; i < n; i += 4) {
            for (int j = 0; j < controls.size(); ++j) {
                const auto &g = controls[j];
                if (g.side == p[i] && g.context == p[i + 1] && g.kind == p[i + 2])
                    out[gestureKey(j)] = p[i + 3];
            }
        }
        break;
    case FitEvent:
        if (n == 2 && first <= 2 && p[1] <= 2) {
            out["fitLeft"] = first;
            out["fitRight"] = p[1];
        }
        break;
    }
    return out;
}

std::optional<Change> change(const QVariantMap &state, const QString &key, int v) {
    if (!state.contains(key))
        return {};
    QVariantMap expected{{key, v}};
    if (key == "noise" && validNoise(v))
        return Change{{0xf00f, bytes({1, v, 0})}, Noise, expected};
    if (key == "preset" && v >= 0 && v <= 6)
        return Change{{0xf01d, bytes({v, 0})}, Preset, expected};
    if (bands.contains(key) && state.value("preset").toInt() == 6 && v >= -6 && v <= 6) {
        for (const auto &band : bands)
            if (!state.contains(band))
                return {};
        auto next = state;
        next[key] = v;
        return Change{{0xf041, equalizer(next)}, Bands, expected};
    }
    if ((key == "bass" || key == "level") && state.contains("bass") && state.contains("level")) {
        const int enabled = key == "bass" ? v : state["bass"].toInt();
        const int level = key == "level" ? v : state["level"].toInt();
        if ((enabled == 1 || enabled == 0) && level >= 0 && level <= 10)
            return Change{{0xf051, bytes({enabled, level})}, Bass, expected};
    }
    if (v == 0 || v == 1) {
        if (key == "spatial")
            return Change{{0xf052, bytes({v, 0})}, Spatial, expected};
        if (key == "wear")
            return Change{{0xf004, bytes({1, 1, v})}, Features, expected};
        if (key == "lag")
            return Change{{0xf040, bytes({2 - v, 0})}, Lag, expected};
        if (key == "dual")
            return Change{{0xf01a, bytes({v})}, Dual, expected};
        if (key == "ldac")
            return Change{{0xf01c, bytes({2 * v})}, Codec, expected};
    }
    for (int i = 0; i < controls.size(); ++i) {
        const auto &g = controls[i];
        if (gestureKey(i) != key || !g.options.contains(v))
            continue;
        if (g.side != 4 && g.kind == 7) {
            expected = {{"gesture2", v}, {"gesture6", v}};
            return Change{{0xf003, bytes({2, 2, 1, 7, v, 3, 1, 7, v})}, Gestures, expected};
        }
        return Change{{0xf003, bytes({1, g.side, g.context, g.kind, v})}, Gestures, expected};
    }
    return {};
}
} // namespace Buds
