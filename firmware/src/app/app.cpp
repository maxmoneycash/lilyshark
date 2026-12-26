// Lilyshark, the app.
//
// This is the only file in this folder that is compiled. It includes the parts
// below, in order, and the compiler sees one program. A screen can then read the
// deck's state directly, and there is one copy of that state.
//
// Every part includes the parts it uses, so any of them can be opened and read on
// its own. Those are always parts listed above it; the few functions it needs from
// further down are declared by name where they are called.
//
// Two programs come from this list: the firmware for the T-Deck, and the desktop
// simulator, which runs the same screens on a simulated radio. The files in
// device/ are empty in the simulator, and the ones in simulator/ on the deck.

#include "platform.h"

// What the deck is doing, and the pieces every screen is drawn from.
#include "state.h"
#include "chat/state.h"
#include "layout.h"
#include "chat/threads.h"
#include "chat/log.h"
#include "drawing.h"
#include "radio_labels.h"
#include "simulator/traffic.h"

// The map, the nodes on it, and the plots.
#include "map/geometry.h"
#include "map/tiles.h"
#include "map/plot.h"
#include "nodes.h"
#include "view_options.h"
#include "spectrum_plot.h"

// The analyzer's screens.
#include "event_log.h"
#include "screens/traffic.h"
#include "screens/nodes.h"
#include "screens/spectrum.h"
#include "screens/node_detail.h"
#include "screens/packet_detail.h"
#include "screens/map.h"
#include "screens/survey.h"
#include "screens/messages.h"
#include "screens/events.h"
#include "screens/watch.h"
#include "screens/airtime.h"
#include "screens/protocols.h"
#include "screens/timeline.h"

// Home, setup, settings and chat.
#include "shell/capture_status.h"
#include "shell/onboarding.h"
#include "shell/home.h"
#include "shell/radio_profiles.h"
#include "shell/channel_keys.h"
#include "shell/channel_key_screens.h"
#include "shell/settings.h"
#include "chat/screen.h"
#include "current_screen.h"

// Radio, storage and the phone link.
#include "device/link_output.h"
#include "device/ingest.h"
#include "device/storage.h"
#include "device/profiles.h"

// Keys and taps.
#include "input/navigation.h"
#include "input/touch.h"
#include "input/keys.h"

// The desktop simulator.
#include "simulator/interaction_test.h"
#include "simulator/render_test.h"
#include "simulator/demo.h"
#include "simulator/capture_test.h"
#include "simulator/main.h"

// The deck itself.
#include "device/peripherals.h"
#include "device/setup.h"
#include "device/mesh_transmit.h"
#include "device/link_commands.h"
#include "device/ble_api.h"
#include "device/loop.h"
