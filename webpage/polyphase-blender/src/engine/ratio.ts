import { RATIO_PRESETS } from './constants';
import type { Ratio } from './types';

/**
 * Get ratio for a preset index (matches C++ ratioForPresetIndex)
 */
export function ratioForPresetIndex(index: number): Ratio {
  if (index >= 0 && index < RATIO_PRESETS.length) {
    const preset = RATIO_PRESETS[index]!;
    return { numerator: preset.numerator, denominator: preset.denominator };
  }
  return { numerator: 1, denominator: 1 };
}

/**
 * Get ratio as a floating-point number
 */
export function ratioAsDouble(presetIndex: number): number {
  const r = ratioForPresetIndex(presetIndex);
  return r.denominator > 0 ? r.numerator / r.denominator : 1.0;
}

/**
 * Get the selected ratio as a double, handling custom ratio
 */
export function getSelectedRatio(
  presetIndex: number,
  customNumerator: number,
  customDenominator: number,
): number {
  if (presetIndex === 7) {
    const num = Math.max(1, Math.min(16, customNumerator));
    const den = Math.max(1, Math.min(16, customDenominator));
    return num / den;
  }
  return ratioAsDouble(presetIndex);
}
