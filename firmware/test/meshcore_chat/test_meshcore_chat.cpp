// MeshCore chat, against published vectors and hostile input. Whether a stock
// node agrees is settled by test/meshcore_interop, which runs one.

#include "lilyshark/crypto/aes128.h"
#include "lilyshark/crypto/ed25519.h"
#include "lilyshark/protocols/meshcore_chat.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>

using namespace lilyshark;

#define CHECK(condition)                                                      \
    do {                                                                      \
        if (!(condition)) {                                                   \
            std::fprintf(stderr, "%s:%d failed: %s\n", __FILE__, __LINE__, #condition); \
            std::exit(1);                                                     \
        }                                                                     \
    } while (false)

namespace {

void unhex(std::uint8_t *out, const char *hex)
{
    for (; hex[0] != '\0'; hex += 2) {
        const char pair[3] = {hex[0], hex[1], '\0'};
        *out++ = static_cast<std::uint8_t>(std::strtoul(pair, nullptr, 16));
    }
}

struct Person {
    std::uint8_t public_key[32]{}, private_key[64]{};
    std::unique_ptr<MeshCoreChat> chat = std::make_unique<MeshCoreChat>();
    explicit Person(std::uint32_t number)
    {
        std::uint8_t seed[32]{};
        std::memcpy(seed, &number, sizeof(number));
        do {
            ++seed[31];
            crypto::ed25519CreateKeypair(public_key, private_key, seed);
        } while (public_key[0] == 0U || public_key[0] == 0xffU);
    }
    MeshCoreIdentity self() const { return {public_key, private_key}; }
    std::uint32_t id() const
    {
        MeshCoreContact contact{};
        std::memcpy(contact.public_key, public_key, 32U);
        return contact.id();
    }
};

struct Frame {
    std::uint8_t bytes[kMeshCoreMaxFrameBytes]{};
    std::size_t length = 0;
};

Frame advert(const Person &from, const char *name, std::uint32_t timestamp,
             MeshCoreNodeType type = MeshCoreNodeType::Chat)
{
    MeshCoreAdvertAppData app{};
    app.name = name;
    app.node_type = type;
    Frame frame{};
    frame.length = encodeMeshCoreAdvert(app, timestamp, MeshCoreAdvertReach::Flood,
                                        from.public_key, from.private_key, frame.bytes,
                                        sizeof(frame.bytes));
    CHECK(frame.length != 0U);
    return frame;
}

MeshCoreEvent hear(Person &who, const Frame &frame, std::uint32_t now)
{
    return who.chat->receive(frame.bytes, frame.length, who.self(), nullptr, now);
}

Frame next(Person &who, std::uint32_t now)
{
    Frame frame{};
    frame.length = who.chat->nextFrame(now, frame.bytes, sizeof(frame.bytes));
    return frame;
}

void vectors()
{
    // FIPS-197 appendix C.1, backwards.
    std::uint8_t key[16], cipher[16], plain[16], out[16];
    unhex(key, "000102030405060708090a0b0c0d0e0f");
    unhex(cipher, "69c4e0d86a7b0430d8cdb78070b4c55a");
    unhex(plain, "00112233445566778899aabbccddeeff");
    crypto::Aes128(key).decryptBlock(cipher, out);
    CHECK(std::memcmp(out, plain, 16U) == 0);

    // MeshCore docs/companion_protocol.md, hashtag channels.
    std::uint8_t expected[16];
    unhex(expected, "9cd8fcf22a47333b591d96a2b848b73f");
    meshCoreHashtagKey("#test", key);
    CHECK(std::memcmp(key, expected, 16U) == 0);

    // Generated with MeshCore's own ed25519_key_exchange; see section 3.3 of
    // docs/development/meshcore-participation-plan.md.
    std::uint8_t seed[32], theirs[32], ours_public[32], ours_private[64], secret[32], want[32];
    std::memset(seed, 0x42, sizeof(seed));
    crypto::ed25519CreateKeypair(ours_public, ours_private, seed);
    unhex(theirs, "1ec77175b0918ed206f9ae04ec136d6d5d4315bb26305427f645b492e9350c10");
    unhex(want, "2188e7159ecbd406db766e7eb0e523e92da0ff0ac6d25713890042c577871373");
    meshCoreSharedSecret(secret, theirs, ours_private);
    CHECK(std::memcmp(secret, want, 32U) == 0);
}

void adverts()
{
    Person deck(1), ana(2), relay(3);
    CHECK(hear(deck, advert(ana, "Ana", 100U), 1000U).kind == MeshCoreEventKind::ContactNew);
    // A replay, an older one, a repeater, and our own come to nothing.
    CHECK(hear(deck, advert(ana, "Ana", 100U), 9000U).kind == MeshCoreEventKind::None);
    CHECK(hear(deck, advert(ana, "Mallory", 99U), 9000U).kind == MeshCoreEventKind::None);
    CHECK(hear(deck, advert(relay, "Relay", 100U, MeshCoreNodeType::Repeater), 9000U).kind ==
          MeshCoreEventKind::None);
    CHECK(hear(deck, advert(deck, "Me", 100U), 9000U).kind == MeshCoreEventKind::None);
    // A changed name is a broken signature.
    Frame forged = advert(ana, "Ana", 200U);
    forged.bytes[forged.length - 1U] ^= 1U;
    CHECK(hear(deck, forged, 20000U).kind == MeshCoreEventKind::None);
    CHECK(std::strcmp(deck.chat->contact(ana.id())->name, "Ana") == 0);
    CHECK(hear(deck, advert(ana, "Ana B", 200U), 30000U).kind ==
          MeshCoreEventKind::ContactUpdated);
    // Two at once: the second waits for a repeat instead of stalling the deck.
    Person ben(4);
    CHECK(hear(deck, advert(ana, "Ana C", 300U), 40000U).kind ==
          MeshCoreEventKind::ContactUpdated);
    CHECK(hear(deck, advert(ben, "Ben", 300U), 40010U).kind == MeshCoreEventKind::None);
    CHECK(hear(deck, advert(ben, "Ben", 300U), 41000U).kind == MeshCoreEventKind::ContactNew);
}

void messages()
{
    Person deck(1), ana(2), eve(5);
    CHECK(deck.chat->sendDirect(ana.id(), "too soon", 1U, deck.self(), 0U) == 0U);
    (void)hear(deck, advert(ana, "Ana", 100U), 1000U);
    (void)hear(ana, advert(deck, "Deck", 100U), 1000U);
    (void)hear(eve, advert(deck, "Deck", 100U), 1000U);

    CHECK(deck.chat->sendDirect(ana.id(), "caf\xc3\xa9\n\x1b[2J", 500U, deck.self(), 2000U) == 500U);
    const Frame sent = next(deck, 2000U);
    CHECK(sent.length != 0U && next(deck, 2000U).length == 0U);
    CHECK(hear(eve, sent, 2010U).kind == MeshCoreEventKind::None);
    const MeshCoreEvent got = hear(ana, sent, 2010U);
    // Nothing a sender types can move the cursor or start a new line.
    CHECK(got.kind == MeshCoreEventKind::DirectText && std::strcmp(got.text, "caf?  [2J") == 0);
    CHECK(hear(ana, sent, 2020U).kind == MeshCoreEventKind::None);

    // The receipt is held back, then confirms exactly this message.
    CHECK(next(ana, 2020U).length == 0U);
    const Frame receipt = next(ana, 2300U);
    const MeshCoreEvent done = hear(deck, receipt, 2310U);
    CHECK(done.kind == MeshCoreEventKind::Delivered && done.message_id == 500U);
    CHECK(hear(deck, receipt, 2320U).kind == MeshCoreEventKind::None);

    // If the receipt is lost, the retry is confirmed again but shown once.
    CHECK(deck.chat->sendDirect(ana.id(), "again", 501U, deck.self(), 3000U) != 0U);
    // The deck also owes Ana its side of the route, so more than one frame leaves.
    unsigned shown = 0;
    for (Frame frame = next(deck, 3000U); frame.length != 0U; frame = next(deck, 3000U)) {
        shown += hear(ana, frame, 3010U).kind == MeshCoreEventKind::DirectText ? 1U : 0U;
    }
    CHECK(shown == 1U);
    while (next(ana, 5000U).length != 0U) {}
    CHECK(deck.chat->service(deck.self(), 60000U).kind == MeshCoreEventKind::None);
    Frame retry{};
    for (Frame frame = next(deck, 60000U); frame.length != 0U; frame = next(deck, 60000U)) {
        if (((frame.bytes[0] >> 2U) & 0x0fU) == 2U) retry = frame;
    }
    CHECK(retry.length != 0U);
    CHECK(hear(ana, retry, 60010U).kind == MeshCoreEventKind::None);
    bool confirmed = false;
    for (Frame frame = next(ana, 61000U); frame.length != 0U; frame = next(ana, 61000U)) {
        confirmed = hear(deck, frame, 61010U).kind == MeshCoreEventKind::Delivered || confirmed;
    }
    CHECK(confirmed);

    char longest[kMeshCoreMaxTextBytes + 2U];
    std::memset(longest, 'x', sizeof(longest));
    longest[sizeof(longest) - 1U] = '\0';
    CHECK(deck.chat->sendDirect(ana.id(), longest, 502U, deck.self(), 70000U) == 0U);
    CHECK(!deck.chat->sendChannel(kMeshCorePublicChannelKey, "Deck", longest, 503U, 70000U));
}

void remembering()
{
    Person deck(1), friendly(1000);
    std::uint32_t now = 1000U;
    (void)hear(deck, advert(friendly, "Friend", 50U), now);
    CHECK(deck.chat->sendDirect(friendly.id(), "hi", 60U, deck.self(), now) != 0U);
    // A crowd passes through. The friend, the oldest of all, stays.
    for (std::uint32_t index = 0; index < kMeshCoreContactCapacity + 20U; ++index) {
        now += 1000U;
        CHECK(hear(deck, advert(Person(2000U + index), "Stranger", 100U + index), now).kind ==
              MeshCoreEventKind::ContactNew);
    }
    CHECK(deck.chat->contact(friendly.id()) != nullptr);

    static std::uint8_t record[kMeshCoreContactRecordSize];
    CHECK(deck.chat->encodeContacts(record, sizeof(record)));
    Person rebooted(1);
    CHECK(rebooted.chat->decodeContacts(record, sizeof(record)));
    CHECK(std::strcmp(rebooted.chat->contact(friendly.id())->name, "Friend") == 0);
    CHECK(rebooted.chat->contact(friendly.id())->talked_to);
    // The replay guard survives the restart too.
    CHECK(hear(rebooted, advert(friendly, "Friend", 50U), 1000U).kind == MeshCoreEventKind::None);
    record[40] ^= 1U;
    CHECK(!rebooted.chat->decodeContacts(record, sizeof(record)));
    CHECK(rebooted.chat->contact(friendly.id()) != nullptr);
}

void noise()
{
    Person deck(1), ana(2);
    const Frame good = advert(ana, "Ana", 100U);
    (void)hear(deck, good, 1000U);
    (void)hear(ana, advert(deck, "Deck", 100U), 1000U);
    CHECK(ana.chat->sendDirect(deck.id(), "hello", 7U, ana.self(), 1000U) != 0U);
    const Frame sealed = next(ana, 1000U);
    std::uint32_t state = 12345U;
    for (unsigned round = 0; round < 60000U; ++round) {
        Frame frame = round % 2U == 0U ? sealed : good;
        const auto random = [&state] {
            state = state * 1664525U + 1013904223U;
            return state >> 16U;
        };
        if (round % 3U == 0U) {
            frame.length = random() % (sizeof(frame.bytes) + 1U);
            for (std::size_t at = 0; at < frame.length; ++at) {
                frame.bytes[at] = static_cast<std::uint8_t>(random());
            }
        } else {
            frame.bytes[random() % frame.length] ^= static_cast<std::uint8_t>(1U << (random() % 8U));
            if (random() % 4U == 0U) frame.length = random() % (frame.length + 1U);
        }
        // Time stands still, so no advert gets as far as the slow signature check.
        const MeshCoreEvent event = hear(deck, frame, 1000U);
        CHECK(std::strlen(event.text) <= kMeshCoreMaxTextBytes);
        (void)next(deck, 0x70000000U);
    }
    CHECK(deck.chat->receive(nullptr, 0U, deck.self(), nullptr, 0U).kind == MeshCoreEventKind::None);
}

} // namespace

int main()
{
    vectors();
    adverts();
    messages();
    remembering();
    noise();
    std::puts("meshcore chat tests passed");
    return 0;
}
