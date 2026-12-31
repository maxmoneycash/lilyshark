#pragma once
// addChannel() decodes base64; the bench sets channels by their bytes instead.
inline unsigned int decode_base64(const unsigned char *, unsigned int, unsigned char *) { return 0; }
