#!/usr/bin/env python3
"""Print the official-encoder vectors used by test_meshtastic_payload.cpp.

Every other vector in that test comes from our own encoder or was derived by
hand, so an encoder and decoder that shared a misreading of mesh.proto agreed
with each other and with nobody else. These bytes come from the protobuf
package Meshtastic publishes, and from AES in the `cryptography` package.

    pip install meshtastic cryptography
    python3 firmware/test/meshtastic_payload/generate_official_vectors.py
"""
import struct

from cryptography.hazmat.primitives.ciphers import Cipher, algorithms, modes
from meshtastic.protobuf import mesh_pb2, portnums_pb2

DEFAULT_PSK = bytes.fromhex("d4f1bb3a20290759f0bcffabcf4e6901")


def data(port, payload, **fields):
    message = mesh_pb2.Data(portnum=port, payload=payload, **fields)
    return message.SerializeToString()


def show(name, value):
    print("constexpr std::uint8_t %s[] = {" % name)
    for start in range(0, len(value), 8):
        print("    " + " ".join("0x%02x," % byte for byte in value[start : start + 8]))
    print("};")


user = mesh_pb2.User(
    id="!a1b2c3d4",
    long_name="Ridge Repeater",
    short_name="RDGE",
    hw_model=mesh_pb2.HardwareModel.T_DECK,
    public_key=bytes(range(32)),
)
ack = mesh_pb2.Routing(error_reason=mesh_pb2.Routing.Error.NONE).SerializeToString()
show("kOfficialNodeInfo", data(portnums_pb2.NODEINFO_APP, user.SerializeToString(), bitfield=1))
user.is_licensed = True
user.ClearField("public_key")
show("kOfficialLicensedNodeInfo", data(portnums_pb2.NODEINFO_APP, user.SerializeToString()))
show("kOfficialAck", data(portnums_pb2.ROUTING_APP, ack, request_id=0x12345678))
show("kOfficialReply", data(portnums_pb2.TEXT_MESSAGE_APP, b"got it", want_response=True,
                            reply_id=0x01020304, emoji=0x0A0B0C0D, bitfield=3))

# The whole acknowledgement frame defaultAckRequest() asks for.
source, destination, packet = 0x4C534B01, 0x336A1B2C, 0x00C0FFEE
nonce = struct.pack("<QII", packet, source, 0)
cipher = Cipher(algorithms.AES(DEFAULT_PSK), modes.CTR(nonce)).encryptor()
header = struct.pack("<III", destination, source, packet) + bytes([0x63, 0x08, 0x00, 0x00])
show("kDefaultAckFrame",
     header + cipher.update(data(portnums_pb2.ROUTING_APP, ack, request_id=0x1A2B3C4D)))
