import { create } from 'zustand';
import type {
  DualPattern,
  GrooveParams,
  Layer,
  LaneMask,
  LaneMasks,
  LayerPattern,
  PresetData,
} from '../engine/types';
import {
  DEFAULT_PARAMS,
  DEFAULT_BASE_MASKS,
  DEFAULT_COMPOUND_MASKS,
} from '../engine/constants';

import { generatePatternForGenre } from '../engine/pattern-generator';

const MAX_UNDO = 50;

function makeDefaultLaneMasks(masks: readonly number[]): LaneMasks {
  return [
    masks[0]!, masks[1]!, masks[2]!, masks[3]!,
    masks[4]!, masks[5]!, masks[6]!, masks[7]!,
  ] as LaneMasks;
}

function emptyAccentMasks(): LaneMasks {
  return [0, 0, 0, 0, 0, 0, 0, 0];
}

function defaultBasePattern(): LayerPattern {
  return {
    stepCount: 16,
    laneMasks: makeDefaultLaneMasks(DEFAULT_BASE_MASKS),
    accentMasks: emptyAccentMasks(),
  };
}

function defaultCompoundPattern(): LayerPattern {
  return {
    stepCount: 16,
    laneMasks: makeDefaultLaneMasks(DEFAULT_COMPOUND_MASKS),
    accentMasks: emptyAccentMasks(),
  };
}

function defaultDualPattern(): DualPattern {
  return {
    base: defaultBasePattern(),
    compound: defaultCompoundPattern(),
  };
}

function clonePattern(p: DualPattern): DualPattern {
  return {
    base: {
      stepCount: p.base.stepCount,
      laneMasks: [...p.base.laneMasks] as LaneMasks,
      accentMasks: [...p.base.accentMasks] as LaneMasks,
    },
    compound: {
      stepCount: p.compound.stepCount,
      laneMasks: [...p.compound.laneMasks] as LaneMasks,
      accentMasks: [...p.compound.accentMasks] as LaneMasks,
    },
  };
}

function shiftMaskLeft(mask: LaneMask, steps: number): LaneMask {
  const activeBits = (1 << steps) - 1;
  const m = mask & activeBits;
  return ((m << 1) | (m >>> (steps - 1))) & activeBits;
}

function shiftMaskRight(mask: LaneMask, steps: number): LaneMask {
  const activeBits = (1 << steps) - 1;
  const m = mask & activeBits;
  return ((m >>> 1) | ((m & 1) << (steps - 1))) & activeBits;
}

export interface SequencerStore {
  // Pattern data
  pattern: DualPattern;

  // Sequencer params
  mode: 'sync' | 'phase';
  ratioPresetIndex: number;
  customRatioNumerator: number;
  customRatioDenominator: number;
  loopControl: 'independent' | 'mutual-reset';
  crossfaderX: number;
  density: number;
  kitRootNote: number;
  outputVelocity: number;
  gate: number;
  seed: number;
  bpm: number;

  // Groove params per layer
  baseGroove: GrooveParams;
  compoundGroove: GrooveParams;

  // Transport
  isPlaying: boolean;

  // Actions
  setMode: (mode: 'sync' | 'phase') => void;
  setRatioPreset: (index: number) => void;
  setCustomRatio: (num: number, den: number) => void;
  setLoopControl: (lc: 'independent' | 'mutual-reset') => void;
  setCrossfaderX: (x: number) => void;
  setDensity: (d: number) => void;
  setKitRootNote: (note: number) => void;
  setOutputVelocity: (v: number) => void;
  setGate: (g: number) => void;
  setSeed: (s: number) => void;
  randomizeSeed: () => void;
  setBpm: (bpm: number) => void;
  togglePlay: () => void;
  stop: () => void;

  // Pattern actions
  setLaneMask: (layer: Layer, lane: number, mask: LaneMask) => void;
  setLaneAccentMask: (layer: Layer, lane: number, mask: LaneMask) => void;
  setStepCount: (layer: Layer, count: 16 | 24) => void;
  clearPattern: (layer: Layer) => void;
  shiftPatternLeft: (layer: Layer) => void;
  shiftPatternRight: (layer: Layer) => void;
  copyLayerToOther: (fromLayer: Layer) => void;
  setPatternFromGenre: (layer: Layer, genreId: number) => void;
  loadPresetData: (preset: PresetData) => void;

  // Groove actions
  setBaseGroove: (params: Partial<GrooveParams>) => void;
  setCompoundGroove: (params: Partial<GrooveParams>) => void;

  // Undo support
  _undoStack: DualPattern[];
  _redoStack: DualPattern[];
  pushUndo: () => void;
  undo: () => void;
  redo: () => void;
}

function updateLayerPattern(
  state: SequencerStore,
  layer: Layer,
  updater: (lp: LayerPattern) => Partial<LayerPattern>,
): Partial<SequencerStore> {
  const current = state.pattern[layer];
  const updates = updater(current);
  return {
    pattern: {
      ...state.pattern,
      [layer]: { ...current, ...updates },
    },
  };
}

export const useSequencerStore = create<SequencerStore>((set, _get) => ({
  // Pattern data
  pattern: defaultDualPattern(),

  // Sequencer params
  mode: DEFAULT_PARAMS.mode,
  ratioPresetIndex: DEFAULT_PARAMS.ratioPresetIndex,
  customRatioNumerator: DEFAULT_PARAMS.customRatioNumerator,
  customRatioDenominator: DEFAULT_PARAMS.customRatioDenominator,
  loopControl: DEFAULT_PARAMS.loopControl,
  crossfaderX: DEFAULT_PARAMS.crossfaderX,
  density: DEFAULT_PARAMS.density,
  kitRootNote: DEFAULT_PARAMS.kitRootNote,
  outputVelocity: DEFAULT_PARAMS.outputVelocity,
  gate: DEFAULT_PARAMS.gate,
  seed: DEFAULT_PARAMS.seed,
  bpm: DEFAULT_PARAMS.bpm,

  // Groove
  baseGroove: { ...DEFAULT_PARAMS.baseGroove },
  compoundGroove: { ...DEFAULT_PARAMS.compoundGroove },

  // Transport
  isPlaying: false,

  // Actions
  setMode: (mode) => set({ mode }),
  setRatioPreset: (index) => set({ ratioPresetIndex: index }),
  setCustomRatio: (num, den) =>
    set({ customRatioNumerator: num, customRatioDenominator: den }),
  setLoopControl: (lc) => set({ loopControl: lc }),
  setCrossfaderX: (x) => set({ crossfaderX: x }),
  setDensity: (d) => set({ density: d }),
  setKitRootNote: (note) => set({ kitRootNote: note }),
  setOutputVelocity: (v) => set({ outputVelocity: v }),
  setGate: (g) => set({ gate: g }),
  setSeed: (s) => set({ seed: s }),
  randomizeSeed: () => set({ seed: Math.floor(Math.random() * Number.MAX_SAFE_INTEGER) }),
  setBpm: (bpm) => set({ bpm }),
  togglePlay: () => set((s) => ({ isPlaying: !s.isPlaying })),
  stop: () => set({ isPlaying: false }),

  // Pattern actions
  setLaneMask: (layer, lane, mask) =>
    set((s) =>
      updateLayerPattern(s, layer, (lp) => {
        const newMasks = [...lp.laneMasks] as LaneMasks;
        newMasks[lane] = mask;
        return { laneMasks: newMasks };
      }),
    ),

  setLaneAccentMask: (layer, lane, mask) =>
    set((s) =>
      updateLayerPattern(s, layer, (lp) => {
        const newMasks = [...lp.accentMasks] as LaneMasks;
        newMasks[lane] = mask;
        return { accentMasks: newMasks };
      }),
    ),

  setStepCount: (layer, count) =>
    set((s) => updateLayerPattern(s, layer, () => ({ stepCount: count }))),

  clearPattern: (layer) =>
    set((s) =>
      updateLayerPattern(s, layer, () => ({
        laneMasks: emptyAccentMasks(),
        accentMasks: emptyAccentMasks(),
      })),
    ),

  shiftPatternLeft: (layer) =>
    set((s) =>
      updateLayerPattern(s, layer, (lp) => ({
        laneMasks: lp.laneMasks.map((m) => shiftMaskLeft(m, lp.stepCount)) as unknown as LaneMasks,
        accentMasks: lp.accentMasks.map((m) => shiftMaskLeft(m, lp.stepCount)) as unknown as LaneMasks,
      })),
    ),

  shiftPatternRight: (layer) =>
    set((s) =>
      updateLayerPattern(s, layer, (lp) => ({
        laneMasks: lp.laneMasks.map((m) => shiftMaskRight(m, lp.stepCount)) as unknown as LaneMasks,
        accentMasks: lp.accentMasks.map((m) => shiftMaskRight(m, lp.stepCount)) as unknown as LaneMasks,
      })),
    ),

  copyLayerToOther: (fromLayer) =>
    set((s) => {
      const src = s.pattern[fromLayer];
      const target: Layer = fromLayer === 'base' ? 'compound' : 'base';
      return {
        pattern: {
          ...s.pattern,
          [target]: {
            stepCount: src.stepCount,
            laneMasks: [...src.laneMasks] as LaneMasks,
            accentMasks: [...src.accentMasks] as LaneMasks,
          },
        },
      };
    }),

  setPatternFromGenre: (layer, genreId) =>
    set((s) => {
      const lp = s.pattern[layer];
      const generated = generatePatternForGenre(genreId, lp.stepCount, s.seed);
      return updateLayerPattern(s, layer, () => ({
        laneMasks: generated.masks,
        accentMasks: generated.accentMasks,
      }));
    }),

  loadPresetData: (preset) =>
    set({
      pattern: clonePattern(preset.pattern),
      baseGroove: { ...preset.baseGroove },
      compoundGroove: { ...preset.compoundGroove },
    }),

  // Groove actions
  setBaseGroove: (params) =>
    set((s) => ({ baseGroove: { ...s.baseGroove, ...params } })),
  setCompoundGroove: (params) =>
    set((s) => ({ compoundGroove: { ...s.compoundGroove, ...params } })),

  // Undo support
  _undoStack: [],
  _redoStack: [],

  pushUndo: () =>
    set((s) => {
      const stack = [...s._undoStack, clonePattern(s.pattern)];
      if (stack.length > MAX_UNDO) stack.shift();
      return { _undoStack: stack, _redoStack: [] };
    }),

  undo: () =>
    set((s) => {
      if (s._undoStack.length === 0) return s;
      const stack = [...s._undoStack];
      const prev = stack.pop()!;
      return {
        _undoStack: stack,
        _redoStack: [...s._redoStack, clonePattern(s.pattern)],
        pattern: prev,
      };
    }),

  redo: () =>
    set((s) => {
      if (s._redoStack.length === 0) return s;
      const stack = [...s._redoStack];
      const next = stack.pop()!;
      return {
        _redoStack: stack,
        _undoStack: [...s._undoStack, clonePattern(s.pattern)],
        pattern: next,
      };
    }),
}));
