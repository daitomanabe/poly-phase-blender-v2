/** Number of drum instrument lanes */
export const NUM_INSTRUMENTS = 8;

/** MIDI channel (1-indexed as sent, 0-indexed internally) */
export const MIDI_CHANNEL = 1;

/** Instrument labels in lane order (BD at index 0 = bottom in DAW-style display) */
export const LANE_LABELS = ['BD', 'SD', 'CH', 'OH', 'LT', 'MT', 'CP', 'RS'] as const;

/** Note offsets from kit root note, matching C++ kInstrumentNoteOffsets */
export const INSTRUMENT_NOTE_OFFSETS = [0, 2, 6, 10, 5, 9, 3, 1] as const;

/** Lane accent colors (808-ish vibe, matching C++ laneAccent()) */
export const LANE_COLORS = [
  '#62d2a2', // BD - green
  '#ff6b6b', // SD - red
  '#6c8ebf', // CH - blue
  '#f6c453', // OH - yellow
  '#b38bff', // LT - purple
  '#4dd6ff', // MT - cyan
  '#f59cff', // CP - pink
  '#b0bec5', // RS - grey
] as const;

/** ConcentricRings gradient colors */
export const RING_COLORS = {
  baseStrokeA: '#62d2a2',
  baseStrokeB: '#6c8ebf',
  compStrokeA: '#ff6b6b',
  compStrokeB: '#b38bff',
  baseMarker: '#6c8ebf',
  compMarker: '#ff6b6b',
} as const;

/** Ratio presets (matching C++ ratioForPresetIndex) */
export const RATIO_PRESETS = [
  { numerator: 1, denominator: 1, label: '1:1' },
  { numerator: 3, denominator: 2, label: '3:2' },
  { numerator: 4, denominator: 3, label: '4:3' },
  { numerator: 5, denominator: 4, label: '5:4' },
  { numerator: 2, denominator: 1, label: '2:1' },
  { numerator: 3, denominator: 1, label: '3:1' },
  { numerator: 5, denominator: 3, label: '5:3' },
] as const;

/** Genre labels for pattern generator */
export const GENRE_LABELS = [
  'A - Techno (4x4)',
  'B - Juke / Footwork (Triplets)',
  'C - UK Garage',
  'D - Reggaeton (Dembow)',
  'E - Trap',
  'F - Breakbeat',
  'G - Afrobeat',
  'Drum & Bass',
  'Dubstep',
  'Hip Hop',
] as const;

/** Note names for MIDI note number display */
export const NOTE_NAMES = ['C', 'C#', 'D', 'D#', 'E', 'F', 'F#', 'G', 'G#', 'A', 'A#', 'B'] as const;

/** Convert MIDI note number to name string (e.g. 36 → "C1") */
export function noteNumberToName(midiNote: number): string {
  const clamped = Math.max(0, Math.min(127, midiNote));
  const octave = Math.floor(clamped / 12) - 1;
  const pc = clamped % 12;
  return `${NOTE_NAMES[pc]!}${octave}`;
}

/** Get MIDI note number for a lane given the kit root note */
export function noteForLane(kitRootNote: number, lane: number): number {
  const clampedLane = Math.max(0, Math.min(7, lane));
  const note = kitRootNote + INSTRUMENT_NOTE_OFFSETS[clampedLane]!;
  return Math.max(0, Math.min(127, note));
}

/** Get active bit mask for a given step count */
export function maskForSteps(stepCount: number): number {
  const steps = stepCount <= 16 ? 16 : 24;
  return (1 << steps) - 1;
}

/** Convert step count choice index to actual steps (matching C++) */
export function stepsFromChoiceIndex(index: number): 16 | 24 {
  return index === 1 ? 24 : 16;
}

/** Compute bar length in PPQ */
export function barLengthInPpq(timeSigNumerator: number, timeSigDenominator: number): number {
  const num = timeSigNumerator > 0 ? timeSigNumerator : 4;
  const den = timeSigDenominator > 0 ? timeSigDenominator : 4;
  return num * (4.0 / den);
}

/** Default sequencer parameters */
export const DEFAULT_PARAMS = {
  mode: 'phase' as const,
  ratioPresetIndex: 0,
  customRatioNumerator: 1,
  customRatioDenominator: 1,
  loopControl: 'independent' as const,
  crossfaderX: 0,
  density: 1,
  kitRootNote: 36,
  outputVelocity: 100,
  gate: 0.5,
  seed: 0,
  bpm: 120,
  baseGroove: { swing: 0, laybackMs: 0, humanizeMs: 0, accent: 0.5 },
  compoundGroove: { swing: 0, laybackMs: 0, humanizeMs: 0, accent: 0.5 },
};

/** Default base pattern: 808-ish starter groove */
export const DEFAULT_BASE_MASKS: readonly number[] = [
  0x1111, // BD: 1,5,9,13
  0x1010, // SD: 5,13
  0x5555, // CH: every 2
  0x1000, // OH: 13
  0, 0, 0, 0,
];

/** Default compound pattern */
export const DEFAULT_COMPOUND_MASKS: readonly number[] = [
  0x0101, // BD
  0x0808, // SD
  0x5555, // CH
  0x0010, // OH
  0, 0, 0, 0,
];

/** Scheduler lookahead in ms */
export const SCHEDULER_LOOKAHEAD_MS = 100;

/** Scheduler interval in ms */
export const SCHEDULER_INTERVAL_MS = 25;

/** Preset format version */
export const PRESET_FORMAT_VERSION = 4;
