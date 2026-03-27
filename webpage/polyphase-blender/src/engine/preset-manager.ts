/**
 * Preset manager - save/load/export/import using localStorage.
 */

import type { PresetData, DualPattern, GrooveParams } from './types';
import { PRESET_FORMAT_VERSION } from './constants';

const STORAGE_PREFIX = 'ppb_preset_';
const PRESET_LIST_KEY = 'ppb_preset_list';

/**
 * Save a preset to localStorage.
 */
export function savePreset(
  name: string,
  pattern: DualPattern,
  baseGroove: GrooveParams,
  compoundGroove: GrooveParams,
): void {
  const preset: PresetData = {
    formatVersion: PRESET_FORMAT_VERSION,
    name,
    savedAt: new Date().toISOString(),
    pattern,
    baseGroove,
    compoundGroove,
  };

  const key = STORAGE_PREFIX + name;
  localStorage.setItem(key, JSON.stringify(preset));

  // Update preset name list
  const names = listPresets();
  if (!names.includes(name)) {
    names.push(name);
    localStorage.setItem(PRESET_LIST_KEY, JSON.stringify(names));
  }
}

/**
 * Load a preset from localStorage. Returns null if not found.
 */
export function loadPreset(name: string): PresetData | null {
  const key = STORAGE_PREFIX + name;
  const raw = localStorage.getItem(key);
  if (!raw) return null;

  try {
    const parsed = JSON.parse(raw) as PresetData;
    if (!parsed.pattern || !parsed.baseGroove || !parsed.compoundGroove) return null;
    return parsed;
  } catch {
    return null;
  }
}

/**
 * Delete a preset from localStorage.
 */
export function deletePreset(name: string): void {
  const key = STORAGE_PREFIX + name;
  localStorage.removeItem(key);

  const names = listPresets().filter((n) => n !== name);
  localStorage.setItem(PRESET_LIST_KEY, JSON.stringify(names));
}

/**
 * List all saved preset names.
 */
export function listPresets(): string[] {
  const raw = localStorage.getItem(PRESET_LIST_KEY);
  if (!raw) return [];

  try {
    const names = JSON.parse(raw);
    if (!Array.isArray(names)) return [];
    return names.filter((n): n is string => typeof n === 'string');
  } catch {
    return [];
  }
}

/**
 * Export a preset as a JSON string (for file download).
 */
export function exportPresetJSON(preset: PresetData): string {
  return JSON.stringify(preset, null, 2);
}

/**
 * Import a preset from a JSON string.
 * Returns null if the JSON is invalid or not a valid preset.
 */
export function importPresetJSON(json: string): PresetData | null {
  try {
    const parsed = JSON.parse(json) as PresetData;
    if (
      typeof parsed.name !== 'string' ||
      !parsed.pattern ||
      !parsed.baseGroove ||
      !parsed.compoundGroove
    ) {
      return null;
    }
    // Normalize format version
    parsed.formatVersion = PRESET_FORMAT_VERSION;
    return parsed;
  } catch {
    return null;
  }
}
