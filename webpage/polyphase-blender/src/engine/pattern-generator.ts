/**
 * Genre-based pattern generation.
 * Ported from C++ EditTabComponent.cpp (lines 229-960).
 */

import type { LaneMasks } from './types';
import { NUM_INSTRUMENTS, maskForSteps } from './constants';

/** Lane index constants (matching C++ kBD..kRS) */
const kBD = 0;
const kSD = 1;
const kCH = 2;
const kOH = 3;
const kLT = 4;
const kMT = 5;
const kCP = 6;
const kRS = 7;

/** Generated pattern with masks and accent masks */
export interface GeneratedPattern {
  masks: LaneMasks;
  accentMasks: LaneMasks;
}

/** Simple pseudo-random number generator (seedable) */
class SimpleRng {
  private state: number;

  constructor(seed: number) {
    this.state = (seed | 0) || 1;
  }

  next(): number {
    // xorshift32
    let x = this.state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    this.state = x;
    return (x >>> 0) / 4294967296;
  }
}

function chance(rng: SimpleRng, probability: number): boolean {
  return rng.next() < Math.max(0, Math.min(1, probability));
}

function bitAtStep(step: number): number {
  return 1 << Math.max(0, Math.min(31, step));
}

function popcount32(v: number): number {
  v = v | 0;
  v = v - ((v >> 1) & 0x55555555);
  v = (v & 0x33333333) + ((v >> 2) & 0x33333333);
  return (((v + (v >> 4)) & 0x0f0f0f0f) * 0x01010101) >> 24;
}

/**
 * Create a bitmask from 1-based step numbers.
 * Matches C++ maskFromOneBasedSteps.
 */
export function maskFromOneBasedSteps(steps: number[], stepCount: number): number {
  let mask = 0;
  for (const step of steps) {
    if (step < 1 || step > stepCount) continue;
    mask |= 1 << (step - 1);
  }
  return mask;
}

/**
 * Remap lane masks between 16 and 24 step grids.
 * Matches C++ remapMasksToSteps.
 */
export function remapMasksToSteps(
  masks: LaneMasks,
  fromSteps: number,
  toSteps: number,
): LaneMasks {
  const srcSteps = fromSteps <= 16 ? 16 : 24;
  const dstSteps = toSteps <= 16 ? 16 : 24;
  if (srcSteps === dstSteps) return [...masks] as LaneMasks;

  const srcMask = maskForSteps(srcSteps);
  const dstMask = maskForSteps(dstSteps);

  const out: LaneMasks = [0, 0, 0, 0, 0, 0, 0, 0];
  for (let lane = 0; lane < NUM_INSTRUMENTS; lane++) {
    const m = (masks[lane] ?? 0) & srcMask;
    let mapped = 0;
    for (let step = 0; step < srcSteps; step++) {
      const bit = 1 << step;
      if ((m & bit) === 0) continue;

      let newStep = Math.floor((step * dstSteps + Math.floor(srcSteps / 2)) / srcSteps);
      newStep = Math.max(0, Math.min(dstSteps - 1, newStep));
      mapped |= 1 << newStep;
    }
    out[lane] = mapped & dstMask;
  }
  return out;
}

/**
 * Rotate a pattern mask left by `amount` positions within `stepCount` bits.
 */
export function rotateLeft(mask: number, stepCount: number): number {
  const steps = stepCount <= 16 ? 16 : 24;
  const activeMask = maskForSteps(steps);
  const m = mask & activeMask;
  return ((m << 1) | ((m >>> (steps - 1)) & 1)) & activeMask;
}

/**
 * Rotate a pattern mask right by `amount` positions within `stepCount` bits.
 */
export function rotateRight(mask: number, stepCount: number): number {
  const steps = stepCount <= 16 ? 16 : 24;
  const activeMask = maskForSteps(steps);
  const m = mask & activeMask;
  return (((m >>> 1) & activeMask) | ((m & 1) << (steps - 1))) & activeMask;
}

/**
 * Get seed masks for a genre. Matches C++ seedMasksForGenre.
 * Genre IDs are 1-indexed (1=Techno .. 10=Hip Hop).
 */
export function seedMasksForGenre(genreId: number, steps: number): LaneMasks {
  const stepCount = steps <= 16 ? 16 : 24;

  const seed16: LaneMasks = [0, 0, 0, 0, 0, 0, 0, 0];
  const seed24: LaneMasks = [0, 0, 0, 0, 0, 0, 0, 0];
  let has24 = false;

  switch (genreId) {
    case 1: // Techno
      seed16[kBD] = maskFromOneBasedSteps([1, 5, 9, 13], 16);
      seed16[kCP] = maskFromOneBasedSteps([5, 13], 16);
      seed16[kCH] = maskFromOneBasedSteps([1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16], 16);
      seed16[kOH] = maskFromOneBasedSteps([7, 15], 16);
      break;

    case 2: // Footwork
      seed16[kBD] = maskFromOneBasedSteps([1, 7, 11, 15], 16);
      seed16[kSD] = maskFromOneBasedSteps([9], 16);
      seed16[kCP] = maskFromOneBasedSteps([9], 16);
      seed16[kCH] = maskFromOneBasedSteps([1, 3, 5, 7, 9, 11, 13, 15], 16);
      seed16[kRS] = maskFromOneBasedSteps([16], 16);

      has24 = true;
      seed24[kBD] = maskFromOneBasedSteps([1, 9, 17, 21], 24);
      seed24[kSD] = maskFromOneBasedSteps([13, 22], 24);
      seed24[kCP] = maskFromOneBasedSteps([13], 24);
      seed24[kCH] = maskFromOneBasedSteps([1, 3, 5, 7, 9, 11, 13, 15, 17, 19, 21, 23], 24);
      seed24[kOH] = maskFromOneBasedSteps([16, 22], 24);
      seed24[kRS] = maskFromOneBasedSteps([6, 12, 18, 24], 24);
      break;

    case 3: // UKG
      seed16[kBD] = maskFromOneBasedSteps([1, 7, 11, 15], 16);
      seed16[kSD] = maskFromOneBasedSteps([5, 13], 16);
      seed16[kCP] = maskFromOneBasedSteps([13], 16);
      seed16[kCH] = maskFromOneBasedSteps([1, 3, 6, 7, 9, 11, 14, 15], 16);
      seed16[kOH] = maskFromOneBasedSteps([4, 8, 12, 16], 16);
      seed16[kRS] = maskFromOneBasedSteps([2, 10], 16);

      has24 = true;
      seed24[kCH] = maskFromOneBasedSteps([1, 3, 4, 7, 9, 10, 13, 15, 16, 19, 21, 22], 24);
      seed24[kOH] = maskFromOneBasedSteps([16, 22], 24);
      seed24[kCP] = maskFromOneBasedSteps([22], 24);
      seed24[kRS] = maskFromOneBasedSteps([12, 24], 24);
      break;

    case 4: // Dembow
      seed16[kBD] = maskFromOneBasedSteps([1, 11], 16);
      seed16[kSD] = maskFromOneBasedSteps([5, 9, 13], 16);
      seed16[kCP] = maskFromOneBasedSteps([13], 16);
      seed16[kCH] = maskFromOneBasedSteps([1, 3, 5, 7, 9, 11, 13, 15], 16);
      seed16[kOH] = maskFromOneBasedSteps([7, 15], 16);
      seed16[kRS] = maskFromOneBasedSteps([16], 16);
      break;

    case 5: // Trap
      seed16[kBD] = maskFromOneBasedSteps([1, 9, 11, 15], 16);
      seed16[kSD] = maskFromOneBasedSteps([5, 13], 16);
      seed16[kCP] = maskFromOneBasedSteps([13], 16);
      seed16[kCH] = maskFromOneBasedSteps([1, 3, 5, 7, 9, 11, 13, 15], 16);
      seed16[kOH] = maskFromOneBasedSteps([15], 16);
      seed16[kRS] = maskFromOneBasedSteps([16], 16);

      has24 = true;
      seed24[kBD] = maskFromOneBasedSteps([1, 13, 19, 23], 24);
      seed24[kSD] = maskFromOneBasedSteps([13], 24);
      seed24[kCP] = maskFromOneBasedSteps([13], 24);
      seed24[kCH] = maskFromOneBasedSteps([1, 3, 5, 7, 9, 11, 13, 15, 17, 19, 20, 21, 22, 23, 24], 24);
      seed24[kOH] = maskFromOneBasedSteps([22], 24);
      seed24[kRS] = maskFromOneBasedSteps([24], 24);
      break;

    case 6: // Breakbeat
      seed16[kBD] = maskFromOneBasedSteps([1, 7, 11, 14], 16);
      seed16[kSD] = maskFromOneBasedSteps([5, 13], 16);
      seed16[kCH] = maskFromOneBasedSteps([1, 3, 5, 7, 9, 11, 13, 15], 16);
      seed16[kOH] = maskFromOneBasedSteps([4, 8, 12, 16], 16);
      seed16[kMT] = maskFromOneBasedSteps([6, 15], 16);
      seed16[kLT] = maskFromOneBasedSteps([12], 16);
      seed16[kRS] = maskFromOneBasedSteps([2, 10, 16], 16);

      has24 = true;
      seed24[kBD] = maskFromOneBasedSteps([1, 9, 15, 17, 23], 24);
      seed24[kSD] = maskFromOneBasedSteps([13, 21], 24);
      seed24[kCH] = maskFromOneBasedSteps([1, 2, 4, 7, 8, 10, 13, 14, 16, 19, 20, 22], 24);
      seed24[kOH] = maskFromOneBasedSteps([16, 22], 24);
      seed24[kRS] = maskFromOneBasedSteps([6, 12, 18, 24], 24);
      break;

    case 7: // Afrobeat
      seed16[kBD] = maskFromOneBasedSteps([1, 9, 11, 15], 16);
      seed16[kSD] = maskFromOneBasedSteps([5, 13], 16);
      seed16[kCP] = maskFromOneBasedSteps([1, 4, 7, 11, 13], 16);
      seed16[kCH] = maskFromOneBasedSteps([1, 3, 5, 7, 9, 11, 13, 15], 16);
      seed16[kOH] = maskFromOneBasedSteps([7, 15], 16);
      seed16[kMT] = maskFromOneBasedSteps([10], 16);
      seed16[kLT] = maskFromOneBasedSteps([12], 16);
      seed16[kRS] = maskFromOneBasedSteps([6, 14], 16);

      has24 = true;
      seed24[kBD] = maskFromOneBasedSteps([1, 15, 21], 24);
      seed24[kSD] = maskFromOneBasedSteps([13, 22], 24);
      seed24[kCP] = maskFromOneBasedSteps([1, 7, 13, 19, 22], 24);
      seed24[kCH] = maskFromOneBasedSteps([1, 3, 5, 7, 9, 11, 13, 15, 17, 19, 21, 23], 24);
      seed24[kOH] = maskFromOneBasedSteps([4, 10, 16, 22], 24);
      seed24[kRS] = maskFromOneBasedSteps([6, 12, 18, 24], 24);
      break;

    case 8: // Drum & Bass
      seed16[kBD] = maskFromOneBasedSteps([1, 11, 15], 16);
      seed16[kSD] = maskFromOneBasedSteps([5, 13], 16);
      seed16[kCH] = maskFromOneBasedSteps([1, 3, 5, 7, 9, 11, 13, 15], 16);
      seed16[kOH] = maskFromOneBasedSteps([7, 15], 16);
      seed16[kRS] = maskFromOneBasedSteps([4, 12], 16);

      has24 = true;
      seed24[kCH] = maskFromOneBasedSteps([1, 3, 5, 7, 9, 11, 13, 15, 17, 19, 21, 23], 24);
      seed24[kOH] = maskFromOneBasedSteps([4, 10, 16, 22], 24);
      seed24[kRS] = maskFromOneBasedSteps([6, 12, 18, 24], 24);
      break;

    case 9: // Dubstep
      seed16[kBD] = maskFromOneBasedSteps([1, 11], 16);
      seed16[kSD] = maskFromOneBasedSteps([9], 16);
      seed16[kCP] = maskFromOneBasedSteps([9], 16);
      seed16[kCH] = maskFromOneBasedSteps([1, 3, 5, 7, 9, 11, 13, 15], 16);
      seed16[kOH] = maskFromOneBasedSteps([15], 16);
      seed16[kRS] = maskFromOneBasedSteps([16], 16);

      has24 = true;
      seed24[kCH] = maskFromOneBasedSteps([1, 4, 7, 10, 13, 16, 19, 22], 24);
      seed24[kOH] = maskFromOneBasedSteps([10, 22], 24);
      seed24[kRS] = maskFromOneBasedSteps([23], 24);
      break;

    case 10: // Hip Hop
      seed16[kBD] = maskFromOneBasedSteps([1, 7, 11, 16], 16);
      seed16[kSD] = maskFromOneBasedSteps([5, 13], 16);
      seed16[kCP] = maskFromOneBasedSteps([13], 16);
      seed16[kCH] = maskFromOneBasedSteps([1, 3, 5, 7, 9, 11, 13, 15], 16);
      seed16[kOH] = maskFromOneBasedSteps([15], 16);
      seed16[kRS] = maskFromOneBasedSteps([4, 12], 16);

      has24 = true;
      seed24[kCH] = maskFromOneBasedSteps([1, 4, 7, 10, 13, 16, 19, 21, 22, 23, 24], 24);
      seed24[kOH] = maskFromOneBasedSteps([16, 22], 24);
      break;

    default:
      return seedMasksForGenre(1, stepCount);
  }

  if (stepCount === 16) return seed16;

  if (!has24) return remapMasksToSteps(seed16, 16, 24);

  // For 24-step: fill empty lanes from remapped 16-step pattern
  const mapped = remapMasksToSteps(seed16, 16, 24);
  for (let lane = 0; lane < NUM_INSTRUMENTS; lane++) {
    if (seed24[lane] === 0) {
      seed24[lane] = mapped[lane]!;
    }
  }

  return seed24;
}

/**
 * Generate a probabilistic pattern for a genre.
 * Faithfully ports C++ generatePatternForGenre (lines 400-960).
 *
 * @param genreId - 1-indexed genre (1=Techno .. 10=Hip Hop)
 * @param steps - 16 or 24
 * @param seed - Random seed (optional, defaults to Math.random-based)
 */
export function generatePatternForGenre(
  genreId: number,
  steps: number,
  seed?: number,
): GeneratedPattern {
  const rng = new SimpleRng(seed ?? Math.floor(Math.random() * 2147483647));
  const stepCount = steps <= 16 ? 16 : 24;
  const spb = stepCount / 4; // steps per beat
  const active = maskForSteps(stepCount);

  const isTripletGrid = spb === 6;
  const useHalftimeBackbeat = genreId === 5 || genreId === 9;
  const allowGhostSnares = chance(rng, 0.50);
  const allowHatRolls = chance(rng, 0.45);
  const allowFills = chance(rng, 0.40);

  const grooveDensity = 0.85 + rng.next() * 0.30;
  const hatDensity = 0.80 + rng.next() * 0.60;
  const percDensity = 0.80 + rng.next() * 0.40;

  const beatStartStep = (beat: number) => beat * spb;
  const isBeatStart = (sub: number) => sub === 0;
  const isOffbeat = (sub: number) => sub === Math.floor(spb / 2);
  const isTripletPulse = (sub: number) => {
    if (isTripletGrid) return sub % 2 === 0;
    return isBeatStart(sub) || isOffbeat(sub);
  };

  // --- Kick (BD) ---
  let bd = 0;
  for (let step = 0; step < stepCount; step++) {
    const beat = Math.floor(step / spb);
    const sub = step % spb;
    const bit = 1 << step;

    let p = 0;
    switch (genreId) {
      case 1:
        p = isBeatStart(sub) ? 1.0 : (isOffbeat(sub) ? 0.06 : 0.02);
        break;
      case 2:
        if (step === 0) p = 1.0;
        else if (isTripletGrid) p = isBeatStart(sub) ? 0.55 : ((sub === 2 || sub === 4) ? 0.32 : 0.08);
        else p = isBeatStart(sub) ? 0.45 : ((sub === 1 || sub === 3) ? 0.25 : 0.10);
        if (beat === 3 && sub === spb - 1) p = Math.max(p, 0.25);
        break;
      case 3:
        if (step === 0) p = 1.0;
        else if (beat === 1 && sub === spb - 1) p = 0.55;
        else if (beat === 2 && isBeatStart(sub)) p = 0.55;
        else if (beat === 2 && isOffbeat(sub)) p = 0.25;
        else if (beat === 0 && isOffbeat(sub)) p = 0.35;
        else p = isOffbeat(sub) ? 0.18 : 0.04;
        break;
      case 4:
        if (step === 0) p = 1.0;
        else if (beat === 2 && isOffbeat(sub)) p = 0.90;
        else if (beat === 1 && isOffbeat(sub)) p = 0.25;
        else if (beat === 3 && sub === spb - 1) p = 0.18;
        else p = 0.05;
        break;
      case 5:
        if (step === 0) p = 1.0;
        else if (isBeatStart(sub)) p = beat === 2 ? 0.35 : (beat === 3 ? 0.22 : 0.10);
        else if (isOffbeat(sub)) p = 0.20;
        else if (sub === spb - 1) p = 0.28;
        else if (isTripletGrid && (sub === 2 || sub === 4)) p = 0.18;
        else p = 0.06;
        break;
      case 6:
        if (step === 0) p = 1.0;
        else if (beat === 0 && sub === spb - 1) p = 0.35;
        else if (beat === 1 && isOffbeat(sub)) p = 0.45;
        else if (beat === 2 && isBeatStart(sub)) p = 0.55;
        else if (beat === 2 && sub === spb - 1) p = 0.30;
        else p = isOffbeat(sub) ? 0.18 : 0.06;
        break;
      case 7:
        if (step === 0) p = 1.0;
        else if (isBeatStart(sub)) p = 0.18;
        else if (isOffbeat(sub)) p = 0.35;
        else if (isTripletGrid && sub === 2) p = 0.25;
        else if (!isTripletGrid && sub === 1) p = 0.22;
        else p = 0.08;
        if (beat === 3 && sub === spb - 1) p = Math.max(p, 0.25);
        break;
      case 8:
        if (step === 0) p = 1.0;
        else if (isBeatStart(sub)) p = beat === 2 ? 0.35 : 0.12;
        else if (isOffbeat(sub)) p = 0.25;
        else if (sub === spb - 1) p = 0.30;
        else p = 0.06;
        break;
      case 9:
        if (step === 0) p = 1.0;
        else if (isBeatStart(sub)) p = beat === 2 ? 0.35 : 0.15;
        else if (isOffbeat(sub)) p = 0.22;
        else if (beat === 3 && sub === spb - 1) p = 0.25;
        else p = 0.05;
        break;
      case 10:
        if (step === 0) p = 1.0;
        else if (isBeatStart(sub)) p = beat === 2 ? 0.35 : 0.12;
        else if (isOffbeat(sub)) p = 0.25;
        else if (sub === spb - 1) p = 0.18;
        else p = 0.05;
        break;
      default:
        p = isBeatStart(sub) ? 0.35 : 0.10;
        break;
    }
    if (chance(rng, p * grooveDensity)) bd |= bit;
  }

  // --- Snare (SD) ---
  let sd = 0;
  for (let step = 0; step < stepCount; step++) {
    const beat = Math.floor(step / spb);
    const sub = step % spb;
    const bit = 1 << step;

    let p = 0;
    if (isBeatStart(sub)) {
      switch (genreId) {
        case 1: p = 0.06; break;
        case 2: p = beat === 2 ? 0.85 : 0.10; break;
        case 3: p = (beat === 1 || beat === 3) ? 0.95 : 0.08; break;
        case 4: p = (beat === 1 || beat === 2 || beat === 3) ? 0.95 : 0.08; break;
        case 5: p = beat === 2 ? 0.98 : 0.05; break;
        case 6: p = (beat === 1 || beat === 3) ? 0.98 : 0.10; break;
        case 7: p = (beat === 1 || beat === 3) ? 0.95 : 0.10; break;
        case 8: p = (beat === 1 || beat === 3) ? 0.98 : 0.08; break;
        case 9: p = beat === 2 ? 0.98 : 0.08; break;
        case 10: p = (beat === 1 || beat === 3) ? 0.98 : 0.08; break;
        default: p = (beat === 1 || beat === 3) ? 0.95 : 0.08; break;
      }
    } else if (allowGhostSnares) {
      if (genreId === 6 && (sub === spb - 1 || isOffbeat(sub))) p = 0.16;
      else if (genreId === 3 && sub === spb - 1) p = 0.12;
      else if (genreId === 2 && isTripletGrid && (sub === 5 || sub === 1)) p = 0.14;
      else if ((genreId === 10 || genreId === 7) && sub === spb - 1) p = 0.10;
    }
    if (chance(rng, p)) sd |= bit;
  }

  // --- Clap (CP) ---
  let cp = 0;
  for (let step = 0; step < stepCount; step++) {
    const beat = Math.floor(step / spb);
    const sub = step % spb;
    const bit = 1 << step;
    const hasSnare = (sd & bit) !== 0;

    let p = 0;
    if (isBeatStart(sub)) {
      switch (genreId) {
        case 1: p = (beat === 1 || beat === 3) ? 0.98 : 0.06; break;
        case 4: p = beat === 3 ? 0.65 : 0.10; break;
        case 5: p = beat === 2 ? 0.92 : 0.04; break;
        case 9: p = beat === 2 ? 0.92 : 0.06; break;
        case 10: p = (beat === 1 || beat === 3) ? 0.55 : 0.10; break;
        default: p = hasSnare ? 0.55 : 0.06; break;
      }
    } else {
      p = hasSnare ? 0.10 : 0.03;
    }
    if (chance(rng, p * percDensity)) cp |= bit;
  }

  // --- Open Hat (OH) ---
  let oh = 0;
  for (let step = 0; step < stepCount; step++) {
    const beat = Math.floor(step / spb);
    const sub = step % spb;
    const bit = 1 << step;

    let p = 0;
    if (isOffbeat(sub)) {
      switch (genreId) {
        case 1: p = (beat === 1 || beat === 3) ? 0.75 : 0.18; break;
        case 2: p = beat === 3 ? 0.35 : 0.12; break;
        case 3: p = (beat === 1 || beat === 3) ? 0.35 : 0.15; break;
        case 4: p = (beat === 1 || beat === 3) ? 0.65 : 0.18; break;
        case 5: p = beat === 3 ? 0.28 : 0.12; break;
        case 6: p = (beat === 1 || beat === 3) ? 0.35 : 0.20; break;
        case 7: p = 0.25; break;
        case 8: p = 0.35; break;
        case 9: p = (beat === 1 || beat === 3) ? 0.30 : 0.15; break;
        case 10: p = beat === 3 ? 0.35 : 0.18; break;
        default: p = 0.22; break;
      }
    } else if (step === stepCount - 1) {
      p = genreId === 2 ? 0.35 : 0.12;
    } else if (genreId === 2 && isTripletGrid && (sub === 2 || sub === 4)) {
      p = 0.18;
    }
    if (chance(rng, p * percDensity)) oh |= bit;
  }

  // --- Closed Hat (CH) ---
  let ch = 0;
  for (let step = 0; step < stepCount; step++) {
    const beat = Math.floor(step / spb);
    const sub = step % spb;
    const bit = 1 << step;

    if ((oh & bit) !== 0) continue;

    let p = 0;
    switch (genreId) {
      case 1:
        p = isBeatStart(sub) ? 0.95 : (isOffbeat(sub) ? 0.90 : 0.60);
        break;
      case 2:
        p = isTripletPulse(sub) ? 0.85 : (allowHatRolls ? 0.28 : 0.14);
        if (beat === 3 && sub === spb - 1) p = Math.max(p, 0.35);
        break;
      case 3:
        if (isOffbeat(sub)) p = 0.85;
        else if (sub === spb - 1) p = 0.45;
        else if (isTripletGrid && sub === 1) p = 0.25;
        else if (!isTripletGrid && sub === 1) p = 0.25;
        else p = 0.08;
        break;
      case 4:
        p = (isBeatStart(sub) || isOffbeat(sub)) ? 0.85 : 0.12;
        break;
      case 5:
        if (isBeatStart(sub) || isOffbeat(sub)) p = 0.88;
        else if (allowHatRolls)
          p = isTripletGrid ? ((sub === 2 || sub === 4) ? 0.40 : 0.22) : ((sub === 1 || sub === 3) ? 0.35 : 0.18);
        else p = 0.12;
        break;
      case 6:
        p = (isBeatStart(sub) || isOffbeat(sub)) ? 0.75 : 0.38;
        break;
      case 7:
        p = isOffbeat(sub) ? 0.85 : (isBeatStart(sub) ? 0.18 : 0.12);
        break;
      case 8:
        p = (isBeatStart(sub) || isOffbeat(sub)) ? 0.85 : 0.70;
        break;
      case 9:
        p = isOffbeat(sub) ? 0.55 : (isBeatStart(sub) ? 0.22 : 0.08);
        break;
      case 10:
        p = (isBeatStart(sub) || isOffbeat(sub)) ? 0.78 : 0.25;
        break;
      default:
        p = (isBeatStart(sub) || isOffbeat(sub)) ? 0.70 : 0.22;
        break;
    }
    if (chance(rng, p * hatDensity)) ch |= bit;
  }

  // --- Rimshot (RS) ---
  let rs = 0;
  for (let step = 0; step < stepCount; step++) {
    const beat = Math.floor(step / spb);
    const sub = step % spb;
    const bit = 1 << step;

    let p = 0;
    if (step === stepCount - 1)
      p = genreId === 2 ? 0.55 : (genreId === 6 ? 0.35 : 0.20);
    else if (genreId === 7 && (sub === 1 || (isTripletGrid && sub === 2)))
      p = 0.30;
    else if (genreId === 3 && sub === spb - 1)
      p = 0.18;
    else if (genreId === 8 && isOffbeat(sub))
      p = 0.20;
    else if (genreId === 4 && beat === 3 && sub === spb - 1)
      p = 0.25;

    if (chance(rng, p * percDensity)) rs |= bit;
  }

  // --- Toms (LT/MT) ---
  let lt = 0;
  let mt = 0;
  const fillChance = (() => {
    switch (genreId) {
      case 6: return 0.40;
      case 7: return 0.35;
      case 8: return 0.30;
      default: return 0.12;
    }
  })();

  if (allowFills && chance(rng, fillChance)) {
    const fillStart = beatStartStep(3);
    let tomHits = 0;

    for (let i = 0; i < spb; i++) {
      const step = fillStart + i;
      const bit = 1 << step;

      let p = 0;
      if (i === 0) p = 0.10;
      else if (i === Math.floor(spb / 2)) p = 0.25;
      else if (i >= spb - 2) p = 0.45;
      else p = 0.18;

      if (!chance(rng, p * percDensity)) continue;

      if (tomHits % 2 === 0) mt |= bit;
      else lt |= bit;

      tomHits++;
      if (tomHits >= 3) break;
    }
  }

  // --- Anchors / sanity constraints ---
  bd |= bitAtStep(0);
  if (genreId === 1) {
    for (let beat = 0; beat < 4; beat++) bd |= bitAtStep(beatStartStep(beat));
    cp |= bitAtStep(beatStartStep(1));
    cp |= bitAtStep(beatStartStep(3));
  }

  if (genreId === 4) {
    sd |= bitAtStep(beatStartStep(1));
    sd |= bitAtStep(beatStartStep(2));
    sd |= bitAtStep(beatStartStep(3));
  } else if (useHalftimeBackbeat) {
    sd |= bitAtStep(beatStartStep(2));
    cp |= bitAtStep(beatStartStep(2));
  } else {
    sd |= bitAtStep(beatStartStep(1));
    sd |= bitAtStep(beatStartStep(3));
  }

  // Ensure hats exist
  const minHatHits = stepCount === 24 ? 8 : 6;
  if (popcount32(ch & active) < minHatHits) {
    for (let step = 0; step < stepCount; step++) {
      const sub = step % spb;
      if (!isTripletPulse(sub)) continue;
      const bit = 1 << step;
      if ((oh & bit) === 0) ch |= bit;
    }
  }

  // Sparse lane safety net
  const seedMasks = seedMasksForGenre(genreId, stepCount);
  if (popcount32(bd & active) < 2) bd |= seedMasks[kBD]! & active;
  if (popcount32(sd & active) < 1) sd |= seedMasks[kSD]! & active;
  if (popcount32(cp & active) < 1 && (genreId === 1 || genreId === 4 || useHalftimeBackbeat))
    cp |= seedMasks[kCP]! & active;
  if (popcount32(oh & active) < 1) oh |= seedMasks[kOH]! & active;
  if (popcount32(ch & active) < minHatHits) ch |= seedMasks[kCH]! & active;
  if (popcount32(rs & active) < 1 && genreId === 2) rs |= seedMasks[kRS]! & active;

  // Avoid CH+OH double-trigger
  ch &= ~oh;

  const masks: LaneMasks = [
    bd & active, // BD
    sd & active, // SD
    ch & active, // CH
    oh & active, // OH
    lt & active, // LT
    mt & active, // MT
    cp & active, // CP
    rs & active, // RS
  ];

  // --- Accent generation ---
  const accentMasks: LaneMasks = [0, 0, 0, 0, 0, 0, 0, 0];
  for (let lane = 0; lane < NUM_INSTRUMENTS; lane++) {
    const m = masks[lane]! & active;
    let a = 0;

    for (let step = 0; step < stepCount; step++) {
      const bit = 1 << step;
      if ((m & bit) === 0) continue;

      const beat = Math.floor(step / spb);
      const sub = step % spb;

      let p = 0;
      if (lane === kBD) {
        if (step === 0) p = 1.0;
        else if (isBeatStart(sub)) p = 0.55;
        else p = 0.18;
      } else if (lane === kSD) {
        const isPrimary = useHalftimeBackbeat
          ? (beat === 2 && isBeatStart(sub))
          : ((beat === 1 || beat === 3) && isBeatStart(sub));
        p = isPrimary ? 1.0 : 0.35;
        if (genreId === 4 && (beat === 1 || beat === 2 || beat === 3) && isBeatStart(sub))
          p = 0.95;
      } else if (lane === kCP) {
        const hasSnare = (masks[kSD]! & bit) !== 0;
        const isPrimary = hasSnare && isBeatStart(sub);
        p = isPrimary ? 0.85 : 0.45;
      } else if (lane === kCH) {
        if (isOffbeat(sub)) p = 0.45;
        else if (isBeatStart(sub)) p = 0.25;
        else p = 0.12;
        if (genreId === 2 && isTripletGrid && isTripletPulse(sub))
          p = Math.max(p, 0.20);
      } else if (lane === kOH) {
        p = 0.85;
      } else if (lane === kRS) {
        p = 0.55;
      } else if (lane === kLT || lane === kMT) {
        p = 0.45;
      } else {
        p = 0.35;
      }

      if (chance(rng, p)) a |= bit;
    }

    accentMasks[lane] = a & m;
  }

  return { masks, accentMasks };
}
