#!/usr/bin/env bash
# Test Lilyshark's MeshCore chat against MeshCore's own code.
#
# Not part of host_tests.sh, because it downloads MeshCore and the Crypto library
# it uses, each at a pinned commit. MESHCORE_DIR and CRYPTO_DIR use copies you have.
set -euo pipefail

here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
firmware="$(cd "${here}/../.." && pwd)"
meshcore_commit=0ec908371c9e3e6c9244edff323990cfcf794a88
crypto_commit=37a76b8f7516568e1c575b6dc9268da1ccaac6b6
work="$(mktemp -d "${TMPDIR:-/tmp}/lilyshark-interop.XXXXXX")"
trap 'rm -rf -- "${work}"' EXIT

fetch() {
  git init -q "$3"
  git -C "$3" fetch -q --depth 1 "$1" "$2"
  git -C "$3" checkout -q FETCH_HEAD
}
meshcore="${MESHCORE_DIR:-${work}/meshcore}"
crypto="${CRYPTO_DIR:-${work}/crypto}"
[[ -n "${MESHCORE_DIR:-}" ]] || fetch https://github.com/meshcore-dev/MeshCore.git "${meshcore_commit}" "${meshcore}"
[[ -n "${CRYPTO_DIR:-}" ]] || fetch https://github.com/rweather/arduinolibs.git "${crypto_commit}" "${crypto}"

lib="${crypto}/libraries/Crypto"
includes=(-I"${here}/shim" -I"${meshcore}/src" -I"${meshcore}/lib/ed25519" -I"${lib}" -I"${firmware}/include")
defines=(-DMAX_GROUP_CHANNELS=4 -DMAX_CONTACTS=16)

for source in "${meshcore}"/lib/ed25519/*.c; do
  cc -O1 -w -c "${source}" -o "${work}/ed_$(basename "${source}").o" &
done
for source in "${meshcore}"/src/{Utils,Identity,Packet,Dispatcher,Mesh}.cpp \
    "${meshcore}"/src/helpers/{BaseChatMesh,AdvertDataHelpers,TxtDataHelpers,StaticPoolPacketManager}.cpp \
    "${lib}"/{AES128,AESCommon,BlockCipher,Crypto,Hash,SHA256,Ed25519,Curve25519,BigNumberUtil,SHA512}.cpp \
    "${here}/shim/rng.cpp"; do
  [[ -f "${source}" ]] || continue
  c++ -std=c++17 -O1 -w "${defines[@]}" "${includes[@]}" -c "${source}" -o "${work}/mc_$(basename "${source}").o" &
done
for source in "${firmware}"/src/core/{meshcore_chat,meshcore_encode,meshcore_decoder}.cpp \
    "${firmware}"/src/crypto/{aes128,curve25519,ed25519,sha256}.cpp; do
  c++ -std=c++17 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined -fno-sanitize-recover=all \
    -I"${firmware}/include" -c "${source}" -o "${work}/ls_$(basename "${source}").o" &
done
c++ -std=c++17 -O1 -g -w -fsanitize=address,undefined "${defines[@]}" "${includes[@]}" \
  -c "${here}/test_meshcore_interop.cpp" -o "${work}/test.o" &
failed=0
for job in $(jobs -p); do wait "${job}" || failed=1; done
[[ "${failed}" == 0 ]] || { echo "MeshCore interop bench did not compile" >&2; exit 1; }
c++ -fsanitize=address,undefined "${work}"/*.o -o "${work}/interop"
"${work}/interop"
