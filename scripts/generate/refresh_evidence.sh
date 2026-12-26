#!/usr/bin/env bash
# Refresh the network-evidence snapshot in one command.
#
# Fetches the live indexer endpoints behind lilyshark.vercel.app, pins the
# result as research/fixtures/shelby_network_snapshot.json, regenerates
# research/results_evidence.md + research/chart_blob_sizes.svg with the new
# date stamp, and republishes the docs set into webapp/public/docs/.
#
# Requires network access, deliberately: a "refresh" that reads the pinned
# fixture would stamp today's date on stale numbers. Offline, this script
# fails loudly instead.
#
# Shelbynet is an Early Access prototype chain that is wiped roughly weekly
# (see docs/strategy/2026-q3-direction.md §3), so refreshed numbers can be
# *smaller* than the previous snapshot. That is expected, not an error —
# the evidence is scale-of-testnet and only honest while dated.

set -euo pipefail
cd "$(dirname "$0")/../.."

echo "==> Fetching live network evidence and pinning the snapshot..."
if ! python3 research/shelby_network_evidence.py --save-snapshot; then
    cat >&2 <<'EOF'

refresh_evidence.sh: FAILED — could not fetch the live indexer.

No files were re-dated. If you are offline, regenerate the report from the
existing pinned snapshot (it keeps its original date stamp) with:

    python3 research/shelby_network_evidence.py --offline

and re-run this script when you have connectivity.
EOF
    exit 1
fi

echo "==> Republishing docs to webapp/public/docs/..."
python3 scripts/generate/sync_docs_to_webapp.py

echo "==> Done. New snapshot date:"
grep -m1 '^Snapshot:' research/results_evidence.md
cat <<'EOF'

Review the diff before committing:
  research/fixtures/shelby_network_snapshot.json   (the pinned raw data)
  research/results_evidence.md                      (report, new date stamp)
  research/chart_blob_sizes.svg                     (chart, new date stamp)
  webapp/public/docs/**                             (published copies)

Then update any prose that quotes the headline numbers — each quote must
carry the new snapshot date (see "Refreshing the snapshot" in
research/README.md for the single-source rule).
EOF
