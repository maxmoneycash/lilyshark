#pragma once

// Where things sit on the 320 by 240 screen, and how the map is being viewed.
// Drawing and touch both read these, so a button is pressed where it is drawn.

#include "platform.h"

namespace {

enum class FieldTab : std::uint8_t {
    Lily = 0,
    Nodes,
    Map,
    Chat,
    Radio,
    Count,
};
FieldTab field_tab = FieldTab::Lily;

// z8 spans about 150 km at this latitude. The floor was z12 -- 9.6 km --
// which meant a peer past Santa Rosa could be *heard*, listed with a range,
// and still be impossible to put on the map at any zoom. A mesh whose whole
// point is distance needs a map that can hold one.
//
// The baked tile set must reach this floor. It once stopped at z12 while this
// said 8, so zooming out past a town silently dropped to the drawn chart and
// looked like the map had simply stopped working. scripts/maps/embed_map_tiles.py
// and scripts/maps/build_map_card.py both take --min-zoom; keep them at or below
// this value.
constexpr int kMapZoomMin = 8;
// z20 is ~0.12 m/px: two operators standing five metres apart are ~43 px
// apart on screen, which is the point of zooming in this far.
constexpr int kMapZoomMax = 23;
// Open as tight as the imagery is real. Past z20 the picture is
// magnified rather than sharper, so that is not a useful default.
// z20 is about 38 m across this panel -- close enough that two operators in
// one room share a pixel and anybody further is off-screen. A mesh map should
// open at mesh distances: z13 spans roughly 5 km.
constexpr int kMapZoomDefault = 13;
int map_zoom = kMapZoomDefault;
bool map_satellite = true;
bool map_chart = false;
// The render test hashes pixels, so the map must not depend on whatever a
// previous run happened to leave in /tmp. With this set, imagery comes only
// from the tiles committed to the repository.
bool map_bundled_tiles_only = false;
bool map_opened_node_detail = false;

// A tap on a map mark opens a card over the map instead of replacing the
// screen: the operator keeps their bearings, and the two things they actually
// want next — the node's numbers, or a message to it — are one tap away.
struct MapPopup {
    bool open = false;
    int node_index = -1;
    std::uint32_t id = 0;
    char name[16]{};
    double range_m = 0.0;
    double bearing_deg = 0.0;
    double lat = 0.0;
    double lon = 0.0;
    bool has_position = false;
    /// Only ever heard through the internet bridge, never on this radio.
    bool via_net = false;
};
MapPopup map_popup{};

// Dragging the map moves the view off your own position. Held in metres so a
// zoom change keeps you looking at the same ground.
double map_pan_east_m = 0.0;
double map_pan_north_m = 0.0;
bool map_panned = false;
std::uint32_t map_drag_build_ms = 0;

// The origin the last map render projected from. The popup reuses it so its
// range and bearing describe the same geometry the dots were drawn with.
double map_last_origin_lat = 0.0;
double map_last_origin_lon = 0.0;
bool map_last_origin_valid = false;

constexpr lv_coord_t kPopX = 26;
constexpr lv_coord_t kPopY = 58;
// Ends before the chip column at x=278 so the close target and the layer
// chips never share pixels. The tap handler already ordered them; this
// stops them looking like they overlap.
constexpr lv_coord_t kPopW = 248;
constexpr lv_coord_t kPopH = 118;
constexpr lv_coord_t kPopBtnY = kPopY + kPopH - 30;
constexpr lv_coord_t kPopBtnH = 22;
constexpr lv_coord_t kPopMsgX = kPopX + 10;
constexpr lv_coord_t kPopMsgW = 108;
constexpr lv_coord_t kPopTelX = kPopX + 126;
constexpr lv_coord_t kPopTelW = 116;
constexpr lv_coord_t kPopCloseW = 22;
constexpr lv_coord_t kPopCloseX = kPopX + kPopW - kPopCloseW - 6;
constexpr lv_coord_t kPopCloseY = kPopY + 6;

constexpr lv_coord_t kMapCtrlX = 278;
constexpr lv_coord_t kMapCtrlW = 40;
constexpr lv_coord_t kMapCtrlH = 22;
constexpr lv_coord_t kMapPlusY = 42;
constexpr lv_coord_t kMapMinusY = 66;
constexpr lv_coord_t kMapSatY = 90;
constexpr lv_coord_t kMapMapY = 114;
constexpr lv_coord_t kMapChartY = 138;
constexpr lv_coord_t kMapHereY = 162;
constexpr lv_coord_t kHomeGearX = 200;
constexpr lv_coord_t kHomeGearY = 28;
constexpr lv_coord_t kHomeGearW = 44;
constexpr lv_coord_t kHomeGearH = 20;
constexpr lv_coord_t kHomeHelpX = 200;
constexpr lv_coord_t kHomeHelpY = 50;
constexpr lv_coord_t kHomeIdX = 200;
constexpr lv_coord_t kHomeIdY = 72;
constexpr lv_coord_t kHomeIdW = 44;
constexpr lv_coord_t kHomeIdH = 20;
constexpr lv_coord_t kHomeHelpW = 44;
constexpr lv_coord_t kHomeHelpH = 20;
constexpr lv_coord_t kSettingsFirstY = 24;
constexpr lv_coord_t kSettingsRowH = 26;
// Display & Input rows. SHARE POSITION sits after the other toggles and
// before INPUTS, the status-only row, which stays last.
constexpr std::size_t kDisplayRowSimulate = 4;
constexpr std::size_t kDisplayRowSharePosition = 5;
constexpr std::size_t kDisplayRowInputs = 6;
constexpr std::size_t kDisplayInputRows = 7;
// Peers start below the pinned THIS DEVICE row (y 44..64).
constexpr lv_coord_t kNodesFirstY = 70;
constexpr lv_coord_t kNodesRowH = 22;
// 70 + 6*22 = 202, which clears the nav bar.
constexpr std::size_t kNodesVisible = 6;
constexpr lv_coord_t kNodesFooterY = 204;
constexpr lv_coord_t kRadioHeadY = 24;
constexpr lv_coord_t kRadioFirstY = 38;
constexpr lv_coord_t kRadioRowH = 18;
constexpr std::size_t kRadioVisible = 8;
constexpr lv_coord_t kRadioFooterY = 184;
constexpr lv_coord_t kRadioToolY = 204;
constexpr lv_coord_t kRadioToolH = 18;
constexpr lv_coord_t kRadioToolW = 58;
constexpr lv_coord_t kFiltFirstY = 52;
constexpr lv_coord_t kFiltRowH = 26;
constexpr lv_coord_t kSpecFastX = 6;
constexpr lv_coord_t kSpecDeepX = 62;
constexpr lv_coord_t kSpecModeW = 52;
constexpr lv_coord_t kRadioTimeX = 2;
constexpr lv_coord_t kRadioSrcX = 56;
constexpr lv_coord_t kRadioSrcW = 56;
constexpr lv_coord_t kRadioDstX = 114;
constexpr lv_coord_t kRadioDstW = 56;
constexpr lv_coord_t kRadioPrX = 172;
constexpr lv_coord_t kRadioKindX = 204;
constexpr lv_coord_t kRadioHX = 248;
constexpr lv_coord_t kRadioSnrX = 270;
constexpr lv_coord_t kEventsFirstY = 40;
constexpr lv_coord_t kEventsRowH = 32;
constexpr std::size_t kEventsVisible = 5;
constexpr lv_coord_t kEventsFooterY = 204;
constexpr lv_coord_t kEventBackX = 8;
constexpr lv_coord_t kEventBackY = 204;
constexpr lv_coord_t kEventBackW = 56;
constexpr lv_coord_t kEventBackH = 18;
// The message log: a summary panel, then one card per message heard.
constexpr lv_coord_t kMsgSummaryY = 26;
constexpr lv_coord_t kMsgFirstY = 66;
constexpr lv_coord_t kMsgRowH = 34;
constexpr std::size_t kMsgVisible = 4;

// Where a finished capture sends you. Without these the survey ended on the
// word COMPLETE and a START button, and everything it had just collected was
// reachable only by knowing which other screen to go to.
constexpr lv_coord_t kSurveyActY = 176;
constexpr lv_coord_t kSurveyActH = 22;
constexpr lv_coord_t kSurveyActW = 98;

constexpr lv_coord_t kToolStripY = 204;
constexpr lv_coord_t kToolChipX = 248;
constexpr lv_coord_t kToolChipW = 64;
constexpr lv_coord_t kToolChipH = 18;
constexpr lv_coord_t kTlChipY = 26;
constexpr lv_coord_t kTlChipH = 14;
constexpr lv_coord_t kTlChipW = 58;
constexpr lv_coord_t kTlChipGap = 62;
constexpr lv_coord_t kTlChipX0 = 8;
constexpr lv_coord_t kChatTabY = 26;
constexpr lv_coord_t kChatTabH = 16;
constexpr lv_coord_t kChatRuleY = 44;
constexpr lv_coord_t kChatOlderY = 44;
constexpr lv_coord_t kChatOlderH = 16;
constexpr lv_coord_t kChatOlderBtnX = 158;
constexpr lv_coord_t kChatOlderBtnW = 50;
constexpr lv_coord_t kChatNewerBtnX = 212;
constexpr lv_coord_t kChatNewerBtnW = 50;
constexpr lv_coord_t kChatMsgY = 62;
// A 12px message face plus its 8px sender line needs more than 24.
constexpr lv_coord_t kChatRowH = 26;
constexpr lv_coord_t kChatLogH = 5 * kChatRowH;
constexpr lv_coord_t kNodeChatX = 8;
constexpr lv_coord_t kNodeMapX = 72;
constexpr lv_coord_t kNodeActionY = 62;
constexpr lv_coord_t kNodeActionW = 56;
constexpr lv_coord_t kNodeActionH = 18;
std::size_t nodes_scroll_offset = 0;

struct MapHit {
    lv_coord_t x = 0;
    lv_coord_t y = 0;
    int node_index = -1;
};
std::array<MapHit, 9> map_hits{};
std::size_t map_hit_count = 0;

void open_field_tab(FieldTab tab) noexcept;
bool field_nav_tap(std::uint16_t x, std::uint16_t y) noexcept;

void build_current_screen();

} // namespace
