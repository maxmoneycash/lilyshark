import type { Tab } from "../mesh/navigation";
import "./flash.css";

/**
 * The browser flasher, on hold.
 *
 * The image this page served (v0.1.0-alpha.8, built from 6bdcda9) beacons
 * the deck's exact GPS position on the public default channel every 60 s,
 * three hops, from the first fix. Until a build that does not is ready, the
 * page offers nothing to install or download: no installer, no manifest, no
 * .bin, no build-from-source instructions that would produce the same
 * behaviour. It says why, and what someone who already flashed should do.
 *
 * Restoring the flasher is a revert of the commit that added this notice,
 * with a fixed image, manifest and hash in public/flash/.
 */
export const HOLD_NOTICE =
  "Flashing is paused while we ship a privacy fix: earlier builds broadcast exact GPS position. If you flashed Lilyshark, turn GPS off in Settings until the new build is out.";

// The page shell still hands the analyzer's tab switcher in; the notice has
// nothing to navigate to, so it is accepted and left unused.
export function FlashPage(_props: { onOpen: (tab: Tab) => void }) {
  return (
    <main className="flash-page flash-hold">
      <div className="page">
        <div className="lede" role="status">
          <div className="eyebrow">LILYSHARK / FIRMWARE INSTALLER</div>
          <h1>
            Flashing is paused
            <br />
            <span>while we ship a privacy fix.</span>
          </h1>
          <p className="sub">
            Earlier builds broadcast exact GPS position. If you flashed
            Lilyshark, turn GPS off in Settings until the new build is out.
          </p>
          <p className="release-note">
            <span className="status-dot hold-dot" />
            No firmware is offered here right now
          </p>
        </div>

        <div className="card verify-card hold-card">
          <div className="eyebrow">If you flashed Lilyshark</div>
          <h3>Turn GPS off on the deck.</h3>
          <p className="card-sub">
            Settings → Display → GPS, set to OFF. With GPS off the deck has no
            position to send. Leave it off until the new build is out.
          </p>
        </div>
      </div>
    </main>
  );
}
