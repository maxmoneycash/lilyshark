// Lilyshark's MeshCore chat against MeshCore itself.
//
// One side is this repository's MeshCoreChat. The other is MeshCore's own
// BaseChatMesh, the class its companion firmware is built on, and between them,
// when the test asks for distance, a real mesh::Mesh repeating as a repeater
// does. They exchange the bytes a radio would carry. Nothing here knows what
// those bytes should be, so it cannot share a misunderstanding with the code it
// is testing.
//
// Run it with run.sh, which fetches MeshCore at a pinned commit.

#include <Arduino.h>
#include <helpers/BaseChatMesh.h>
#include <helpers/SimpleMeshTables.h>
#include <helpers/StaticPoolPacketManager.h>

#include "lilyshark/crypto/ed25519.h"
#include "lilyshark/protocols/meshcore_chat.h"

#include <deque>
#include <string>
#include <vector>

static unsigned long now_ms = 1000;
unsigned long millis() { return now_ms; }
unsigned long micros() { return now_ms * 1000UL; }

#define CHECK(condition)                                                      \
    do {                                                                      \
        if (!(condition)) {                                                   \
            std::fprintf(stderr, "%s:%d failed: %s\n", __FILE__, __LINE__, #condition); \
            std::exit(1);                                                     \
        }                                                                     \
    } while (false)

using Frame = std::vector<uint8_t>;

struct Clock : mesh::MillisecondClock { unsigned long getMillis() override { return now_ms; } };
struct Rtc : mesh::RTCClock {
    uint32_t base = 1790000000U;
    uint32_t getCurrentTime() override { return base + now_ms / 1000U; }
    void setCurrentTime(uint32_t time) override { base = time - now_ms / 1000U; }
};
struct Random : mesh::RNG {
    uint32_t state;
    explicit Random(uint32_t seed) : state(seed) {}
    void random(uint8_t *out, size_t size) override {
        while (size-- > 0) {
            state = state * 1664525U + 1013904223U;
            *out++ = static_cast<uint8_t>(state >> 24U);
        }
    }
};
struct Air : mesh::Radio {
    std::deque<Frame> in;
    std::vector<Frame> out;
    int recvRaw(uint8_t *bytes, int size) override {
        if (in.empty() || static_cast<int>(in.front().size()) > size) return 0;
        const Frame frame = in.front();
        in.pop_front();
        std::memcpy(bytes, frame.data(), frame.size());
        return static_cast<int>(frame.size());
    }
    uint32_t getEstAirtimeFor(int) override { return 50; }
    float packetScore(float, int) override { return 1.0f; }
    bool startSendRaw(const uint8_t *bytes, int length) override {
        out.emplace_back(bytes, bytes + length);
        return true;
    }
    bool isSendComplete() override { return true; }
    void onSendFinished() override {}
    bool isInRecvMode() const override { return true; }
};

struct Client : BaseChatMesh {
    std::string heard_name, direct, channel;
    int direct_count = 0;
    uint32_t awaiting = 0;
    bool confirmed = false;
    ContactInfo *last = nullptr;
    Client(Air &air, Clock &ms, Random &rng, Rtc &rtc, StaticPoolPacketManager &pool,
           SimpleMeshTables &tables)
        : BaseChatMesh(air, ms, rng, rtc, pool, tables) {}
    void onDiscoveredContact(ContactInfo &contact, bool, uint8_t, const uint8_t *) override {
        heard_name = contact.name;
        last = lookupContactByPubKey(contact.id.pub_key, PUB_KEY_SIZE);
    }
    ContactInfo *processAck(const uint8_t *data) override {
        if (std::memcmp(data, &awaiting, 4) != 0) return nullptr;
        confirmed = true;
        return last;
    }
    void onContactPathUpdated(const ContactInfo &) override {}
    void onMessageRecv(const ContactInfo &, mesh::Packet *, uint32_t, const char *text) override {
        direct = text;
        ++direct_count;
    }
    void onCommandDataRecv(const ContactInfo &, mesh::Packet *, uint32_t, const char *) override {}
    void onCLICommandRecv(const ContactInfo &, mesh::Packet *, uint32_t, const char *,
                          char *) override {}
    void onSignedMessageRecv(const ContactInfo &, mesh::Packet *, uint32_t, const uint8_t *,
                             const char *) override {}
    uint32_t calcFloodTimeoutMillisFor(uint32_t air) const override { return 500 + 16 * air; }
    uint32_t calcDirectTimeoutMillisFor(uint32_t air, uint8_t) const override { return 500 + 8 * air; }
    void onSendTimeout() override {}
    void onChannelMessageRecv(const mesh::GroupChannel &, mesh::Packet *, uint32_t,
                              const char *text) override { channel = text; }
    uint8_t onContactRequest(const ContactInfo &, uint32_t, const uint8_t *, uint8_t,
                             uint8_t *) override { return 0; }
    void onContactResponse(const ContactInfo &, const uint8_t *, uint8_t) override {}
};
struct Repeater : mesh::Mesh {
    int forwarded_direct = 0;
    Repeater(Air &air, Clock &ms, Random &rng, Rtc &rtc, StaticPoolPacketManager &pool,
             SimpleMeshTables &tables)
        : mesh::Mesh(air, ms, rng, rtc, pool, tables) {}
    bool allowPacketForward(const mesh::Packet *packet) override {
        if (packet->isRouteDirect()) ++forwarded_direct;
        return true;
    }
};

template <typename Node> struct Station {
    Air air;
    Clock clock;
    Rtc rtc;
    Random rng;
    StaticPoolPacketManager pool{32};
    SimpleMeshTables tables;
    Node node;
    explicit Station(uint32_t seed) : rng(seed), node(air, clock, rng, rtc, pool, tables) {
        do { node.self_id = mesh::LocalIdentity(&rng); }
        while (node.self_id.pub_key[0] == 0x00 || node.self_id.pub_key[0] == 0xff);
        node.begin();
    }
};

struct Keys : lilyshark::ChannelKeyProvider {
    uint8_t key[16]{};
    std::size_t channelKeyCount() const noexcept override { return 1; }
    const uint8_t *channelKeyBytes(std::size_t slot) const noexcept override {
        return slot == 0 ? key : nullptr;
    }
};

struct Deck {
    lilyshark::MeshCoreChat chat;
    uint8_t public_key[32]{}, private_key[64]{};
    Keys keys;
    std::vector<lilyshark::MeshCoreEvent> events;
    std::vector<Frame> out;
    Deck() {
        const uint8_t seed[32] = {7, 1, 9, 4};
        lilyshark::crypto::ed25519CreateKeypair(public_key, private_key, seed);
        lilyshark::meshCoreHashtagKey("#test", keys.key);
        chat.configure([]() noexcept -> uint8_t { return 0x5a; },
                       [](std::size_t) noexcept -> uint32_t { return 50; });
    }
    lilyshark::MeshCoreIdentity self() const { return {public_key, private_key}; }
    int count(lilyshark::MeshCoreEventKind kind) const {
        int total = 0;
        for (const auto &event : events) total += event.kind == kind ? 1 : 0;
        return total;
    }
    const lilyshark::MeshCoreEvent *last(lilyshark::MeshCoreEventKind kind) const {
        const lilyshark::MeshCoreEvent *found = nullptr;
        for (const auto &event : events) if (event.kind == kind) found = &event;
        return found;
    }
};

/// Deck and client either hear each other or only the repeater between them.
struct World {
    Deck deck;
    Station<Client> client{11};
    Station<Repeater> repeater{29};
    bool far;
    int client_deaf = 0;
    explicit World(bool distant) : far(distant) {}

    void run(unsigned long duration) {
        for (const unsigned long end = now_ms + duration; now_ms < end; now_ms += 10) {
            const auto alarm = deck.chat.service(deck.self(), now_ms);
            if (alarm.kind != lilyshark::MeshCoreEventKind::None) deck.events.push_back(alarm);
            uint8_t bytes[lilyshark::kMeshCoreMaxFrameBytes];
            const std::size_t length = deck.chat.nextFrame(now_ms, bytes, sizeof(bytes));
            if (length != 0) deck.out.emplace_back(bytes, bytes + length);
            client.node.loop();
            if (far) repeater.node.loop();

            for (const Frame &frame : deck.out) {
                if (far) repeater.air.in.push_back(frame);
                else toClient(frame);
            }
            for (const Frame &frame : client.air.out) {
                if (far) repeater.air.in.push_back(frame);
                else toDeck(frame);
            }
            for (const Frame &frame : repeater.air.out) {
                toDeck(frame);
                toClient(frame);
            }
            deck.out.clear();
            client.air.out.clear();
            repeater.air.out.clear();
        }
    }
    void toClient(const Frame &frame) {
        if (client_deaf > 0) { --client_deaf; return; }
        client.air.in.push_back(frame);
    }
    void toDeck(const Frame &frame) {
        const auto event = deck.chat.receive(frame.data(), frame.size(), deck.self(), &deck.keys,
                                             static_cast<uint32_t>(now_ms));
        if (event.kind != lilyshark::MeshCoreEventKind::None) deck.events.push_back(event);
    }
    void meet() {
        lilyshark::MeshCoreAdvertAppData app{};
        app.name = "Lilyshark";
        uint8_t frame[lilyshark::kMeshCoreMaxFrameBytes];
        const std::size_t length = lilyshark::encodeMeshCoreAdvert(
            app, 1790000000U, lilyshark::MeshCoreAdvertReach::Flood, deck.public_key,
            deck.private_key, frame, sizeof(frame));
        CHECK(length != 0);
        deck.out.emplace_back(frame, frame + length);
        run(3000);
        mesh::Packet *advert = client.node.createSelfAdvert("Ana", 37.7749, -122.4194);
        CHECK(advert != nullptr);
        client.node.sendFlood(advert);
        run(3000);
    }
};

static void conversation(bool far)
{
    using Kind = lilyshark::MeshCoreEventKind;
    World world(far);
    world.meet();
    // Each side has the other, signature checked.
    CHECK(world.client.node.heard_name == "Lilyshark");
    CHECK(world.deck.count(Kind::ContactNew) == 1);
    const lilyshark::MeshCoreContact *ana = world.deck.last(Kind::ContactNew)->contact;
    CHECK(std::strcmp(ana->name, "Ana") == 0 && ana->has_location);
    CHECK(ana->latitude_micros == 37774900 && ana->longitude_micros == -122419400);

    // Deck to client. The first message floods and teaches both ends the route.
    CHECK(world.deck.chat.sendDirect(ana->id(), "are you at the pass?", 1790000100U,
                                     world.deck.self(), now_ms) == 1790000100U);
    world.run(4000);
    CHECK(world.client.node.direct == "are you at the pass?");
    CHECK(world.deck.count(Kind::Delivered) == 1);
    CHECK(world.deck.last(Kind::Delivered)->message_id == 1790000100U);
    CHECK((ana->out_path_length & 0x3f) == (far ? 1 : 0));

    // The second follows that route instead of flooding.
    const int routed = world.repeater.node.forwarded_direct;
    CHECK(world.deck.chat.sendDirect(ana->id(), "second one", 1790000101U, world.deck.self(),
                                     now_ms) != 0);
    world.run(4000);
    CHECK(world.client.node.direct == "second one");
    CHECK(world.deck.count(Kind::Delivered) == 2);
    CHECK(!far || world.repeater.node.forwarded_direct > routed);

    // Client to deck, at the longest length allowed, and the client is told it
    // arrived.
    const std::string longest(lilyshark::kMeshCoreMaxTextBytes, 'x');
    for (const std::string &text : {std::string("ten minutes out"), longest}) {
        uint32_t timeout = 0;
        world.client.node.confirmed = false;
        CHECK(world.client.node.last != nullptr);
        CHECK(world.client.node.sendMessage(*world.client.node.last,
                                            world.client.rtc.getCurrentTime(), 0, text.c_str(),
                                            world.client.node.awaiting, timeout) !=
              MSG_SEND_FAILED);
        world.run(4000);
        CHECK(text == world.deck.last(Kind::DirectText)->text);
        CHECK(world.client.node.confirmed);
    }
    CHECK(world.deck.count(Kind::DirectText) == 2);

    // Public, then a hashtag channel, both ways.
    CHECK(world.deck.chat.sendChannel(lilyshark::kMeshCorePublicChannelKey, "Lilyshark",
                                      "hello public", 1790000102U, now_ms));
    ChannelDetails channel{};
    std::strcpy(channel.name, "Public");
    std::memcpy(channel.channel.secret, lilyshark::kMeshCorePublicChannelKey, 16);
    CHECK(world.client.node.setChannel(0, channel));
    ChannelDetails hashtag{};
    std::strcpy(hashtag.name, "#test");
    std::memcpy(hashtag.channel.secret, world.deck.keys.key, 16);
    CHECK(world.client.node.setChannel(1, hashtag));
    world.run(2000);
    CHECK(world.client.node.channel == "Lilyshark: hello public");
    CHECK(world.deck.chat.sendChannel(world.deck.keys.key, "Lilyshark", "hello tag", 1790000103U,
                                      now_ms));
    world.run(2000);
    CHECK(world.client.node.channel == "Lilyshark: hello tag");
    for (int slot = 0; slot < 2; ++slot) {
        CHECK(world.client.node.getChannel(slot, channel));
        CHECK(world.client.node.sendGroupMessage(world.client.rtc.getCurrentTime(),
                                                 channel.channel, "Ana", "copy: all", 9));
        world.run(2000);
        const auto *event = world.deck.last(Kind::ChannelText);
        CHECK(event != nullptr && event->channel_slot == slot - 1);
        CHECK(std::strcmp(event->sender, "Ana") == 0 && std::strcmp(event->text, "copy: all") == 0);
    }
    CHECK(world.deck.count(Kind::ChannelText) == 2);
    CHECK(world.deck.count(Kind::Unconfirmed) == 0);
}

static void lostFrames()
{
    using Kind = lilyshark::MeshCoreEventKind;
    World world(false);
    world.meet();
    const uint32_t ana = world.deck.last(Kind::ContactNew)->contact->id();
    // The first try is lost. The retry arrives and is confirmed.
    world.client_deaf = 1;
    CHECK(world.deck.chat.sendDirect(ana, "try again", 1790000200U, world.deck.self(), now_ms) != 0);
    world.run(8000);
    CHECK(world.client.node.direct == "try again" && world.deck.count(Kind::Delivered) == 1);
    // Nobody there: the deck says so once, and stops.
    world.client_deaf = 1000;
    CHECK(world.deck.chat.sendDirect(ana, "hello?", 1790000201U, world.deck.self(), now_ms) != 0);
    world.run(20000);
    CHECK(world.deck.count(Kind::Unconfirmed) == 1 && world.deck.count(Kind::Delivered) == 1);
}

int main()
{
    conversation(false);
    std::puts("  direct: adverts, messages, receipts and channels, both ways");
    conversation(true);
    std::puts("  through a MeshCore repeater: the same, and the learned route is used");
    lostFrames();
    std::puts("  lost frames: retried, confirmed, and given up on");
    std::puts("meshcore interop passed");
    return 0;
}
