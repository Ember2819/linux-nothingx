#include "backend.h"

#include <QtTest>
#include <sys/socket.h>
#include <unistd.h>

using namespace Buds;
namespace {
QByteArray hex(const char *s) {
    return QByteArray::fromHex(s);
}

quint16 crc16(const QByteArray &data) {
    quint16 crc = 0xffff;
    for (quint8 byte : data) {
        crc ^= byte;
        for (int i = 0; i < 8; ++i)
            crc = (crc >> 1) ^ ((crc & 1) ? 0xa001 : 0);
    }
    return crc;
}

// A simulated RFCOMM peer. Exercise the real non-blocking I/O and state
// machine without touching a Bluetooth adapter or any paired device.
struct Peer {
    int socket = -1;
    Backend backend;

    Peer() {
        int pair[2];
        if (::socketpair(AF_UNIX, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0, pair) != 0)
            qFatal("socketpair failed");
        socket = pair[0];
        backend.attach(pair[1]);
    }
    ~Peer() { disconnect(); }
    void disconnect() {
        if (socket >= 0)
            ::close(socket);
        socket = -1;
    }
    Packet readRequest() const {
        char wire[256];
        int length = ::recv(socket, wire, sizeof wire, MSG_DONTWAIT);
        if (length <= 0)
            return {0, {}};
        const auto packets = Decoder().feed(QByteArray(wire, length));
        if (packets.size() != 1)
            return {0, {}};
        return packets.first();
    }
    void send(quint16 command, quint8 sequence, const QByteArray &data) {
        auto bytes = encode({command, data, sequence});
        bytes[1] = 0;
        bytes.chop(2);
        QCOMPARE(::write(socket, bytes.constData(), bytes.size()), bytes.size());
        QCoreApplication::processEvents();
    }
    void reply(Packet request, const QByteArray &data = {}) {
        send(request.command & 0x7fff, request.sequence, data);
    }
    void initialize() {
        const QMap<quint16, QByteArray> samples{{Battery, hex("030264035f04a8")},
                                                {Noise, hex("020400010500")},
                                                {Preset, hex("00")},
                                                {Bass, hex("0106")},
                                                {Spatial, hex("00")},
                                                {Lag, hex("02")},
                                                {Features, hex("0201010200")},
                                                {Dual, hex("01")},
                                                {Codec, hex("00")},
                                                {Gestures, hex("0102010202")},
                                                {Firmware, "1.0.1.74"},
                                                {Bands, {}},
                                                {Devices, hex("010000")}};
        QSet<quint16> seen;
        for (int i = 0; i < samples.size(); ++i) {
            auto request = readRequest();
            QVERIFY(samples.contains(request.command));
            seen.insert(request.command);
            reply(request, samples[request.command]);
        }
        QCOMPARE(seen.size(), samples.size());
        QCOMPARE(backend.stage(), QString("ready"));
    }
};
} // namespace

class ProtocolTests : public QObject {
    Q_OBJECT
  private slots:
    void capturedFrames() {
        // Reported B172 firmware 1.0.1.74 wire vectors, see NOTICE.
        QCOMPARE(encode({Battery, {}, 15}), hex("55600107c000000f2d1b"));
        QCOMPARE(encode({Noise, query(Noise).data, 16}), hex("5560011ec00100100390d9"));
        auto anc = change({{"noise", 1}}, "noise", 7);
        QVERIFY(anc);
        auto packet = anc->write;
        packet.sequence = 0xcb;
        QCOMPARE(encode(packet), hex("5560010ff00300cb010700c5af"));
        auto eq = change({{"preset", 0}}, "preset", 3);
        QVERIFY(eq);
        packet = eq->write;
        packet.sequence = 10;
        QCOMPARE(encode(packet), hex("5560011df002000a03008a5b"));
    }

    void handlesFragmentsGarbageEventsAndBadChecksums() {
        Decoder decoder;
        const auto frame = hex("556001074005000f02026403641cbc");
        auto bad = frame;
        bad[9] = 8;
        QVERIFY(decoder.feed(hex("554455001122334455") + bad + frame.left(7)).isEmpty());
        auto results = decoder.feed(frame.mid(7) + hex("55000103e0030000010700") + hex("5560010f7000001cffff"));
        QCOMPARE(results.size(), 3);
        QCOMPARE(results[0].sequence, 15);
        QCOMPARE(results[0].command, 0x4007);
        QCOMPARE(parse(results[0].command, results[0].data)["battery3"].toInt(), 100);
        QCOMPARE(parse(results[1].command, results[1].data)["noise"].toInt(), 7);
        QCOMPARE(results[2].command, 0x700f);
        QVERIFY(results[2].data.isEmpty());
        results = decoder.feed(hex("550001227ca40100") + QByteArray(420, 0));
        QCOMPARE(results.size(), 1);
        QCOMPARE(results.first().data.size(), 420);
    }

    void checkedEvents() {
        // B172 firmware 1.0.1.59 pushes events with flags 20 00 and a checksum.
        for (bool payloadOnly : {true, false}) {
            QByteArray event = hex("5520000de00200040001");
            const quint16 crc = crc16(payloadOnly ? event.mid(8) : event);
            event += char(crc & 0xff);
            event += char(crc >> 8);
            Decoder decoder;
            QVERIFY(decoder.feed(event.first(11)).isEmpty());
            const auto results = decoder.feed(event.mid(11) + hex("55000103e0030000010700"));
            QCOMPARE(results.size(), 2);
            QCOMPARE(results[0].command, FitEvent);
            QCOMPARE(results[0].data, hex("0001"));
            QCOMPARE(results[1].command, NoiseEvent);
            event[11] = char(event[11] ^ 1);
            QVERIFY(Decoder().feed(event).isEmpty());
        }
    }

    void customEqualizer() {
        QVariantMap state{{"preset", 6}, {"bassGain", 0}, {"midGain", 0}, {"highGain", 0}};
        auto changeEq = change(state, "highGain", 1);
        QVERIFY(changeEq);
        Packet packet = changeEq->write;
        packet.sequence = 16;
        QCOMPARE(encode(packet), hex("55600141f035001003000080bf010000000000007544c3f5283f020000803f00c05a45"
                                     "0000803f000000000000000c43cdcc4c3f000000000000000000fc0d"));
        QCOMPARE(parse(0x4044, packet.data)["highGain"].toInt(), 1);
        QVERIFY(!change(state, "bassGain", 7));
        state["preset"] = 2;
        QVERIFY(!change(state, "midGain", 1));
        packet.data.replace(6, 4, hex("0000c07f"));
        QVERIFY(parse(0x4044, packet.data).isEmpty());
    }

    void gestureWrites() {
        auto data = parse(0x4018, hex("05020107160301071604010a170409021902010302"));
        QCOMPARE(data["gesture8"].toInt(), 23);
        QCOMPARE(data["gesture13"].toInt(), 25);
        auto hold = change(data, "gesture6", 20);
        QVERIFY(hold);
        QCOMPARE(hold->write.data, hex("020201071403010714"));
        QCOMPARE(hold->expected.size(), 2);
        auto call = change(data, "gesture13", 1);
        QVERIFY(call);
        QCOMPARE(call->write.data, hex("0104090201"));
        QVERIFY(!change(data, "gesture8", 9));
        QVERIFY(!change(data, "gesture1", 2));
        QVERIFY(parse(0x4018, hex("0203010714")).isEmpty());
    }

    void pairedDevices() {
        QCOMPARE(query(Devices).data, hex("00"));
        auto data = parse(0x4028, hex("01000211020304050607025043010304050607080550686f6e65"));
        const auto devices = data["devices"].toList();
        QCOMPARE(devices.size(), 2);
        QCOMPARE(devices[0].toMap()["name"].toString(), "PC");
        QVERIFY(devices[0].toMap()["linked"].toBool());
        QCOMPARE(devices[1].toMap()["name"].toString(), "Phone");
        QVERIFY(!devices[1].toMap()["linked"].toBool());
        QVERIFY(parse(0x4028, hex("01000111020304050607ff")).isEmpty());
    }

    void rejectInvalidSettings() {
        QVERIFY(parse(0x4007, hex("020285")).isEmpty());
        QCOMPARE(parse(0x4007, hex("0104ff"))["battery4"].toInt(), -1);
        QVERIFY(parse(0x401e, hex("010600")).isEmpty());
        QVERIFY(parse(0x404e, hex("010b")).isEmpty());
        QVERIFY(!change({{"noise", 5}}, "noise", 6));
        QVERIFY(!change({}, "wear", 1));
        QVERIFY(!change({{"spatial", 1}}, "spatial", 2));
        QVERIFY(!change({{"preset", 2}}, "preset", 7));
        QVERIFY(!change({{"bass", 0}, {"level", 5}}, "level", 11));
    }

    void readbackAndNotifications() {
        Peer peer;
        peer.initialize();
        auto &b = peer.backend;
        QCOMPARE(b.values()["battery4"].toInt(), 40);
        QVERIFY(b.values()["charging4"].toBool());
        QCOMPARE(b.values()["noise"].toInt(), 5);
        QCOMPARE(b.values()["strength"].toInt(), 4);
        QCOMPARE(b.values()["wear"].toInt(), 1);
        QCOMPARE(b.values()["firmware"].toString(), "1.0.1.74");
        b.set("noise", 1);
        QVERIFY(b.busy());
        auto set = peer.readRequest();
        QCOMPARE(set.command, 0xf00f);
        QCOMPARE(set.data, hex("010100"));
        peer.reply(set);
        QVERIFY(b.busy());
        QCOMPARE(b.values()["noise"].toInt(), 5);
        auto get = peer.readRequest();
        QCOMPARE(get.command, Noise);
        peer.send(0x401e, get.sequence - 1, hex("010700"));
        QVERIFY(b.busy());
        peer.reply(get, hex("020400010100"));
        QVERIFY(!b.busy());
        QCOMPARE(b.values()["noise"].toInt(), 1);
        QVERIFY(b.error().isEmpty());
        peer.send(NoiseEvent, 0, hex("010700"));
        QCOMPARE(b.values()["noise"].toInt(), 7);
        peer.send(BatteryEvent, 0, hex("010250"));
        QCOMPARE(b.values()["battery2"].toInt(), 80);
        QCOMPARE(b.values()["battery3"].toInt(), 95);
        peer.disconnect();
        QTRY_COMPARE(b.stage(), QString("failed"));
        QVERIFY(b.values().isEmpty());
    }

    void rejectedWriteAndLostAck() {
        Peer peer;
        peer.initialize();
        auto &b = peer.backend;
        b.set("lag", 1);
        auto set = peer.readRequest();
        QCOMPARE(set.command, 0xf040);
        QCOMPARE(set.data, hex("0100"));
        QTRY_VERIFY_WITH_TIMEOUT(!b.busy(), 4000);
        QVERIFY(!b.error().isEmpty());
        QCOMPARE(b.values()["lag"].toInt(), 0);
        QCOMPARE(peer.readRequest().command, Lag);
        b.set("spatial", 1);
        peer.reply(peer.readRequest());
        peer.reply(peer.readRequest(), hex("00"));
        QVERIFY(!b.busy());
        QCOMPARE(b.values()["spatial"].toInt(), 0);
        QVERIFY(!b.error().isEmpty());
    }

    void toolsAndPreviewIsolation() {
        Peer peer;
        peer.initialize();
        auto &b = peer.backend;
        b.ring(4);
        QCOMPARE(peer.readRequest().command, 0);
        b.ring(2);
        QCOMPARE(peer.readRequest().data, hex("0201"));
        b.ring(0);
        QCOMPARE(peer.readRequest().data, hex("0200"));
        b.fitTest();
        QCOMPARE(peer.readRequest().command, Fit);
        peer.send(FitEvent, 0, hex("0001"));
        QVERIFY(!b.fitting());
        QCOMPARE(b.values()["fitRight"].toInt(), 1);
        b.fitTest();
        auto fit = peer.readRequest();
        peer.send(0x7014, fit.sequence - 1, hex("02"));
        QVERIFY(b.fitting());
        peer.send(0x7014, fit.sequence, {});
        QVERIFY(b.fitting());
        peer.send(0x7014, fit.sequence, hex("02"));
        QVERIFY(!b.fitting());
        QVERIFY(!b.error().isEmpty());
        QVERIFY(!b.values().contains("fitRight"));
        b.fitTest();
        QVERIFY(b.fitting());
        QVERIFY(b.error().isEmpty());
        QCOMPARE(peer.readRequest().command, Fit);
        peer.send(FitEvent, 0, hex("0000"));
        QCOMPARE(b.values()["fitRight"].toInt(), 0);
        b.togglePreview();
        QVERIFY(!b.preview());
        Backend preview;
        preview.togglePreview();
        preview.set("gesture6", 20);
        QCOMPARE(preview.values()["gesture2"].toInt(), 20);
        preview.undo();
        QCOMPARE(preview.values()["gesture2"].toInt(), 22);
        preview.undo(true);
        QCOMPARE(preview.values()["gesture6"].toInt(), 20);
        preview.togglePreview();
        QVERIFY(preview.values().isEmpty());
        preview.togglePreview();
        QCOMPARE(preview.values()["gesture2"].toInt(), 22);
    }

    void bluetoothNames() {
        QVERIFY(Bluez::matches({{"Name", "CMF Buds Pro 2"}, {"Alias", "My buds"}}));
        QVERIFY(Bluez::matches({{"Alias", "CMF Buds Pro 2 (2)"}}));
        QVERIFY(!Bluez::matches({{"Name", "CMF Buds Pro"}}));
        QVERIFY(!Bluez::matches({{"Name", "CMF Buds 2 Plus"}}));
        QVERIFY(!Bluez::matches({{"Name", "Other Buds Pro 2"}}));
    }
};

QTEST_GUILESS_MAIN(ProtocolTests)
#include "protocol_tests.moc"
