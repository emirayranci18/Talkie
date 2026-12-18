#ifndef TKEVERSION_H
#define TKEVERSION_H

// Sürüm numarası CMakeLists.txt'deki project(... VERSION x.y.z) değerinden gelir.
#ifndef TALKIE_VERSION
#define TALKIE_VERSION "0.0.0-dev"
#endif

namespace TkeVersion {
inline constexpr const char *kString = TALKIE_VERSION;
}

#endif // TKEVERSION_H
