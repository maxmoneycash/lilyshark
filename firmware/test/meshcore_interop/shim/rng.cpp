// The Crypto library's own key generators want this. MeshCore never calls them.
#include <cstdlib>
#include <RNG.h>
RNGClass::RNGClass() {}
RNGClass::~RNGClass() {}
void RNGClass::rand(uint8_t *, size_t) { std::abort(); }
RNGClass RNG;
