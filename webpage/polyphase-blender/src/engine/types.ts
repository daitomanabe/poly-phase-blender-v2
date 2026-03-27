/** Layer identifier (matches C++ enum Layer) */
export type Layer = 'base' | 'compound';

/** Ratio preset definition */
export interface Ratio {
  numerator: number;
  denominator: number;
}

/** Lane mask for a single drum lane (up to 24 bits used) */
export type LaneMask = number;

/** 8-lane drum pattern masks */
export type LaneMasks = [LaneMask, LaneMask, LaneMask, LaneMask, LaneMask, LaneMask, LaneMask, LaneMask];

/** A complete sequencer pattern (one layer) */
export interface LayerPattern {
  stepCount: 16 | 24;
  laneMasks: LaneMasks;
  accentMasks: LaneMasks;
}

/** Both layers combined */
export interface DualPattern {
  base: LayerPattern;
  compound: LayerPattern;
}

/** Groove parameters for one layer */
export interface GrooveParams {
  swing: number;       // 0..1
  laybackMs: number;   // 0..60
  humanizeMs: number;  // 0..40
  accent: number;      // 0..1
}

/** All sequencer parameters */
export interface SequencerParams {
  mode: 'sync' | 'phase';
  ratioPresetIndex: number;  // 0..7 (7 = custom)
  customRatioNumerator: number;
  customRatioDenominator: number;
  loopControl: 'independent' | 'mutual-reset';
  crossfaderX: number;  // 0..1
  density: number;      // 0..1
  kitRootNote: number;  // 0..127
  outputVelocity: number; // 1..127
  gate: number;         // 0.05..1
  seed: number;         // 0..MAX_SAFE_INTEGER
  bpm: number;          // 20..300
  baseGroove: GrooveParams;
  compoundGroove: GrooveParams;
}

/** Transport state for UI display */
export interface TransportSnapshot {
  isPlaying: boolean;
  bpm: number;
  ppqPosition: number;
  ppqOrigin: number;
  timeSigNumerator: number;
  timeSigDenominator: number;
  baseStepIndex: number;
  compoundStepIndex: number;
}

/** A MIDI event to be scheduled */
export interface ScheduledMidiEvent {
  /** Absolute time in ms (performance.now / AudioContext time base) */
  timeMs: number;
  /** MIDI note number */
  noteNumber: number;
  /** MIDI velocity (0 = note off) */
  velocity: number;
  /** MIDI channel (0-indexed internally, sent as 1-indexed) */
  channel: number;
}

/** Preset format for JSON serialization */
export interface PresetData {
  formatVersion: number;
  name: string;
  savedAt: string;
  pattern: DualPattern;
  baseGroove: GrooveParams;
  compoundGroove: GrooveParams;
}

/** MIDI device info */
export interface MidiDeviceInfo {
  id: string;
  name: string;
  manufacturer: string;
  state: 'connected' | 'disconnected';
}
