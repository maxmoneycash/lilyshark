import assert from "node:assert/strict";
import { existsSync, readdirSync, readFileSync } from "node:fs";
import test from "node:test";

const flashPage = readFileSync(new URL("./FlashPage.tsx", import.meta.url), "utf8");
const flashHtml = readFileSync(new URL("../../flash/index.html", import.meta.url), "utf8");
const publicFlash = new URL("../../public/flash/", import.meta.url);

const NOTICE =
  "Flashing is paused while we ship a privacy fix: earlier builds broadcast exact GPS position. If you flashed Lilyshark, turn GPS off in Settings until the new build is out.";

/** The page's visible copy, with JSX line breaks and tags flattened. */
function visibleText(source: string): string {
  const body = source.slice(source.indexOf("return ("));
  return body
    .replace(/<br\s*\/>/g, " ")
    .replace(/<[^>]+>/g, " ")
    .replace(/\s+/g, " ");
}

test("the flasher is on hold and says why, in the agreed words", () => {
  assert.match(flashPage, new RegExp(`HOLD_NOTICE =\\s*"${NOTICE.replace(/[.*+?^${}()|[\]\\]/g, "\\$&")}"`));
  const text = visibleText(flashPage);
  assert.match(text, /Flashing is paused while we ship a privacy fix\./);
  assert.match(text, /Earlier builds broadcast exact GPS position\./);
  assert.match(text, /If you flashed Lilyshark, turn GPS off in Settings until the new build is out\./);
  // Link previews say the same thing, not "plug in, click install".
  assert.equal(flashHtml.split(`content="${NOTICE}"`).length - 1, 3);
  assert.match(flashHtml, /<title>Flashing paused — Lilyshark<\/title>/);
  assert.doesNotMatch(flashHtml, /click install|Flash it from the browser/);
});

test("nothing on the page installs, downloads or points at a firmware image", () => {
  // Comments may explain what was removed; the code itself must not carry it.
  const code = flashPage.replace(/\/\*[\s\S]*?\*\//g, "").replace(/^\s*\/\/.*$/gm, "");
  for (const pattern of [
    /esp-web-install-button/,
    /loadInstaller/,
    /manifest\.json/,
    /\.bin\b/,
    /\bdownload\b/,
    /sha256/i,
    /build_release\.sh/,
    /flash_tdeck\.sh/,
    /git clone/,
  ]) {
    assert.doesNotMatch(code, pattern);
  }
});

test("no firmware image or install manifest is served from /flash/", () => {
  const served = readdirSync(publicFlash);
  assert.deepEqual(served.filter((name) => name.endsWith(".bin")), []);
  assert.equal(existsSync(new URL("manifest.json", publicFlash)), false);
});

test("the flash page carries no second copy of the terminal's fonts", () => {
  // meshterm.css is the one @font-face block; Vite hashes those files out of
  // src/mesh/assets/fonts. A copy under public/flash/ would ship a second,
  // unhashed pair that nothing loads and that can silently drift.
  const strays = readdirSync(publicFlash).filter((name) => name.endsWith(".woff2"));
  assert.deepEqual(strays, []);
});
