// The identity watch, against genuine signatures, staged attacks and a day of
// ordinary bad radio.
//
// Traffic here is simulated and says so. The signature vectors are not: they
// came out of Meshtastic's own signing code (see kUpstream below).

#include "lilyshark/core/identity_watch.h"
#include "lilyshark/crypto/aes128.h"
#include "lilyshark/crypto/curve25519.h"
#include "lilyshark/crypto/ed25519.h"
#include "lilyshark/protocols/meshtastic_decoder.h"
#include "lilyshark/protocols/meshtastic_payload.h"
#include "lilyshark/protocols/meshtastic_signature.h"
#include "lilyshark/core/builtin_profiles.h"

#undef NDEBUG
#include <cassert>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <pthread.h>
#include <string>
#include <vector>

using namespace lilyshark;
using crypto::Ed25519Check;

namespace {

using Bytes = std::vector<std::uint8_t>;

Bytes hex(const char *text)
{
    Bytes out;
    for (; text[0] != '\0'; text += 2) {
        out.push_back(static_cast<std::uint8_t>(std::stoi(std::string(text, 2), nullptr, 16)));
    }
    return out;
}

// ── Vectors from upstream ───────────────────────────────────────────────────
// Signed by XEdDSA::sign from github.com/meshtastic/Crypto over the layout in
// CryptoEngine::buildSigningBuffer from github.com/meshtastic/firmware, both as
// of December 2026. Nothing in this repository produced them.

const char *const kUpstreamPublicKey =
    "bb50ff9e82a574cfbf820e97f60fb9c143ec7415cf514f8cfd98eff59e059614";
const char *const kUpstreamSigningKey =
    "b23f9867726f40bbdf9730740c11cd1eb76874ef05b88a2fe5b5465a2f2c017b";

struct UpstreamVector {
    std::uint32_t from, id, to;
    MeshtasticEnvelope envelope;
    const char *payload;
    const char *message;
    const char *signature;
};

std::array<UpstreamVector, 2> upstreamVectors()
{
    std::array<UpstreamVector, 2> v{};
    v[0].from = 0x11223344U;
    v[0].id = 0xA1B2C3D4U;
    v[0].to = 0xffffffffU;
    v[0].envelope.portnum = 1U;
    v[0].envelope.has_bitfield = true;
    v[0].envelope.bitfield = 1U;
    v[0].payload = "Trail is clear to the ridge";
    v[0].message = "0144332211d4c3b2a1ffffffff0100000000000000000000000000000001000000"
                   "02547261696c20697320636c65617220746f20746865207269646765";
    v[0].signature = "939e17b64467467f75f0de05029e5c2c3d0f6142b65c993aca3b4a082d4373d5"
                     "109a896ecf4430a533f4ba2c29c25b554e70c5523243e80f5f199b367aaf3001";
    v[1].from = 0x11223344U;
    v[1].id = 0xA1B2C3D5U;
    v[1].to = 0x55667788U;
    v[1].envelope.portnum = 1U;
    v[1].envelope.want_response = true;
    v[1].envelope.has_request_id = true;
    v[1].envelope.request_id = 0x01020304U;
    v[1].envelope.reply_id = 0x0a0b0c0dU;
    v[1].envelope.emoji = 1U;
    v[1].envelope.has_bitfield = true;
    v[1].envelope.bitfield = 3U;
    v[1].payload = "on my way";
    v[1].message = "0144332211d5c3b2a18877665501000000040302010d0c0b0a0100000003000000"
                   "036f6e206d7920776179";
    v[1].signature = "320c1a24472cc8d04639507824d1361ad8347d865c44884f01e43703cd85f5c8"
                     "daa469f9de1609de83f06d9bd1d66f6e9d67d84cd412a35a7a7e8bd8e7f1dd0e";
    return v;
}

void testUpstreamSignaturesVerify()
{
    const Bytes x25519 = hex(kUpstreamPublicKey);
    std::uint8_t key[32];
    crypto::ed25519KeyFromX25519(key, x25519.data());
    assert(std::memcmp(key, hex(kUpstreamSigningKey).data(), 32) == 0);

    for (UpstreamVector &v : upstreamVectors()) {
        const Bytes signature = hex(v.signature);
        v.envelope.payload = reinterpret_cast<const std::uint8_t *>(v.payload);
        v.envelope.payload_length = std::strlen(v.payload);
        v.envelope.signature = signature.data();
        v.envelope.signature_length = signature.size();

        std::uint8_t message[300];
        const Bytes expected = hex(v.message);
        assert(meshtasticSignedBytes(v.envelope, v.from, v.id, v.to, message, sizeof(message)) ==
               expected.size());
        assert(std::memcmp(message, expected.data(), expected.size()) == 0);
        assert(crypto::ed25519Verify(signature.data(), expected.data(), expected.size(), key));

        auto check = [&](const MeshtasticEnvelope &e, std::uint32_t from, std::uint32_t id,
                         std::uint32_t to) {
            return checkMeshtasticSignature(e, from, id, to, key);
        };
        assert(check(v.envelope, v.from, v.id, v.to) == Ed25519Check::Valid);

        // Everything the signature covers is covered.
        assert(check(v.envelope, v.from + 1U, v.id, v.to) == Ed25519Check::Invalid);
        assert(check(v.envelope, v.from, v.id + 1U, v.to) == Ed25519Check::Invalid);
        assert(check(v.envelope, v.from, v.id, v.to - 1U) == Ed25519Check::Invalid);
        MeshtasticEnvelope e = v.envelope;
        e.portnum = 2U;
        assert(check(e, v.from, v.id, v.to) == Ed25519Check::Invalid);
        e = v.envelope;
        e.request_id ^= 1U;
        assert(check(e, v.from, v.id, v.to) == Ed25519Check::Invalid);
        e = v.envelope;
        e.reply_id ^= 1U;
        assert(check(e, v.from, v.id, v.to) == Ed25519Check::Invalid);
        e = v.envelope;
        e.emoji ^= 1U;
        assert(check(e, v.from, v.id, v.to) == Ed25519Check::Invalid);
        e = v.envelope;
        e.bitfield ^= 1U;
        assert(check(e, v.from, v.id, v.to) == Ed25519Check::Invalid);
        e = v.envelope;
        e.want_response = !e.want_response;
        assert(check(e, v.from, v.id, v.to) == Ed25519Check::Invalid);
        e = v.envelope;
        --e.payload_length;
        assert(check(e, v.from, v.id, v.to) == Ed25519Check::Invalid);
    }
}

void testRadioDamageIsNotForgery()
{
    const UpstreamVector v = upstreamVectors()[0];
    const Bytes message = hex(v.message);
    const Bytes key = hex(kUpstreamSigningKey);
    const Bytes good = hex(v.signature);
    auto check = [&](const Bytes &signature, const Bytes &text) {
        return crypto::ed25519CheckTrailer(signature.data(), text.data(), text.size(),
                                           key.data());
    };
    assert(check(good, message) == Ed25519Check::Valid);

    // All 16 single flips and all 120 double flips of the last two bytes.
    std::size_t repaired = 0;
    for (int i = 0; i < 16; ++i) {
        for (int j = i; j < 16; ++j) {
            Bytes hurt = good;
            hurt[62U + static_cast<std::size_t>(i / 8)] ^= static_cast<std::uint8_t>(1 << (i % 8));
            if (j != i) {
                hurt[62U + static_cast<std::size_t>(j / 8)] ^=
                    static_cast<std::uint8_t>(1 << (j % 8));
            }
            assert(check(hurt, message) == Ed25519Check::DamagedTrailer);
            ++repaired;
        }
    }
    assert(repaired == 136U);

    // The same damage does not excuse a different message, and flips anywhere
    // else in the signature are not the radio's blind spot.
    Bytes other = message;
    other.back() ^= 1U;
    Bytes hurt = good;
    hurt[63] ^= 0x80U;
    assert(check(hurt, other) == Ed25519Check::Invalid);
    for (std::size_t byte = 0; byte < 62U; byte += 5U) {
        hurt = good;
        hurt[byte] ^= 0x10U;
        assert(check(hurt, message) == Ed25519Check::Invalid);
    }
    // Three flips is past what it undoes, and it must not pretend otherwise.
    hurt = good;
    hurt[63] ^= 0x07U;
    assert(check(hurt, message) == Ed25519Check::Invalid);
}

// ── A small mesh ────────────────────────────────────────────────────────────

struct Random {
    std::uint64_t state = 0x9e3779b97f4a7c15ULL;
    std::uint32_t next()
    {
        state ^= state << 13U;
        state ^= state >> 7U;
        state ^= state << 17U;
        return static_cast<std::uint32_t>(state >> 32U);
    }
    double unit() { return next() / 4294967296.0; }
    std::uint32_t below(std::uint32_t limit) { return next() % limit; }
};

/// A node's keys. The private scalar is chosen so that its Edwards point has an
/// even x, which is the case XEdDSA normalises to.
struct Identity {
    std::uint32_t number = 0;
    std::uint8_t expanded[64]{};
    std::uint8_t signing_key[32]{};
    std::uint8_t public_key[32]{};
    std::int32_t carrier_ppb = 0;
};

Identity makeIdentity(Random &random, bool derived_number)
{
    Identity id;
    for (;;) {
        std::uint8_t seed[32];
        for (std::uint8_t &byte : seed) byte = static_cast<std::uint8_t>(random.next());
        crypto::ed25519CreateKeypair(id.signing_key, id.expanded, seed);
        if ((id.signing_key[31] & 0x80U) == 0U) break;
    }
    crypto::x25519Base(id.public_key, id.expanded);
    std::uint8_t check[32];
    crypto::ed25519KeyFromX25519(check, id.public_key);
    assert(std::memcmp(check, id.signing_key, 32) == 0);
    id.number = derived_number ? meshtasticNodeNumForKey(id.public_key) : (random.next() | 0x101U);
    id.carrier_ppb = static_cast<std::int32_t>(random.below(10000U)) - 5000;
    return id;
}

void varint(Bytes &out, std::uint32_t value)
{
    while (value >= 0x80U) {
        out.push_back(static_cast<std::uint8_t>(value | 0x80U));
        value >>= 7U;
    }
    out.push_back(static_cast<std::uint8_t>(value));
}

void field(Bytes &out, std::uint8_t number, const Bytes &value)
{
    out.push_back(static_cast<std::uint8_t>((number << 3U) | 2U));
    varint(out, static_cast<std::uint32_t>(value.size()));
    out.insert(out.end(), value.begin(), value.end());
}

Bytes text(const char *value) { return Bytes(value, value + std::strlen(value)); }

Bytes user(const char *name, const std::uint8_t *key, bool licensed = false)
{
    Bytes out;
    field(out, 2, text(name));
    field(out, 3, text(name));
    if (licensed) {
        out.push_back(0x30U);
        out.push_back(0x01U);
    }
    if (key != nullptr) field(out, 8, Bytes(key, key + 32));
    return out;
}

struct Send {
    std::uint32_t from = 0;
    std::uint32_t to = 0xffffffffU;
    std::uint32_t id = 0;
    std::uint16_t port = 1;
    Bytes payload{};
    const Identity *signer = nullptr;
    std::uint8_t nonce_salt = 0;
    std::uint8_t hop_limit = 3;
    std::uint8_t relay = 0; // 0: transmitted by the source itself
    std::int32_t carrier_ppb = 0;
    const std::uint8_t *psk = kMeshtasticDefaultPsk;
    std::uint8_t channel = 0x08;
};

RawFrame build(const Send &s)
{
    Bytes data;
    data.push_back(0x08U);
    varint(data, s.port);
    field(data, 2, s.payload);
    data.push_back(0x48U);
    data.push_back(0x01U);
    if (s.signer != nullptr) {
        MeshtasticEnvelope e{};
        e.portnum = s.port;
        e.payload = s.payload.data();
        e.payload_length = s.payload.size();
        e.has_bitfield = true;
        e.bitfield = 1U;
        std::uint8_t message[300];
        const std::size_t n = meshtasticSignedBytes(e, s.from, s.id, s.to, message,
                                                    sizeof(message));
        // The signature is randomised, so vary the nonce prefix per signing.
        std::uint8_t expanded[64];
        std::memcpy(expanded, s.signer->expanded, 64);
        expanded[40] ^= s.nonce_salt;
        Bytes signature(64);
        crypto::ed25519Sign(signature.data(), message, n, s.signer->signing_key, expanded);
        field(data, 10, signature);
    }
    std::uint8_t nonce[16]{};
    for (unsigned i = 0; i < 4U; ++i) {
        nonce[i] = static_cast<std::uint8_t>(s.id >> (8U * i));
        nonce[8U + i] = static_cast<std::uint8_t>(s.from >> (8U * i));
    }
    Bytes cipher(data.size());
    crypto::aesCtrXcrypt(s.psk, nonce, data.data(), data.size(), cipher.data());
    Bytes frame;
    for (const std::uint32_t word : {s.to, s.from, s.id}) {
        for (unsigned i = 0; i < 4U; ++i) frame.push_back(static_cast<std::uint8_t>(word >> (8U * i)));
    }
    frame.push_back(static_cast<std::uint8_t>((3U << 5U) | s.hop_limit));
    frame.push_back(s.channel);
    frame.push_back(0U);
    frame.push_back(s.relay != 0U ? s.relay : static_cast<std::uint8_t>(s.from));
    frame.insert(frame.end(), cipher.begin(), cipher.end());
    RawFrame raw{};
    assert(raw.assignPayload(frame.data(), frame.size()));
    raw.rf.present_fields = RfFieldFrequency | RfFieldFrequencyError | RfFieldTimestamp;
    raw.rf.center_frequency_hz = 906875000U;
    raw.rf.frequency_error_hz = static_cast<std::int32_t>(
        static_cast<std::int64_t>(s.carrier_ppb) * 906875000LL / 1000000000LL);
    raw.rf.direction = FrameDirection::Receive;
    raw.rf.origin = FrameOrigin::Radio;
    raw.rf.crc = CrcStatus::Valid;
    return raw;
}

struct Mesh {
    std::unique_ptr<IdentityWatch> watch = std::make_unique<IdentityWatch>();
    std::uint64_t now_us = 1000000ULL;
    std::uint32_t local = 0x4c534b01U;

    bool hear(RawFrame raw)
    {
        raw.rf.timestamp_us = now_us;
        FrameRecord record{};
        record.raw = raw;
        const MeshtasticDecoder decoder{};
        (void)decoder.decode(raw, builtinProfiles()[0], record.decoded);
        now_us += 200000ULL;
        return watch->observe(record, nullptr, local);
    }
    bool hear(const Send &s) { return hear(build(s)); }
    void wait(double minutes) { now_us += static_cast<std::uint64_t>(minutes * 60e6); }
    bool has(IdentityFinding finding, IdentityWeight weight) const
    {
        for (std::size_t i = 0; i < watch->alertCount(); ++i) {
            if (watch->alert(i)->finding == finding && watch->alert(i)->weight == weight) return true;
        }
        return false;
    }
    void print() const
    {
        for (std::size_t i = 0; i < watch->alertCount(); ++i) {
            const IdentityAlert *a = watch->alert(i);
            std::printf("    %s %08x %s x%u\n", a->weight == IdentityWeight::Alert ? "ALERT" : "check",
                        a->node, identityFindingTitle(a->finding), a->count);
        }
    }
};

Send announce(const Identity &id, std::uint32_t packet, bool sign, const char *name = "RDGE")
{
    Send s;
    s.from = id.number;
    s.id = packet;
    s.port = 4;
    s.payload = user(name, id.public_key);
    s.signer = sign ? &id : nullptr;
    return s;
}

Send say(const Identity &id, std::uint32_t packet, const char *words, bool sign)
{
    Send s;
    s.from = id.number;
    s.id = packet;
    s.payload = text(words);
    s.signer = sign ? &id : nullptr;
    return s;
}

// ── Attacks ─────────────────────────────────────────────────────────────────

void testForgedMessagesFromASigningNode()
{
    Random random;
    const Identity ridge = makeIdentity(random, true);
    const Identity attacker = makeIdentity(random, true);
    Mesh mesh;
    assert(!mesh.hear(announce(ridge, 1, true)));
    IdentityNodeView view{};
    assert(mesh.watch->findNode(ridge.number, view) && view.trust == IdentityTrust::Signed);
    assert(std::strcmp(view.label, "RDGE") == 0);

    Send forged = say(attacker, 100, "Evacuate to the north lot", true);
    forged.from = ridge.number;
    assert(mesh.hear(forged)); // listed once, as something to check
    assert(mesh.has(IdentityFinding::ForgedSignature, IdentityWeight::Check));
    assert(!identityFindingInterrupts(*mesh.watch->alert(0))); // could be the radio
    mesh.wait(1);
    forged.id = 101;
    assert(mesh.hear(forged)); // and the operator is told when it repeats
    assert(mesh.has(IdentityFinding::ForgedSignature, IdentityWeight::Alert));
    assert(identityFindingInterrupts(*mesh.watch->alert(0)));
    mesh.wait(1);
    forged.id = 102;
    assert(!mesh.hear(forged)); // and then only counted
    assert(mesh.watch->alert(0)->count == 3U);
    // The real node is unaffected.
    assert(!mesh.hear(say(ridge, 103, "All fine here", true)));
}

void testKeySwapDoesNotRedirectPrivateMessages()
{
    Random random;
    for (const bool derived : {false, true}) {
        const Identity ridge = makeIdentity(random, derived);
        const Identity attacker = makeIdentity(random, derived);
        Mesh mesh;
        mesh.hear(announce(ridge, 1, false));
        // CVE-2025-55293: withdraw the key, then announce another.
        Send wipe = announce(ridge, 2, false);
        wipe.payload = user("RDGE", nullptr);
        assert(mesh.hear(wipe));
        assert(mesh.has(IdentityFinding::KeyRemoved, IdentityWeight::Check));
        Send swap = announce(attacker, 3, false);
        swap.from = ridge.number;
        assert(mesh.hear(swap));
        assert(derived ? mesh.has(IdentityFinding::KeyMismatch, IdentityWeight::Alert)
                       : mesh.has(IdentityFinding::KeyChanged, IdentityWeight::Check));
        assert(std::memcmp(mesh.watch->keyFor(ridge.number), ridge.public_key, 32) == 0);

        // Only the operator can move it.
        assert(mesh.watch->acceptNewKey(ridge.number));
        assert(std::memcmp(mesh.watch->keyFor(ridge.number), attacker.public_key, 32) == 0);
        assert(mesh.watch->alertCount() == 0U);
        assert(!mesh.watch->acceptNewKey(ridge.number));
    }
}

void testHamModeDowngrade()
{
    Random random;
    const Identity ridge = makeIdentity(random, false);
    Mesh mesh;
    mesh.hear(announce(ridge, 1, false));
    Send forged = announce(ridge, 2, false);
    forged.payload = user("RDGE", nullptr, true); // CVE-2025-55292
    assert(mesh.hear(forged));
    assert(mesh.has(IdentityFinding::LicenceClaimed, IdentityWeight::Check));
    assert(mesh.watch->keyFor(ridge.number) != nullptr);
}

void testSomebodyUsesOurNumber()
{
    Random random;
    Identity us = makeIdentity(random, true);
    Mesh mesh;
    us.number = mesh.local;
    // What we send comes back from relays, and that is not somebody else.
    RawFrame sent = build(say(us, 7, "hello", false));
    sent.rf.direction = FrameDirection::Transmit;
    assert(!mesh.hear(sent));
    mesh.wait(5);
    Send echo = say(us, 7, "hello", false);
    echo.relay = 0x42;
    echo.hop_limit = 2;
    assert(!mesh.hear(echo));
    assert(mesh.hear(say(us, 8, "ignore my last", false)));
    assert(mesh.has(IdentityFinding::OwnNumberInUse, IdentityWeight::Alert));
}

void testARelayThatRewritesMessages()
{
    Random random;
    const Identity ridge = makeIdentity(random, false);
    Mesh mesh;
    mesh.hear(say(ridge, 50, "Bridge is out, go north", false));
    Send altered = say(ridge, 50, "Bridge is out, go south", false);
    altered.relay = 0x42;
    altered.hop_limit = 2;
    assert(mesh.hear(altered));
    assert(mesh.has(IdentityFinding::MessageRewritten, IdentityWeight::Alert));

    // Re-addressing a broadcast to one person changes nothing in the
    // ciphertext, and is still a different message.
    Mesh second;
    second.hear(say(ridge, 51, "See you there", false));
    Send redirected = say(ridge, 51, "See you there", false);
    redirected.to = 0x12345678U;
    redirected.relay = 0x42;
    assert(second.hear(redirected));
    assert(second.has(IdentityFinding::MessageRewritten, IdentityWeight::Alert));
}

void testTwoRadiosTakingTurns()
{
    Random random;
    const Identity ridge = makeIdentity(random, false);
    Mesh mesh;
    std::uint32_t id = 1;
    for (int i = 0; i < 12; ++i) {
        Send real = say(ridge, id++, "real", false);
        real.carrier_ppb = 900 + static_cast<std::int32_t>(random.below(200U));
        mesh.hear(real);
        mesh.wait(1.5);
        Send fake = say(ridge, id++, "fake", false);
        fake.carrier_ppb = -3100 + static_cast<std::int32_t>(random.below(200U));
        mesh.hear(fake);
        mesh.wait(1.5);
    }
    assert(mesh.has(IdentityFinding::TwoTransmitters, IdentityWeight::Check));

    // A repaired radio moves once and stays. A warming one drifts.
    Mesh repaired;
    for (int i = 0; i < 40; ++i) {
        Send s = say(ridge, id++, "x", false);
        s.carrier_ppb = i < 20 ? 900 : -3100;
        repaired.hear(s);
        repaired.wait(2);
    }
    assert(repaired.watch->alertCount() == 0U);
    Mesh warming;
    for (int i = 0; i < 200; ++i) {
        Send s = say(ridge, id++, "x", false);
        s.carrier_ppb = -4000 + i * 40;
        warming.hear(s);
        warming.wait(2);
    }
    assert(warming.watch->alertCount() == 0U);
    // A favourite router repeats without spending a hop. Its own oscillator
    // must not be mistaken for the sender's.
    Mesh favourite;
    for (int i = 0; i < 40; ++i) {
        Send s = say(ridge, id++, "x", false);
        s.carrier_ppb = i % 2 == 0 ? 900 : -3100;
        if (i % 2 != 0) s.relay = static_cast<std::uint8_t>(ridge.number + 1U);
        favourite.hear(s);
        favourite.wait(1);
    }
    assert(favourite.watch->alertCount() == 0U);
}

void testAFloodCannotEvictProvenNodes()
{
    Random random;
    const Identity ridge = makeIdentity(random, true);
    Mesh mesh;
    mesh.hear(announce(ridge, 1, true));
    mesh.wait(30);
    for (int i = 0; i < 500; ++i) {
        const Identity ghost = makeIdentity(random, true);
        mesh.hear(announce(ghost, 1000U + static_cast<std::uint32_t>(i), false));
    }
    assert(mesh.has(IdentityFinding::NodeFlood, IdentityWeight::Check));
    assert(std::memcmp(mesh.watch->keyFor(ridge.number), ridge.public_key, 32) == 0);
    IdentityNodeView view{};
    assert(mesh.watch->findNode(ridge.number, view) && view.trust == IdentityTrust::Signed);
}

void testSignedRubbishCannotBuyUnlimitedTime()
{
    Random random;
    const Identity ridge = makeIdentity(random, true);
    const Identity attacker = makeIdentity(random, true);
    Mesh mesh;
    mesh.hear(announce(ridge, 1, true));
    const std::uint64_t start = mesh.now_us;
    for (std::uint32_t i = 0; i < 100U; ++i) {
        Send forged = say(attacker, 100U + i, "x", true);
        forged.from = ridge.number;
        mesh.hear(forged);
    }
    const double seconds = static_cast<double>(mesh.now_us - start) / 1e6;
    const IdentityWatchStats &stats = mesh.watch->stats();
    assert(stats.signatures_bad <= 4U + static_cast<std::uint32_t>(seconds / 2.0) + 1U);
    assert(stats.signatures_unchecked >= 80U);
    assert(mesh.has(IdentityFinding::ForgedSignature, IdentityWeight::Alert));
}

void testADamagedCopyIsForgivenWhenACleanOneArrives()
{
    Random random;
    const Identity ridge = makeIdentity(random, true);
    Mesh mesh;
    mesh.hear(announce(ridge, 1, true));
    const RawFrame clean = build(say(ridge, 2, "All fine here", true));
    RawFrame hurt = clean;
    hurt.bytes[hurt.captured_length - 1U] ^= 0x0bU; // three bits: past repair
    assert(mesh.hear(hurt));
    assert(mesh.has(IdentityFinding::ForgedSignature, IdentityWeight::Check));
    assert(!mesh.hear(clean));
    assert(mesh.watch->alertCount() == 0U);
}

void testADamagedCopyFollowedByAResignedRetryIsNotTampering()
{
    // Found by the honest-traffic test below: two bits lost from the text of
    // one copy, then a retry whose signature differs in every byte.
    Random random;
    const Identity ridge = makeIdentity(random, true);
    Mesh mesh;
    mesh.hear(announce(ridge, 1, true));
    Send s = say(ridge, 2, "All fine here", true);
    RawFrame hurt = build(s);
    hurt.bytes[16U + 6U] ^= 0x11U;
    mesh.hear(hurt);
    s.nonce_salt = 1;
    mesh.hear(s);
    assert(!mesh.has(IdentityFinding::MessageRewritten, IdentityWeight::Alert));
}

void testAKeyDamagedOnTheWayInIsRepaired()
{
    // Also from the soak: the bit flips do not care that they hit a key.
    Random random;
    for (const bool derived : {false, true}) {
        const Identity ridge = makeIdentity(random, derived);
        Mesh mesh;
        RawFrame hurt = build(announce(ridge, 1, false));
        hurt.bytes[hurt.captured_length - 12U] ^= 0x04U; // inside the key
        mesh.hear(hurt);
        const std::uint8_t *held = mesh.watch->keyFor(ridge.number);
        assert(held != nullptr && std::memcmp(held, ridge.public_key, 32) != 0);
        mesh.hear(announce(ridge, 2, false));
        mesh.hear(announce(ridge, 3, false));
        assert(std::memcmp(mesh.watch->keyFor(ridge.number), ridge.public_key, 32) == 0);
        // And once it is settled, a damaged one does not unsettle it.
        hurt = build(announce(ridge, 4, false));
        hurt.bytes[hurt.captured_length - 12U] ^= 0x04U;
        mesh.hear(hurt);
        mesh.hear(hurt);
        assert(std::memcmp(mesh.watch->keyFor(ridge.number), ridge.public_key, 32) == 0);
        assert(mesh.watch->alertCount() == 0U);
    }
}

void testPinsSurviveAReboot()
{
    Random random;
    const Identity signs = makeIdentity(random, true);
    const Identity quiet = makeIdentity(random, false);
    Mesh before;
    before.hear(announce(signs, 1, true));
    before.hear(announce(quiet, 2, false));
    before.hear(announce(quiet, 3, false)); // a key is saved once heard twice
    std::uint8_t saved[kIdentityPinRecordSize];
    assert(before.watch->encodePins(saved, sizeof(saved)));

    Mesh after;
    assert(after.watch->decodePins(saved, sizeof(saved)));
    IdentityNodeView view{};
    assert(after.watch->findNode(signs.number, view) && view.trust == IdentityTrust::Signed);
    const Identity attacker = makeIdentity(random, false);
    Send swap = announce(attacker, 3, false);
    swap.from = quiet.number;
    after.hear(swap);
    assert(after.has(IdentityFinding::KeyChanged, IdentityWeight::Check));

    for (const std::size_t at : {std::size_t{0}, std::size_t{4}, std::size_t{5}, std::size_t{20},
                                 kIdentityPinRecordSize - 1U}) {
        std::uint8_t broken[kIdentityPinRecordSize];
        std::memcpy(broken, saved, sizeof(broken));
        broken[at] ^= 0x01U;
        Mesh fresh;
        assert(!fresh.watch->decodePins(broken, sizeof(broken)));
    }
}

void testKeysFromTheInternetAreOnlyEverAFallback()
{
    Random random;
    const Identity far = makeIdentity(random, false);
    const Identity other = makeIdentity(random, false);
    Mesh mesh;
    RawFrame bridged = build(announce(far, 1, false));
    bridged.rf.origin = FrameOrigin::Net;
    assert(!mesh.hear(bridged));
    assert(mesh.watch->keyFor(far.number) != nullptr);
    // What this radio hears replaces it, without an accusation.
    Send heard = announce(other, 2, false);
    heard.from = far.number;
    assert(!mesh.hear(heard));
    assert(std::memcmp(mesh.watch->keyFor(far.number), other.public_key, 32) == 0);
    // And the bridge cannot replace that.
    bridged = build(announce(far, 3, false));
    bridged.rf.origin = FrameOrigin::Net;
    mesh.hear(bridged);
    assert(std::memcmp(mesh.watch->keyFor(far.number), other.public_key, 32) == 0);
}

void testCopiedKeys()
{
    Random random;
    const Identity one = makeIdentity(random, false);
    Identity two = one; // CVE-2025-52464: shipped with the same key
    two.number = one.number + 77U;
    Mesh mesh;
    mesh.hear(announce(one, 1, false));
    assert(mesh.hear(announce(two, 2, false)));
    assert(mesh.has(IdentityFinding::KeyShared, IdentityWeight::Check));
    // One node that moved to firmware 2.8 also appears under two numbers.
    Identity upgraded = one;
    upgraded.number = meshtasticNodeNumForKey(one.public_key);
    Mesh honest;
    honest.hear(announce(one, 1, false));
    honest.hear(announce(upgraded, 2, true));
    assert(honest.watch->alertCount() == 0U);
}

// ── A day of ordinary bad radio ─────────────────────────────────────────────

/// Damage the way a real mesh reports it: about 1% of packets reach somebody
/// with bits flipped in the last two bytes and a valid checksum, and about 4%
/// as many again are hurt somewhere else. The mix of flip counts is the one
/// published in MeshCore issue 4040 (392 packets from one mesh, one week). It
/// is applied here per copy, which is harsher.
void damage(RawFrame &raw, Random &random)
{
    const double roll = random.unit();
    if (roll < 0.01) {
        const double kind = random.unit();
        const int flips = kind < 0.337 ? 1 : kind < 0.838 ? 2 : kind < 0.867 ? 3
                          : kind < 0.976 ? 4 : 5 + static_cast<int>(random.below(4U));
        for (int i = 0; i < flips; ++i) {
            const std::uint32_t bit = random.below(16U);
            raw.bytes[raw.captured_length - 1U - bit / 8U] ^=
                static_cast<std::uint8_t>(1U << (bit % 8U));
        }
    } else if (roll < 0.0104) {
        for (int i = 0; i < 2; ++i) {
            const std::uint32_t byte = 16U + random.below(raw.captured_length - 16U);
            raw.bytes[byte] ^= static_cast<std::uint8_t>(1U << random.below(8U));
        }
    }
}

void testADayOfHonestTrafficAccusesNobody()
{
    std::size_t frames = 0;
    std::size_t repaired = 0;
    std::size_t checks = 0;
    std::size_t days = 0;
    // One day in the ordinary run. LILYSHARK_SOAK_DAYS=30 for a longer look.
    const char *requested = std::getenv("LILYSHARK_SOAK_DAYS");
    const std::uint64_t wanted = requested != nullptr ? std::strtoull(requested, nullptr, 10) : 1U;
    for (std::uint64_t seed = 1; seed <= wanted; ++seed, ++days) {
        Random random;
        random.state += seed * 7919U;
        std::vector<Identity> nodes;
        std::vector<double> temperature;
        for (int i = 0; i < 30; ++i) {
            nodes.push_back(makeIdentity(random, i % 2 == 0));
            temperature.push_back(random.unit() * 6.28);
        }
        const std::uint8_t private_psk[16] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16};
        Mesh mesh;
        std::uint32_t packet = 1000;
        const double minutes = 24 * 60;
        double clock = 0;
        while (clock < minutes) {
            const double gap = random.unit() * 1.2;
            clock += gap;
            mesh.wait(gap);
            const std::size_t who = random.below(30U);
            const Identity &id = nodes[who];
            const bool signs = who % 2 == 0; // the firmware 2.8 half
            Send s;
            const std::uint32_t kind = random.below(100U);
            if (kind < 15U) {
                s = announce(id, ++packet, signs);
            } else if (kind < 70U) {
                char words[40];
                std::snprintf(words, sizeof(words), "message %u from here", packet);
                s = say(id, ++packet, words, signs);
            } else if (kind < 80U) {
                // A private message, re-sealed with a new nonce at every retry.
                s = say(id, ++packet, "sealed", false);
                s.to = nodes[(who + 1U) % 30U].number;
                s.psk = private_psk;
                s.channel = 0;
            } else if (kind < 90U) {
                s = say(id, ++packet, "private channel", signs);
                s.psk = private_psk;
                s.channel = 0x5a;
            } else {
                s = say(id, ++packet, "", false);
                s.port = 70; // traceroute: every hop adds itself
            }
            const double drift = 800.0 * __builtin_sin(clock / minutes * 6.28 + temperature[who]);
            s.carrier_ppb = id.carrier_ppb + static_cast<std::int32_t>(drift) +
                            static_cast<std::int32_t>(random.below(240U)) - 120;
            const std::uint32_t copies = 1U + random.below(4U);
            for (std::uint32_t copy = 0; copy < copies; ++copy) {
                if (copy != 0U) {
                    // The sender tries again, or a relay repeats it.
                    const bool retry = random.below(4U) == 0U;
                    s.nonce_salt = static_cast<std::uint8_t>(s.nonce_salt + (retry ? 1U : 0U));
                    if (retry && s.channel == 0U) s.payload.push_back('.');
                    if (!retry) {
                        s.relay = static_cast<std::uint8_t>(nodes[random.below(30U)].number | 1U);
                        s.hop_limit = static_cast<std::uint8_t>(random.below(3U));
                        if (s.port == 70U) s.payload.push_back(static_cast<std::uint8_t>(copy));
                    }
                }
                RawFrame raw = build(s);
                damage(raw, random);
                mesh.hear(raw);
                ++frames;
            }
        }
        const IdentityWatchStats &stats = mesh.watch->stats();
        repaired += stats.signatures_damaged;
        checks += mesh.watch->alertCount();
        if (requested != nullptr && mesh.watch->alertCount() != 0U) {
            std::printf("  day %zu\n", days + 1U);
            mesh.print();
            std::fflush(stdout);
        }
        // Listed now and then, but never once a banner or a chime.
        for (std::size_t i = 0; i < mesh.watch->alertCount(); ++i) {
            assert(mesh.watch->alert(i)->weight == IdentityWeight::Check);
            assert(!identityFindingInterrupts(*mesh.watch->alert(i)));
        }
    }
    std::printf("honest traffic: %zu simulated days, %zu frames, 0 alerts, %zu checks, "
                "%zu damaged signatures recognised\n", days, frames, checks, repaired);
    assert(repaired > 0U);
    assert(checks <= days * 2U);
}

// ── Cost ────────────────────────────────────────────────────────────────────

template <typename Work> std::size_t stackUsedBy(Work work)
{
    // Paint a private stack, run on it, and see how far down it was written.
    constexpr std::size_t kSize = 256U * 1024U;
    static std::uint8_t *stack = nullptr;
    if (stack == nullptr) {
        assert(posix_memalign(reinterpret_cast<void **>(&stack), 4096U, kSize) == 0);
    }
    std::memset(stack, 0xa5, kSize);
    pthread_attr_t attributes;
    pthread_attr_init(&attributes);
    pthread_attr_setstack(&attributes, stack, kSize);
    pthread_t thread;
    auto enter = [](void *argument) -> void * {
        (*static_cast<Work *>(argument))();
        return nullptr;
    };
    assert(pthread_create(&thread, &attributes, enter, &work) == 0);
    pthread_join(thread, nullptr);
    pthread_attr_destroy(&attributes);
    std::size_t untouched = 0;
    while (untouched < kSize && stack[untouched] == 0xa5U) ++untouched;
    return kSize - untouched;
}

void reportCost()
{
    const UpstreamVector v = upstreamVectors()[0];
    const Bytes message = hex(v.message);
    const Bytes key = hex(kUpstreamSigningKey);
    const Bytes good = hex(v.signature);
    Bytes bad = good;
    bad[40] ^= 1U;
    auto time = [](auto work) {
        const auto start = std::chrono::steady_clock::now();
        for (int i = 0; i < 20; ++i) work();
        return std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count() / 20;
    };
    auto plain = [&] {
        assert(crypto::ed25519Verify(good.data(), message.data(), message.size(), key.data()));
    };
    auto accept = [&] {
        assert(crypto::ed25519CheckTrailer(good.data(), message.data(), message.size(),
                                           key.data()) == Ed25519Check::Valid);
    };
    auto reject = [&] {
        assert(crypto::ed25519CheckTrailer(bad.data(), message.data(), message.size(),
                                           key.data()) == Ed25519Check::Invalid);
    };
    const double base = time(plain);
    std::printf("signature check: good %.2fx, bad %.2fx the cost of a plain verify\n",
                time(accept) / base, time(reject) / base);

    Random random;
    const Identity ridge = makeIdentity(random, true);
    const Identity attacker = makeIdentity(random, true);
    Mesh mesh;
    mesh.hear(announce(ridge, 1, true));
    Send forged = say(attacker, 100, "x", true);
    forged.from = ridge.number;
    const RawFrame frame = build(forged);
    FrameRecord record{};
    record.raw = frame;
    record.raw.rf.timestamp_us = mesh.now_us;
    (void)MeshtasticDecoder{}.decode(frame, builtinProfiles()[0], record.decoded);
    const std::size_t idle = stackUsedBy([] {});
    const std::size_t used = stackUsedBy([&] {
        (void)mesh.watch->observe(record, nullptr, mesh.local);
    });
    std::printf("deepest stack, worst frame: %zu bytes; state: %zu bytes\n", used - idle,
                sizeof(IdentityWatch));
#if !defined(__SANITIZE_ADDRESS__)
    // Runs inside the Arduino loop task, raised to 16 KB for it. Host frames
    // are not Xtensa frames, and -O3 inlines more deeply than the firmware's
    // -Os, so this keeps the size honest rather than proving it fits: the same
    // work measured about 6 KB on an emulated ESP32-S3.
    assert(used - idle < 8U * 1024U);
#endif
}

} // namespace

int main()
{
    testUpstreamSignaturesVerify();
    testRadioDamageIsNotForgery();
    testForgedMessagesFromASigningNode();
    testKeySwapDoesNotRedirectPrivateMessages();
    testHamModeDowngrade();
    testSomebodyUsesOurNumber();
    testARelayThatRewritesMessages();
    testTwoRadiosTakingTurns();
    testAFloodCannotEvictProvenNodes();
    testSignedRubbishCannotBuyUnlimitedTime();
    testADamagedCopyIsForgivenWhenACleanOneArrives();
    testADamagedCopyFollowedByAResignedRetryIsNotTampering();
    testAKeyDamagedOnTheWayInIsRepaired();
    testPinsSurviveAReboot();
    testKeysFromTheInternetAreOnlyEverAFallback();
    testCopiedKeys();
    testADayOfHonestTrafficAccusesNobody();
    reportCost();
    std::puts("identity watch tests passed");
}
