# Plus internal reconstruction, second pass

## New evidence

The manufacturer's 2025 FCC submission includes original internal photographs,
prepared by Bay Area Compliance Laboratories (Shenzhen), project 2501R04077E-RF.

- [Part 1, document 8633124](https://fccid.io/2ASYE-T-DECK-PLUS/Internal-Photos/Internal-Photos-Part-1-8633124.pdf): open case, separated parts, antennas, battery and both PCB faces.
- [Part 2, document 8633125](https://fccid.io/2ASYE-T-DECK-PLUS/Internal-Photos/Internal-Photos-Part-2-8633125.pdf): radio, keyboard controller, audio codec, processor and GNSS close-ups.

Original PDFs are retained in `assets/fcc`. Their SHA-256 hashes match the
filing's published hashes. `extract_fcc.py` reconstructs the fourteen original
photographs from the PDF's JPEG strips without retouching or generated detail.

The submitted sample uses a MIA-M10Q GNSS daughterboard and internal LoRa antenna.
The existing Lilyshark exterior has an external antenna; that approved exterior
remains the subject. The FCC photographs do not establish the exact GNSS revision
inside the user's unit. Current LILYGO product variants include different GNSS
options. This is a reconstruction of the photographed M10Q internals in the
approved Lilyshark enclosure, not a claim that the user's unit was disassembled.

## Parts and measurements

- Retain all 59 approved source meshes, their material assignments and rest poses.
- Replace the original board photograph with the clear rear-board photograph from
  part 1, page 4. It exposes components formerly hidden beneath a speaker and flex.
- Rebuild the board outline and its observed holes, raised packages, connectors,
  shield cans, passives and terminals from that registration.
- Add the MIA-M10Q daughterboard, backup cell, antenna socket and photographed
  passives using part 2, page 3 as the detailed surface reference.
  The receiver package uses the manufacturer's published 4.5 × 4.5 × 1.0 mm
  dimensions: [u-blox MIA-M10 series](https://www.u-blox.com/en/product/mia-m10-series).
- Add the silver pouch battery, folded seams, amber insulating tape, protection
  strip, lead and plug. The observed label reads TEWAYCELL 405070, 3.7 V, 2000 mAh.
  A nominal 4 × 50 × 70 mm envelope is inferred from the code and photo ruler;
  thickness has not been independently measured.
- Add the ceramic GNSS patch in the rear case's top-center bracket, and the rear
  speaker. Their envelopes and harness routes are photo-derived estimates.
- Retain the external LoRa antenna configuration. Do not add the filing sample's
  internal LoRa strip as a second active antenna.

Package heights, hidden surfaces and cable curves remain illustrative. The new
photographs permit better visible placement, not fabrication or clearance claims.
No source schematic nets are inferred from the appearance of a copper trace.
The display flex, external antenna's internal RF feed, shield interiors and
front-side electronics are not reconstructed in this pass. The board reference
shows the rear surface with the overlying flex and speaker removed.

## New film

Intent: show what the Plus adds beneath the rear shell. The front assembly stays
together while the rear case and battery separate, exposing the GNSS daughterboard
and populated PCB. This complements the first film's full layer separation.

Motion candidates remain **stagger**, **annotation-callout**, and **mask-reveal**
from awesome-ai-motion. Use the first two: restrained separation, a 0.35-second
battery delay, power3-out easing and 0.65-second leader drawing. The delay is
longer than the card's 0.06-second default to separate the two large assemblies.
Turn the detached rear shell to expose the speaker and GNSS patch. Keep a readable
hold after each leader. Recipe: **Concept Explainer**, with the **Educational
Opening Hook**. Use the project Blender/FFmpeg pipeline, not a browser renderer.

| Time | Intent |
| --- | --- |
| 0–1 s | Recognize the closed handset from the rear |
| 1–3 s | Rear shell and power pack open in sequence |
| 3–5.5 s | Read the battery and its relationship to the case |
| 5.5–9 s | Inspect the revealed GNSS and main board |
| 9–11.3 s | Reassemble |
| 11.3–12 s | Still final hold |

Compose separately for 16:9 and 9:16. The long antenna can leave the frame while
the handset, battery and rear case remain legible. Keep the first batch unchanged.

## Rebuild

Run `sh video/tdeck-anatomy/render-plus.sh` from the project root. It restores the
source photographs, builds the new master, checks the approved original meshes
and the battery's rear clearance, renders both formats, adds typography, and
builds the review gallery. Requires the first batch master, Blender, FFmpeg,
Poppler's `pdfimages`, Python and Pillow. All results stay in `out/plus`.

The battery placement was corrected after a closed-case preview showed it
penetrating the back wall. `verify_plus_fit.py` checks its rear plane against
25 samples of the actual case cavity and the tripod insert end. This addresses
that specific visible defect; it does not validate every component or cable.
The measured gaps in this reconstruction are at least 1.38 mm at those sampled
case-floor locations and 0.32 mm at the insert end. The source mesh comparison
also passes: all 59 approved meshes retain their geometry, material slot names
and rest transforms. Reports live beside the new master in `out/plus`.
The full-size label review also found a mirrored battery texture. Its UV mapping
and the backup-cell face were corrected. The verification now checks the UV
orientation of the battery, backup cell and MIA-M10Q face against their visible
sides, so their original printed markings are not reflected.
