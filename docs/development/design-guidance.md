# Design guidance

The decisions behind the map and the apps, so that a change on one platform still
fits the other.

## Direction

- The map, navigation, controls and detail views are Lilyshark's own, built in
  SwiftUI and MapKit on Apple platforms and React and Leaflet on the web. Don't
  embed another product's site or copy its interface.
- Other people's data can be shown when we have access to it, with the credit it
  asks for. If it is refused or missing, say so in a way that helps.
- A measurement means the same thing on every platform. How it is shown can
  differ: a sheet on an iPhone can be a side panel on a desktop.
- The web keeps its pink terminal look. The iOS app uses the shared `Design`
  tokens.

## The map

- The map gets most of the screen. Layers, filters and search are a small set of
  controls that stay put, and opening details never moves the map.
- The same action has the same words on both platforms. Advanced controls sit one
  level down.
- Keep these apart: the connected radio, the phone's own position, positions
  nodes have sent, recorded samples, and outside observations. A missing position
  is something to explain, not a sign that a radio is off the mesh.
- Show how old data is. Separate what was measured from distance that was
  calculated and reach that was estimated. A straight line must not look like a
  verified route.
- One accent colour for actions, one neutral palette, and the existing corners and
  spacing. Colours for signal and warnings always come with text or a symbol. No
  decorative gradients, glows, emoji or glass cards.
- Numbers line up. Long node names wrap or are cut on purpose. Ids and values that
  people need can be copied.
- Every control is at least 44 points, or 44 pixels on the web, even when what you
  see is smaller. Icon buttons have names for screen readers, and the keyboard
  focus is visible.
- Respond at once and let gestures be interrupted. Don't animate a number somebody
  is reading. Respect reduced motion and reduced transparency.
- Keep showing useful data while new data loads. Design the loading, empty,
  refused, offline, partial and error states along with the full one.

### Map controls are compact

Sources are small segmented controls floating over the map. Tall filled buttons, a
solid navigation strip, a large search card and heavy map circles were all tried
and turned down. The finished look is the light theme with pink accents.

Public keys and exact coordinates sit behind a disclosure. The map keeps its
position when you change source, and the selected marker is obvious. A city name in
the heading must not suggest that a map you have moved is still centred there.

## Before calling a change done

Look at it running on an iPhone and in the web app at desktop and phone sizes. Try
every new control, filtering and closing details, keyboard focus, long names,
missing positions, no data, no network, and coming back with cached data. Check
light and dark, larger text and safe areas. Watch the whole flow move, because a
screenshot can show a layout but not whether it feels smooth.
