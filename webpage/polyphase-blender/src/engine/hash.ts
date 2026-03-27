/**
 * Hash functions - 1:1 port from C++ PluginProcessor.cpp
 * These provide deterministic pseudo-random values for crossfader/density decisions.
 */

/**
 * mix32 - integer hash finalizer (matches C++ mix32)
 * Uses 32-bit unsigned arithmetic via Math.imul and >>> for unsigned right shift.
 */
export function mix32(x: number): number {
  x = x | 0; // force int32
  x ^= x >>> 16;
  x = Math.imul(x, 0x7feb352d);
  x ^= x >>> 15;
  x = Math.imul(x, 0x846ca68b);
  x ^= x >>> 16;
  return x >>> 0; // to uint32
}

/**
 * hash32 - combine seed with two values (matches C++ hash32)
 */
export function hash32(seed: number, a: number, b: number): number {
  let x = seed | 0;
  // In C++, a is int64_t. In JS we pass the low 32 bits directly
  // and treat the high bits as 0 for typical usage.
  x ^= a | 0;
  // The high-32 multiplication: in C++ this is (a >> 32) * 0x9e3779b9
  // For our use case a fits in 32 bits, so high bits are 0 or sign-extended.
  // We simulate: if a is negative (sign bit set), the high part contribution
  const aHigh = a < 0 ? -1 : 0; // sign extension for int64 simulation
  x ^= Math.imul(aHigh, 0x9e3779b9);
  x = mix32(x);
  x ^= b | 0;
  return mix32(x) >>> 0;
}

/**
 * hashToUnitFloat - maps hash output to [0, 1) (matches C++ hashToUnitFloat)
 */
export function hashToUnitFloat(seed: number, a: number, b: number): number {
  const h = hash32(seed, a, b);
  return h * (1.0 / 4294967296.0);
}
