/**
 * Groove computation - 1:1 port from C++ PluginProcessor.cpp (lines 650-689)
 */

import type { Layer } from './types';
import { hashToUnitFloat } from './hash';

/**
 * Classic off-beat swing: delay every 2nd step.
 * Matches C++ computeSwingOffset lambda.
 */
export function computeSwingOffset(
  stepIndex: number,
  stepLenPpq: number,
  amount: number,
): number {
  if (amount <= 0 || stepLenPpq <= 0) return 0;
  if ((stepIndex & 1) === 0) return 0;
  return (amount * 0.5) * stepLenPpq;
}

/**
 * J-Dilla-esque layback: delay the backbeat lanes (SD=1, CP=6, RS=7).
 * Matches C++ computeLaybackOffset lambda.
 */
export function computeLaybackOffset(
  lane: number,
  bpm: number,
  stepLenPpq: number,
  ms: number,
): number {
  if (ms <= 0 || bpm <= 0 || stepLenPpq <= 0) return 0;
  const isBackbeatLane = lane === 1 || lane === 6 || lane === 7;
  if (!isBackbeatLane) return 0;
  const ppqOffset = (bpm / 60000.0) * ms;
  return Math.min(ppqOffset, stepLenPpq * 0.90);
}

/**
 * Hash-based random humanize offset.
 * Matches C++ computeHumanizeOffset lambda.
 */
export function computeHumanizeOffset(
  layer: Layer,
  lane: number,
  stepNumber: number,
  stepIndex: number,
  bpm: number,
  stepLenPpq: number,
  ms: number,
  seed: number,
): number {
  if (ms <= 0 || bpm <= 0 || stepLenPpq <= 0) return 0;

  const layerBits = layer === 'compound' ? 0xA6C1E5C3 : 0x1F123BB5;
  const laneBits = Math.imul(lane | 0, 0x85EBCA6B) >>> 0;
  const stepBits = Math.imul(stepIndex | 0, 0x9E3779B9) >>> 0;
  const r = hashToUnitFloat((seed ^ 0x27D4EB2D) >>> 0, stepNumber, (laneBits ^ stepBits ^ layerBits) >>> 0);

  const msOffset = r * ms;
  const ppqOffset = (bpm / 60000.0) * msOffset;
  return Math.min(ppqOffset, stepLenPpq * 0.90);
}
