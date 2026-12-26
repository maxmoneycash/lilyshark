//
//  MeshtasticProto.swift
//  MeshtasticKit
//
//  The Meshtastic client protobuf conversation, phone side.
//

import Foundation

/// The wire format a Lilyshark T-Deck already answers over BLE.
///
/// After connecting, the phone writes `ToRadio{want_config_id: nonce}` and then
/// reads `FromRadio` until `config_complete_id` echoes that nonce; what arrives
/// in between is everything the app will ever show about the device. Afterwards
/// the two ends simply trade packets.
///
/// Field numbers come from meshtastic/protobufs master (mesh.proto,
/// deviceonly.proto), and every byte here is pinned by vectors that the
/// firmware's `firmware/test/meshtastic_api` and the web client's `meshtasticProto.test`
/// pin as well. The three implementations cannot drift apart without one of the
/// three suites going red, which is the point of hand-rolling a third copy
/// rather than depending on a generated one.
///
/// Pure functions over `Data`: nothing here touches CoreBluetooth, so all of it
/// runs under `swift test` with no radio in the room.
public enum MeshtasticProto {
    /// The address every node listens on.
    public static let broadcast: UInt32 = 0xffff_ffff

    private static let portText: UInt64 = 1
    private static let portPosition: UInt64 = 3
    private static let portTelemetry: UInt64 = 67
    private static let portRouting: UInt64 = 5

    // MARK: - ToRadio (phone -> deck)

    /// `ToRadio{want_config_id}`, the message that starts the config dump.
    public static func encodeWantConfig(nonce: UInt32) -> Data {
        var writer = ProtoWriter()
        // Written even when the nonce is zero. Everywhere else a zero field is
        // omitted, but the deck echoes this one back to mark the dump finished,
        // and a phone that omitted it would wait forever for an echo of nothing.
        writer.tag(3, ProtoWriter.wireVarint)
        writer.varint(nonce)
        return Data(writer.bytes)
    }

    /// `ToRadio{disconnect}`, the parting word a client owes the radio.
    ///
    /// Without it the deck keeps queuing FromRadio for a phone that has gone,
    /// and its queue is eight deep: live traffic is then dropped until the
    /// radio notices the link is down on its own. The firmware acts on this in
    /// `parseApiToRadio`, field 4, and ignores a zero.
    public static func encodeDisconnect() -> Data {
        var writer = ProtoWriter()
        writer.tag(4, ProtoWriter.wireVarint)
        writer.varint(1)
        return Data(writer.bytes)
    }

    /// `ToRadio{packet}` carrying a text message for the mesh.
    ///
    /// Pass `broadcast` as `to` for a channel message, or a node number for a
    /// direct message. With `wantAck` set the deck answers with a Routing
    /// result naming `packetID`, which is how the app learns the message left.
    public static func encodeTextPacket(
        to: UInt32,
        channel: UInt32,
        packetID: UInt32,
        text: String,
        wantAck: Bool
    ) -> Data {
        var data = ProtoWriter()
        data.uint(1, UInt32(portText))
        data.bytesField(2, Array(text.utf8))

        var packet = ProtoWriter()
        packet.fixed32(2, to)
        packet.uint(3, channel)
        packet.message(4, data)
        packet.fixed32(6, packetID)
        packet.uint(10, wantAck ? 1 : 0)

        var toRadio = ProtoWriter()
        toRadio.message(1, packet)
        return Data(toRadio.bytes)
    }

    /// Tell the deck where the PHONE is.
    ///
    /// The deck's GPS is a patch antenna behind a plastic case and often
    /// never fixes indoors; a deck with no fix beacons no position and is
    /// unplaceable on every other operator's map. The phone in the same
    /// pocket almost always has a fix. Meshtastic's own app sends its
    /// position to the radio for this reason, and the Lilyshark firmware
    /// treats it as a FALLBACK -- its own GPS wins whenever it has one, so
    /// this can never move a deck that knows better where it is.
    ///
    /// Coordinates are Meshtastic's own unit: 1e-7 degrees, signed. A caller
    /// with no fix must not call this -- 0,0 is a real place in the Gulf of
    /// Guinea, and the firmware rejects it as "no fix" precisely because it
    /// is also what an uninitialised struct looks like.
    public static func encodePositionPacket(
        latitude: Double,
        longitude: Double,
        packetID: UInt32
    ) -> Data {
        var position = ProtoWriter()
        position.sfixed32Always(1, Int32((latitude * 1e7).rounded()))
        position.sfixed32Always(2, Int32((longitude * 1e7).rounded()))

        var data = ProtoWriter()
        data.uint(1, UInt32(portPosition))
        data.bytesField(2, position.bytes)

        var packet = ProtoWriter()
        packet.fixed32(2, broadcast)
        packet.message(4, data)
        packet.fixed32(6, packetID)

        var toRadio = ProtoWriter()
        toRadio.message(1, packet)
        return Data(toRadio.bytes)
    }

    // MARK: - FromRadio (deck -> phone)

    /// One node as the deck describes it, in the config dump or on arrival.
    public struct NodeInfo: Equatable, Sendable {
        public var num: UInt32
        public var id: String
        public var longName: String
        public var shortName: String
        public var snr: Float?
        public var latitude: Double?
        public var longitude: Double?
        public var lastHeard: UInt32?
        public var hopsAway: UInt32?
        public var viaMQTT: Bool?

        public init(
            num: UInt32,
            id: String,
            longName: String,
            shortName: String,
            snr: Float? = nil,
            latitude: Double? = nil,
            longitude: Double? = nil,
            lastHeard: UInt32? = nil,
            hopsAway: UInt32? = nil,
            viaMQTT: Bool? = nil
        ) {
            self.num = num
            self.id = id
            self.longName = longName
            self.shortName = shortName
            self.snr = snr
            self.latitude = latitude
            self.longitude = longitude
            self.lastHeard = lastHeard
            self.hopsAway = hopsAway
            self.viaMQTT = viaMQTT
        }

        /// What to call this node on screen. The deck fills `longName` from
        /// whatever the node advertised and falls back to a hex label, but a
        /// node heard before it announced a name has neither, and an entry
        /// labelled with an empty string is one the operator cannot tell from
        /// any other.
        public var displayName: String {
            if !longName.isEmpty { return longName }
            if !shortName.isEmpty { return shortName }
            return MeshtasticIdentity.defaultLabel(forNodeNum: num)
        }
    }

    /// A text heard on the mesh. `rxSNR` and `rxRSSI` are absent for a message
    /// the deck itself originated, since nothing received it over the air.
    public struct TextMessage: Equatable, Sendable {
        public var from: UInt32
        public var to: UInt32
        public var packetID: UInt32
        public var channel: UInt32
        public var text: String
        public var rxSNR: Float?
        public var rxRSSI: Int32?
        public var rxTime: UInt32?
        public var hopsAway: UInt32?
        public var viaMQTT: Bool?

        public init(
            from: UInt32,
            to: UInt32,
            packetID: UInt32,
            channel: UInt32,
            text: String,
            rxSNR: Float? = nil,
            rxRSSI: Int32? = nil,
            rxTime: UInt32? = nil,
            hopsAway: UInt32? = nil,
            viaMQTT: Bool? = nil
        ) {
            self.from = from
            self.to = to
            self.packetID = packetID
            self.channel = channel
            self.text = text
            self.rxSNR = rxSNR
            self.rxRSSI = rxRSSI
            self.rxTime = rxTime
            self.hopsAway = hopsAway
            self.viaMQTT = viaMQTT
        }
    }

    /// A position heard on the mesh, already converted out of Meshtastic's
    /// 1e-7-degree integers into degrees.
    /// What a deck says about its own health.
    ///
    /// Every field is optional and stays nil when the deck did not send it.
    /// A radio running from USB has no battery reading to give, and showing
    /// 0% for "did not say" would read as a flat battery -- the one reading
    /// an operator would act on.
    public struct DeviceMetrics: Equatable, Sendable {
        public var from: UInt32
        /// 0-100, or nil. Meshtastic sends values above 100 to mean plugged
        /// in rather than to mean a battery fuller than full.
        public var batteryPercent: UInt32?
        public var voltage: Float?
        public var uptimeSeconds: UInt32?

        /// True when the deck reported being on external power.
        public var isPluggedIn: Bool {
            guard let percent = batteryPercent else { return false }
            return percent > 100
        }

        /// The percentage there is to show, or nil when there is none.
        ///
        /// Above 100 is a flag, not a charge level, so it is not a percentage
        /// to put on screen -- read `isPluggedIn` for that. Handing 101
        /// straight to the UI would render "101%", which is the sort of number
        /// an operator stops trusting the whole screen over.
        public var reportedPercent: Int? {
            isPluggedIn ? nil : batteryPercent.map(Int.init)
        }

        public init(
            from: UInt32,
            batteryPercent: UInt32? = nil,
            voltage: Float? = nil,
            uptimeSeconds: UInt32? = nil
        ) {
            self.from = from
            self.batteryPercent = batteryPercent
            self.voltage = voltage
            self.uptimeSeconds = uptimeSeconds
        }
    }

    public struct Position: Equatable, Sendable {
        public var from: UInt32
        public var latitude: Double
        public var longitude: Double
        public var rxSNR: Float?
        public var rxRSSI: Int32?
        public var rxTime: UInt32?
        public var hopsAway: UInt32?
        public var viaMQTT: Bool?

        public init(from: UInt32, latitude: Double, longitude: Double, rxSNR: Float? = nil, rxRSSI: Int32? = nil, rxTime: UInt32? = nil, hopsAway: UInt32? = nil, viaMQTT: Bool? = nil) {
            self.from = from
            self.latitude = latitude
            self.longitude = longitude
            self.rxSNR = rxSNR
            self.rxRSSI = rxRSSI
            self.rxTime = rxTime
            self.hopsAway = hopsAway
            self.viaMQTT = viaMQTT
        }
    }

    /// A reported LoRa config, separate from the client's UI defaults. A preset
    /// does not reveal the actual center frequency; only an explicit override
    /// plus its offset can do that without the channel/region calculation.
    public struct LoRaConfig: Equatable, Sendable {
        public var usePreset = false
        public var modemPreset: UInt32 = 0
        public var bandwidthKHz: Double?
        public var spreadingFactor: UInt32?
        public var codingRate: UInt32?
        public var frequencyMHz: Double?
        public var txPower: Int32?
        public var region: UInt32?
        public var txEnabled = false
        public init() {}
    }

    /// Everything a phone acts on, and `other` for everything it does not.
    ///
    /// `other` is not a failure: the radio sends channel and config messages
    /// this client has no use for, and they still have to be read past to reach
    /// `configComplete`.
    public enum FromRadio: Equatable, Sendable {
        case myInfo(num: UInt32)
        case metadata(firmware: String)
        case nodeInfo(NodeInfo)
        case loraConfig(LoRaConfig)
        case configComplete(nonce: UInt32)
        case text(TextMessage)
        case position(Position)
        case routing(requestID: UInt32, error: UInt32)
        case deviceMetrics(DeviceMetrics)
        case other
    }

    /// Parse one `FromRadio` protobuf, or `nil` if the bytes are malformed.
    ///
    /// The distinction matters on this transport: an unreadable value means the
    /// link is confused and the connection should be torn down, whereas a
    /// well-formed message this client ignores is ordinary traffic.
    public static func parseFromRadio(_ data: Data) -> FromRadio? {
        guard let fields = readFields(Array(data)) else { return nil }
        for field in fields {
            switch field.number {
            case 2:
                if let bytes = field.bytes { return parsePacket(bytes) }
            case 3:
                guard let bytes = field.bytes else { break }
                for entry in readFields(bytes) ?? []
                where entry.number == 1 && entry.wireType == ProtoWriter.wireVarint {
                    return .myInfo(num: truncate(entry.value))
                }
                return .myInfo(num: 0)
            case 4:
                if let bytes = field.bytes { return parseNodeInfo(bytes) }
            case 5:
                guard let bytes = field.bytes, let configFields = readFields(bytes) else { return nil }
                for config in configFields where config.number == 6 && config.wireType == ProtoWriter.wireLength {
                    guard let lora = config.bytes else { return nil }
                    return parseLoRaConfig(lora)
                }
            case 7:
                return .configComplete(nonce: truncate(field.value))
            case 13:
                guard let bytes = field.bytes else { break }
                for entry in readFields(bytes) ?? [] where entry.number == 1 {
                    if let firmware = entry.bytes {
                        return .metadata(firmware: string(firmware))
                    }
                }
                return .metadata(firmware: "")
            default:
                break
            }
        }
        return .other
    }

    private static func parseLoRaConfig(_ bytes: [UInt8]) -> FromRadio? {
        guard let fields = readFields(bytes) else { return nil }
        var config = LoRaConfig()
        var override: Float?
        var offset: Float = 0
        for field in fields {
            switch (field.number, field.wireType) {
            case (1, ProtoWriter.wireVarint): config.usePreset = field.value != 0
            case (2, ProtoWriter.wireVarint): config.modemPreset = truncate(field.value)
            case (3, ProtoWriter.wireVarint):
                let special: [UInt64: Double] = [31: 31.25, 62: 62.5, 200: 203.125, 400: 406.25, 800: 812.5, 1600: 1625]
                if field.value > 0, field.value <= 2000 { config.bandwidthKHz = special[field.value] ?? Double(field.value) }
            case (4, ProtoWriter.wireVarint):
                if (5...12).contains(field.value) { config.spreadingFactor = truncate(field.value) }
            case (5, ProtoWriter.wireVarint):
                if (4...8).contains(field.value) { config.codingRate = truncate(field.value) }
            case (6, ProtoWriter.wireFixed32): offset = Float(bitPattern: truncate(field.value))
            case (7, ProtoWriter.wireVarint): config.region = UInt32(exactly: field.value)
            case (9, ProtoWriter.wireVarint): config.txEnabled = field.value != 0
            case (10, ProtoWriter.wireVarint): config.txPower = Int32(bitPattern: truncate(field.value))
            case (14, ProtoWriter.wireFixed32): override = Float(bitPattern: truncate(field.value))
            default: break
            }
        }
        if let override, override.isFinite, override > 0, offset.isFinite {
            let frequency = Double(override) + Double(offset)
            if frequency > 0 { config.frequencyMHz = frequency }
        }
        if config.usePreset {
            config.bandwidthKHz = nil
            config.spreadingFactor = nil
            config.codingRate = nil
        }
        return .loraConfig(config)
    }

    private static func parseNodeInfo(_ bytes: [UInt8]) -> FromRadio {
        var info = NodeInfo(num: 0, id: "", longName: "", shortName: "")
        for field in readFields(bytes) ?? [] {
            switch (field.number, field.wireType) {
            case (1, ProtoWriter.wireVarint):
                info.num = truncate(field.value)
            case (2, ProtoWriter.wireLength):
                for entry in readFields(field.bytes ?? []) ?? [] {
                    guard let text = entry.bytes else { continue }
                    switch entry.number {
                    case 1: info.id = string(text)
                    case 2: info.longName = string(text)
                    case 3: info.shortName = string(text)
                    default: break
                    }
                }
            case (3, ProtoWriter.wireLength):
                for entry in readFields(field.bytes ?? []) ?? [] {
                    guard entry.wireType == ProtoWriter.wireFixed32 else { continue }
                    if entry.number == 1 { info.latitude = degrees(entry.value) }
                    if entry.number == 2 { info.longitude = degrees(entry.value) }
                }
            case (4, ProtoWriter.wireFixed32):
                let snr = Float(bitPattern: truncate(field.value))
                info.snr = snr.isFinite ? snr : nil
            // meshtastic/mesh.proto NodeInfo: last_heard=5, via_mqtt=8,
            // optional hops_away=9. An omitted hop count is not a direct link.
            case (5, ProtoWriter.wireFixed32):
                info.lastHeard = field.value > 0 ? truncate(field.value) : nil
            case (8, ProtoWriter.wireVarint):
                info.viaMQTT = field.value != 0
            case (9, ProtoWriter.wireVarint):
                info.hopsAway = UInt32(exactly: field.value)
            default:
                break
            }
        }
        if let latitude = info.latitude, let longitude = info.longitude,
           (-90...90).contains(latitude), (-180...180).contains(longitude) {
            // Keep explicitly reported zero coordinates, including (0, 0).
        } else {
            info.latitude = nil
            info.longitude = nil
        }
        return .nodeInfo(info)
    }

    private static func parsePacket(_ bytes: [UInt8]) -> FromRadio {
        var from: UInt32 = 0
        var to: UInt32 = 0
        var packetID: UInt32 = 0
        var channel: UInt32 = 0
        var rxSNR: Float?
        var rxRSSI: Int32?
        var rxTime: UInt32?
        var hopStart: UInt32?
        var hopLimit: UInt32?
        var viaMQTT: Bool?
        var decoded: [UInt8]?
        for field in readFields(bytes) ?? [] {
            switch (field.number, field.wireType) {
            case (1, ProtoWriter.wireFixed32): from = truncate(field.value)
            case (2, ProtoWriter.wireFixed32): to = truncate(field.value)
            case (3, ProtoWriter.wireVarint): channel = truncate(field.value)
            case (4, ProtoWriter.wireLength): decoded = field.bytes
            case (6, ProtoWriter.wireFixed32): packetID = truncate(field.value)
            case (7, ProtoWriter.wireFixed32): rxTime = field.value > 0 ? truncate(field.value) : nil
            case (8, ProtoWriter.wireFixed32):
                let snr = Float(bitPattern: truncate(field.value))
                rxSNR = snr.isFinite ? snr : nil
            case (9, ProtoWriter.wireVarint): hopLimit = UInt32(exactly: field.value)
            case (12, ProtoWriter.wireVarint):
                // rx_rssi is a protobuf int32, so a negative one arrives as a
                // ten-byte varint sign-extended to 64 bits -- which is exactly
                // what the firmware's field_int32 writes. Reading the low 32
                // bits back as signed recovers it, and also handles the
                // truncated five-byte form other implementations emit.
                rxRSSI = Int32(truncatingIfNeeded: field.value)
            case (14, ProtoWriter.wireVarint): viaMQTT = field.value != 0
            case (15, ProtoWriter.wireVarint): hopStart = UInt32(exactly: field.value)
            default:
                break
            }
        }

        // Older senders omit hop_start or leave it at zero. Only infer a
        // traveled count when both wire fields support the subtraction.
        let hopsAway: UInt32?
        if let hopStart, let hopLimit, hopStart > 0, hopStart <= 7, hopLimit <= hopStart {
            hopsAway = hopStart - hopLimit
        } else {
            hopsAway = nil
        }
        guard let decoded else { return .other }
        var portnum: UInt64 = 0
        var payload: [UInt8] = []
        var requestID: UInt32 = 0
        for field in readFields(decoded) ?? [] {
            switch (field.number, field.wireType) {
            case (1, ProtoWriter.wireVarint): portnum = field.value
            case (2, ProtoWriter.wireLength): payload = field.bytes ?? []
            case (6, ProtoWriter.wireFixed32): requestID = truncate(field.value)
            default: break
            }
        }

        switch portnum {
        case portText:
            return .text(
                TextMessage(
                    from: from,
                    to: to,
                    packetID: packetID,
                    channel: channel,
                    text: string(payload),
                    rxSNR: rxSNR,
                    rxRSSI: rxRSSI,
                    rxTime: rxTime,
                    hopsAway: hopsAway,
                    viaMQTT: viaMQTT
                )
            )
        case portPosition:
            var latitude: Double?
            var longitude: Double?
            for field in readFields(payload) ?? []
            where field.wireType == ProtoWriter.wireFixed32 {
                if field.number == 1 { latitude = degrees(field.value) }
                if field.number == 2 { longitude = degrees(field.value) }
            }
            guard let latitude, let longitude,
                  (-90...90).contains(latitude), (-180...180).contains(longitude) else { return .other }
            return .position(Position(from: from, latitude: latitude, longitude: longitude, rxSNR: rxSNR, rxRSSI: rxRSSI, rxTime: rxTime, hopsAway: hopsAway, viaMQTT: viaMQTT))
        case portTelemetry:
            // Telemetry.device_metrics is field 2. Other variants exist
            // (environment, power) and are not read here; a Telemetry with
            // none of them parses to .other rather than to an empty reading,
            // because "said nothing about the battery" and "battery is zero"
            // must not look the same to the caller.
            var metrics: DeviceMetrics?
            for field in readFields(payload) ?? []
            where field.number == 2 && field.wireType == ProtoWriter.wireLength {
                guard let body = field.bytes else { continue }
                var parsed = DeviceMetrics(from: from)
                for metric in readFields(body) ?? [] {
                    switch (metric.number, metric.wireType) {
                    case (1, ProtoWriter.wireVarint):
                        parsed.batteryPercent = truncate(metric.value)
                    case (2, ProtoWriter.wireFixed32):
                        let voltage = Float(bitPattern: truncate(metric.value))
                        parsed.voltage = voltage.isFinite && voltage >= 0 ? voltage : nil
                    case (5, ProtoWriter.wireVarint):
                        parsed.uptimeSeconds = truncate(metric.value)
                    default:
                        break
                    }
                }
                metrics = parsed
            }
            if let metrics { return .deviceMetrics(metrics) }
            return .other
        case portRouting:
            guard let fields = readFields(payload) else { return .other }
            // A valid empty Routing message is the legacy NONE acknowledgement.
            // Malformed bytes are not an acknowledgement of any kind.
            var error: UInt32 = 0
            for field in fields
            where field.number == 3 && field.wireType == ProtoWriter.wireVarint {
                error = truncate(field.value)
            }
            return .routing(requestID: requestID, error: error)
        default:
            return .other
        }
    }

    // MARK: - Conversions

    private static func truncate(_ value: UInt64) -> UInt32 {
        UInt32(truncatingIfNeeded: value)
    }

    /// Meshtastic carries coordinates as signed 1e-7 degrees in an sfixed32.
    private static func degrees(_ bits: UInt64) -> Double {
        Double(Int32(bitPattern: truncate(bits))) / 1e7
    }

    /// Names and message bodies are UTF-8. Anything that is not becomes
    /// replacement characters rather than a parse failure, because a neighbour
    /// with a mojibake name is still a neighbour worth showing.
    private static func string(_ bytes: [UInt8]) -> String {
        String(decoding: bytes, as: UTF8.self)
    }
}

// MARK: - Writer

/// The little of protobuf this client emits, written by hand.
///
/// Only the wire types Meshtastic uses for the two messages we send are here.
/// Following the reference implementations, a zero-valued field is omitted --
/// protobuf's default -- with `encodeWantConfig` the single documented
/// exception.
private struct ProtoWriter {
    static let wireVarint = 0
    static let wireFixed32 = 5
    static let wireLength = 2

    private(set) var bytes: [UInt8] = []

    mutating func varint(_ value: UInt32) {
        var remaining = value
        repeat {
            let part = UInt8(remaining & 0x7f)
            remaining >>= 7
            bytes.append(remaining != 0 ? part | 0x80 : part)
        } while remaining != 0
    }

    mutating func tag(_ field: UInt32, _ wireType: Int) {
        varint((field << 3) | UInt32(wireType))
    }

    mutating func uint(_ field: UInt32, _ value: UInt32) {
        guard value != 0 else { return }
        tag(field, Self.wireVarint)
        varint(value)
    }

    /// A SIGNED fixed32 that is written even when it is zero.
    ///
    /// Both exceptions matter here. Signed, because a longitude west of
    /// Greenwich is negative and reinterpreting it as unsigned puts the deck
    /// on the far side of the planet. Always, because protobuf's
    /// omit-the-default rule would silently drop a latitude of exactly 0 --
    /// the equator is a place, and a Position missing a field is not a fix at
    /// all to a reader that requires both.
    mutating func sfixed32Always(_ field: UInt32, _ value: Int32) {
        tag(field, ProtoWriter.wireFixed32)
        let bits = UInt32(bitPattern: value)
        bytes.append(UInt8(bits & 0xff))
        bytes.append(UInt8((bits >> 8) & 0xff))
        bytes.append(UInt8((bits >> 16) & 0xff))
        bytes.append(UInt8((bits >> 24) & 0xff))
    }

    mutating func fixed32(_ field: UInt32, _ value: UInt32) {
        guard value != 0 else { return }
        tag(field, Self.wireFixed32)
        bytes.append(UInt8(value & 0xff))
        bytes.append(UInt8((value >> 8) & 0xff))
        bytes.append(UInt8((value >> 16) & 0xff))
        bytes.append(UInt8((value >> 24) & 0xff))
    }

    mutating func bytesField(_ field: UInt32, _ value: [UInt8]) {
        guard !value.isEmpty else { return }
        tag(field, Self.wireLength)
        varint(UInt32(value.count))
        bytes.append(contentsOf: value)
    }

    mutating func message(_ field: UInt32, _ child: ProtoWriter) {
        bytesField(field, child.bytes)
    }
}

// MARK: - Reader

private struct ProtoField {
    let number: Int
    let wireType: Int
    /// Wire types 0 and 5 carry the value itself; wire type 2 carries the
    /// payload's byte count, with the payload in `bytes`.
    let value: UInt64
    let bytes: [UInt8]?
}

/// Walk one protobuf, tolerating unknown fields; `nil` on malformed bytes.
///
/// Tolerating the unknown is not laxity: the radio sends messages this client
/// has no model for, and it must read past them to reach the ones it needs. A
/// length that runs off the end of the buffer is a different matter and stops
/// the walk, which is what catches a truncated BLE read.
private func readFields(_ data: [UInt8]) -> [ProtoField]? {
    var out: [ProtoField] = []
    var at = 0

    func varint() -> UInt64? {
        var value: UInt64 = 0
        var shift: UInt64 = 0
        while shift < 64 {
            guard at < data.count else { return nil }
            let part = data[at]
            at += 1
            value |= UInt64(part & 0x7f) << shift
            if part & 0x80 == 0 { return value }
            shift += 7
        }
        return nil
    }

    while at < data.count {
        guard let key = varint() else { return nil }
        // Protobuf field numbers stop at 2^29-1. A key claiming more than that
        // is not a field we could ever match, and must not be truncated into
        // one that we would.
        let rawNumber = key >> 3
        let number = rawNumber > 0x1fff_ffff ? -1 : Int(rawNumber)
        let wireType = Int(key & 7)
        switch wireType {
        case ProtoWriter.wireVarint:
            guard let value = varint() else { return nil }
            out.append(ProtoField(number: number, wireType: wireType, value: value, bytes: nil))
        case ProtoWriter.wireFixed32:
            guard at + 4 <= data.count else { return nil }
            let value = UInt64(data[at])
                | UInt64(data[at + 1]) << 8
                | UInt64(data[at + 2]) << 16
                | UInt64(data[at + 3]) << 24
            at += 4
            out.append(ProtoField(number: number, wireType: wireType, value: value, bytes: nil))
        case 1:
            // Nothing this client reads is a fixed64, but one has to be stepped
            // over rather than refused, or an unrelated new field would look
            // like corruption.
            guard at + 8 <= data.count else { return nil }
            at += 8
        case ProtoWriter.wireLength:
            guard let length = varint(), length <= UInt64(data.count - at) else { return nil }
            let end = at + Int(length)
            out.append(
                ProtoField(
                    number: number,
                    wireType: wireType,
                    value: length,
                    bytes: Array(data[at..<end])
                )
            )
            at = end
        default:
            return nil
        }
    }
    return out
}
