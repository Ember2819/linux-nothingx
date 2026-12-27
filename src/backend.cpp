#include "backend.h"
#include <algorithm>

using namespace Buds;

namespace {
QVariantMap sample() {
    QVariantMap result = {{"battery2", 95}, {"battery3", 90},
                          {"battery4", 75}, {"noise", 4},
                          {"strength", 4},  {"preset", 0},
                          {"wear", 1},      {"bass", 1},
                          {"level", 6},     {"spatial", 0},
                          {"dual", 1},      {"lag", 0},
                          {"ldac", 0},      {"firmware", "1.0.1.74"},
                          {"bassGain", 2},  {"midGain", 0},
                          {"highGain", 1}};
    result["devices"] = QVariantList{QVariantMap{{"name", "Omarchy"}, {"linked", true}},
                                     QVariantMap{{"name", "Nothing Phone (2)"}, {"linked", false}}};
    const QList<int> gestures{2, 8, 22, 19, 2, 9, 22, 18, 23, 2, 9, 8, 10, 25, 26};
    for (int i = 0; i < gestures.size(); ++i)
        result["gesture" + QString::number(i)] = gestures[i];
    return result;
}
} // namespace

Backend::Backend(QObject *parent) : QObject(parent) {
    for (auto *timer : {&timeout, &retry, &ringTimer, &fitTimer, &sampleFit})
        timer->setSingleShot(true);
    connect(&timeout, &QTimer::timeout, this, [this] { complete({}); });
    connect(&retry, &QTimer::timeout, this, &Backend::openControls);
    connect(&ringTimer, &QTimer::timeout, this, [this] { ring(0); });
    connect(&fitTimer, &QTimer::timeout, this, [this] {
        message = tr("No fit result. Check both earbuds and try again.");
        emit changed();
    });
    connect(&sampleFit, &QTimer::timeout, this, [this] { receive({FitEvent, QByteArray::fromHex("0001")}); });
    connect(&channel, &Rfcomm::connected, this, &Backend::queryAll);
    connect(&channel, &Rfcomm::failed, this, &Backend::linkFailed);
    connect(&channel, &Rfcomm::received, this, [this](const QByteArray &chunk) {
        const auto packets = decoder.feed(chunk);
        for (const auto &packet : packets)
            receive(packet);
    });
}

Backend::~Backend() {
    stopRing();
}

void Backend::start(bool demo) {
    if (demo) {
        startOnExit = true;
        togglePreview();
        return;
    }
    if (bluez)
        return;
    phase = "checking";
    bluez = new Bluez(this);
    connect(bluez, &Bluez::changed, this, &Backend::sync);
    connect(&bluez->controls, &ControlProfile::opened, &channel, &Rfcomm::adopt);
    connect(&bluez->controls, &ControlProfile::failed, this, &Backend::linkFailed);
    bluez->start();
    emit changed();
}

void Backend::attach(int fd) {
    reset();
    phase = "linking";
    channel.adopt(fd);
}

void Backend::reset() {
    stopRing();
    channel.close();
    if (bluez)
        bluez->controls.close();
    for (auto *timer : {&timeout, &retry, &fitTimer, &sampleFit})
        timer->stop();
    pending.reset();
    sent.reset();
    queue.clear();
    decoder = {};
    data.clear();
    history.clear();
    cursor = 0;
    message.clear();
}

void Backend::sync() {
    if (preview())
        return;
    // Service discovery can finish after the initial retry window. Resume
    // a waiting or failed attempt, but never tear down a working socket.
    const bool resolved = !servicesReady && bluez->servicesResolved;
    servicesReady = bluez->servicesResolved;
    const bool resume = resolved && (retry.isActive() || phase == "failed");
    if (bluetoothConnected() && connectedTo == bluez->connectionId() && !resume)
        return;
    reset();
    connectedTo.clear();
    phase = bluez->state;
    message = bluez->error;
    if (phase == "online") {
        connectedTo = bluez->connectionId();
        phase = "linking";
        retries = 0;
        // Device1.Connected often precedes service discovery. Some adapters
        // never set ServicesResolved, so bound the wait and still try.
        if (!servicesReady)
            retry.start(4000);
        else
            openControls();
    }
    emit changed();
}

void Backend::openControls() {
    if (!bluetoothConnected() || phase != "linking")
        return;
    // Use the middle attempt for the direct B172 fallback. The last attempt
    // resolves the service again in case BlueZ was still setting it up.
    if (retries == 1)
        channel.open(bluez->address);
    else
        bluez->openControls();
}

void Backend::linkFailed(const QString &reason) {
    const bool interrupted = ringing();
    reset();
    if (bluez && !connectedTo.isEmpty() && ++retries <= 2 && !interrupted) {
        phase = "linking";
        retry.start(retries * 1200);
    } else {
        phase = "failed";
        message =
            interrupted ? tr("Connection lost. Keep the buds out of your ears until the tone stops.") : reason;
    }
    emit changed();
}

void Backend::connectDevice() {
    if (!bluez || preview())
        return;
    if (phase == "failed")
        refresh();
    else
        bluez->act();
}

void Backend::refresh() {
    if (busy() || fitting() || ringing() || preview())
        return;
    if (phase == "ready" && !sent) {
        message.clear();
        queryAll();
    } else if (bluez && phase != "ready" && phase != "linking") {
        connectedTo.clear();
        bluez->rescan();
    }
}

void Backend::togglePreview() {
    if (preview()) {
        reset();
        phase = "unpaired";
        if (bluez)
            sync();
        else if (startOnExit)
            start();
    } else {
        if (phase == "ready" || phase == "linking" || phase == "pairing" || phase == "connecting" ||
            phase == "scanning" || phase == "checking")
            return;
        reset();
        connectedTo.clear();
        phase = "preview";
        data = sample();
    }
    emit changed();
}

void Backend::dismissError() {
    message.clear();
    emit changed();
}

quint8 Backend::nextId() {
    if (++sequence == 0)
        ++sequence;
    return sequence;
}

void Backend::queryAll() {
    for (auto command :
         {Battery, Noise, Preset, Bass, Spatial, Lag, Features, Dual, Codec, Gestures, Firmware, Bands, Devices})
        queue.append(query(command));
    sendNext();
}

void Backend::sendNext() {
    if (queue.isEmpty() || sent)
        return;
    sent = queue.takeFirst();
    sent->sequence = nextId();
    if (pending && sent->command == pending->change.write.command)
        pending->change.write.sequence = sent->sequence;
    timeout.start(sent->command == Battery ? 2600 : 1400);
    channel.send(encode(*sent));
}

void Backend::receive(const Packet &packet) {
    const auto result = parse(packet.command, packet.data);
    if (packet.command == BatteryEvent || packet.command == NoiseEvent || packet.command == FitEvent) {
        if (packet.command == FitEvent) {
            if (!fitting() || result.isEmpty())
                return;
            fitTimer.stop();
        }
        update(result);
        emit changed();
    } else if (packet.command == (Fit & 0x7fff)) {
        // The buds acknowledge with status 2 when they will not run the test.
        // No result follows, so report it now instead of waiting for the timer.
        if (fitting() && packet.sequence == fitSequence && packet.data == QByteArray(1, char(2))) {
            fitTimer.stop();
            message = tr("The buds refused to start the fit test. Reseat both earbuds and try again.");
            emit changed();
        }
    } else if (sent && packet.command == (sent->command & 0x7fff) && packet.sequence == sent->sequence) {
        complete(result);
    }
}

void Backend::update(const QVariantMap &result) {
    data.insert(result);
    if (result.contains("noise") && result["noise"].toInt() <= 4)
        data["strength"] = result["noise"];
}

void Backend::complete(const QVariantMap &result) {
    if (!sent)
        return;
    timeout.stop();
    const auto command = sent->command;
    sent.reset();
    if (command == Battery) {
        if (result.isEmpty())
            return linkFailed(tr("The buds did not answer the battery request."));
        retries = 0;
        phase = "ready";
        for (const auto &key : {"battery2", "battery3", "battery4", "charging2", "charging3", "charging4"})
            data.remove(key);
    }
    update(result);
    if (pending && command == pending->change.write.command) {
        // Even if an acknowledgement was lost, ask the buds what took effect.
        queue.prepend(query(pending->change.read));
    } else if (pending && command == pending->change.read && pending->change.write.sequence != 0) {
        const auto &expected = pending->change.expected;
        bool confirmed = true;
        for (auto it = expected.begin(); it != expected.end(); ++it)
            confirmed &= result.contains(it.key()) && result[it.key()].toInt() == it->toInt();
        finishChange(confirmed);
    }
    if (command == Devices && result.isEmpty())
        data.remove("devices");
    if (command == Preset && result.value("preset").toInt() == 6) {
        queue.removeIf([](const Packet &packet) { return packet.command == Bands; });
        queue.prepend(query(Bands));
    }
    if (command == Dual && !result.isEmpty() &&
        std::none_of(queue.cbegin(), queue.cend(), [](const Packet &p) { return p.command == Devices; }))
        queue.append(query(Devices));
    emit changed();
    sendNext();
}

void Backend::set(const QString &key, int value) {
    apply(key, value, 0);
}

void Backend::undo(bool redo) {
    const int index = redo ? cursor : cursor - 1;
    if (index < 0 || index >= history.size())
        return;
    const auto edit = history[index];
    apply(edit.key, redo ? edit.after : edit.before, redo ? 1 : -1);
}

void Backend::apply(const QString &key, int value, int direction) {
    if ((!preview() && phase != "ready") || busy() || fitting() || ringing())
        return;
    const auto change = Buds::change(data, key, value);
    if (!change || data[key].toInt() == value)
        return;
    message.clear();
    pending = Pending{*change, {key, data[key].toInt(), value}, direction};
    if (preview()) {
        update(change->expected);
        finishChange(true);
    } else {
        queue.prepend(change->write);
        sendNext();
    }
    emit changed();
}

void Backend::finishChange(bool confirmed) {
    if (!confirmed) {
        message = tr("The buds did not confirm that change. Refresh and try again.");
    } else if (pending->direction) {
        cursor += pending->direction;
    } else {
        history.resize(cursor);
        history.append(pending->edit);
        if (history.size() > 64)
            history.removeFirst();
        cursor = history.size();
    }
    pending.reset();
}

void Backend::stopRing() {
    ringTimer.stop();
    const int side = ringSide;
    ringSide = 0;
    if (side && !preview())
        channel.send(encode({Ring, QByteArray(1, char(side)) + char(0), nextId()}));
}

void Backend::ring(int side) {
    if (side == 0) {
        stopRing();
    } else {
        if ((!preview() && phase != "ready") || fitting() || busy() || ringing() || (side != 2 && side != 3))
            return;
        ringSide = side;
        ringTimer.start(10000);
        if (!preview())
            channel.send(encode({Ring, QByteArray(1, char(side)) + char(1), nextId()}));
    }
    emit changed();
}

void Backend::fitTest() {
    if ((!preview() && phase != "ready") || fitting() || busy() || ringing())
        return;
    message.clear();
    data.remove("fitLeft");
    data.remove("fitRight");
    fitTimer.start(18000);
    if (preview()) {
        sampleFit.start(1800);
    } else {
        fitSequence = nextId();
        channel.send(encode({Fit, QByteArray(1, char(1)), fitSequence}));
    }
    emit changed();
}
