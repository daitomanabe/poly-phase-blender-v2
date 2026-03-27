/**
 * Core sequencer engine - faithful port of C++ processBlockImpl (lines 470-898).
 *
 * The main entry point is `computeEventsForWindow()` which generates MIDI events
 * (as PPQ-timed note-on/off pairs) for a given PPQ window.
 */

import type {
  Layer,
  DualPattern,
  GrooveParams,
  SequencerParams,
} from './types';
import { NUM_INSTRUMENTS, noteForLane, maskForSteps, barLengthInPpq } from './constants';
import { hashToUnitFloat } from './hash';
import { getSelectedRatio } from './ratio';
import {
  computeSwingOffset,
  computeLaybackOffset,
  computeHumanizeOffset,
} from './groove';

/** A PPQ-timed event produced by the engine */
export interface PpqEvent {
  /** PPQ position relative to origin */
  relPpq: number;
  /** MIDI note number */
  noteNumber: number;
  /** Velocity 0..1 (0 = note-off) */
  velocity: number;
  /** true = note-on, false = note-off */
  isNoteOn: boolean;
  /** Layer that produced this event */
  layer: Layer;
}

/** Input parameters for computeEventsForWindow */
export interface WindowParams {
  /** Relative PPQ start of the window (ppqPosition - ppqOrigin) */
  relStart: number;
  /** Relative PPQ end of the window */
  relEnd: number;
  /** The dual pattern (base + compound) */
  pattern: DualPattern;
  /** All sequencer params */
  params: SequencerParams;
  /** Time signature numerator (default 4) */
  timeSigNumerator?: number;
  /** Time signature denominator (default 4) */
  timeSigDenominator?: number;
}

/** Step index snapshot for UI display */
export interface StepIndices {
  base: number;
  compound: number;
}

/**
 * Choose which layer plays for a given base-step window.
 * Matches C++ chooseLayerForWindow lambda.
 */
function chooseLayerForWindow(
  crossfaderX: number,
  seed: number,
  baseStepWindow: number,
): Layer {
  if (crossfaderX <= 0) return 'base';
  if (crossfaderX >= 1) return 'compound';

  const r = hashToUnitFloat(seed, baseStepWindow, 0xB1E55EED);
  return r < crossfaderX ? 'compound' : 'base';
}

/**
 * Density gate: probabilistically skip notes.
 * Matches C++ passDensity lambda.
 */
function passDensity(
  density: number,
  seed: number,
  baseStepWindow: number,
  layer: Layer,
  lane: number,
  stepNumber: number,
): boolean {
  if (density <= 0) return false;
  if (density >= 1) return true;

  const layerBits = layer === 'compound' ? 0x9E3779B9 : 0x7F4A7C15;
  const laneBits = Math.imul(lane | 0, 0x85EBCA6B) >>> 0;
  const r = hashToUnitFloat(
    (seed ^ 0xD1B54A35) >>> 0,
    baseStepWindow,
    ((stepNumber | 0) ^ layerBits ^ laneBits) >>> 0,
  );
  return r < density;
}

/**
 * Compute step index from relative PPQ position.
 * Matches C++ computeStepIndex lambda.
 */
function computeStepIndex(relPpq: number, stepLenPpq: number, steps: number): number {
  if (steps <= 0 || stepLenPpq <= 0) return -1;

  const stepNumber = Math.floor(relPpq / stepLenPpq + 1e-9);
  let idx = stepNumber % steps;
  if (idx < 0) idx += steps;
  return idx;
}

/**
 * Compute current step indices for UI display.
 */
export function computeStepIndices(
  relPpq: number,
  baseStepLenPpq: number,
  compoundStepLenPpq: number,
  baseSteps: number,
  compoundSteps: number,
  isMutualReset: boolean,
): StepIndices {
  if (
    baseSteps <= 0 ||
    compoundSteps <= 0 ||
    baseStepLenPpq <= 0 ||
    compoundStepLenPpq <= 0
  ) {
    return { base: -1, compound: -1 };
  }

  if (!isMutualReset) {
    return {
      base: computeStepIndex(relPpq, baseStepLenPpq, baseSteps),
      compound: computeStepIndex(relPpq, compoundStepLenPpq, compoundSteps),
    };
  }

  const baseLoopLen = baseStepLenPpq * baseSteps;
  const compoundLoopLen = compoundStepLenPpq * compoundSteps;
  const cycleLen = Math.max(1e-9, Math.min(baseLoopLen, compoundLoopLen));

  const cycle = Math.floor(relPpq / cycleLen);
  let relInCycle = relPpq - cycle * cycleLen;
  if (relInCycle < 0) relInCycle = 0;
  if (relInCycle >= cycleLen) relInCycle = 0;

  return {
    base: computeStepIndex(relInCycle, baseStepLenPpq, baseSteps),
    compound: computeStepIndex(relInCycle, compoundStepLenPpq, compoundSteps),
  };
}

/**
 * Main engine function: compute all MIDI events for a given PPQ window.
 * Faithfully ports the C++ processBlockImpl step-iteration and scheduling logic.
 */
export function computeEventsForWindow(wp: WindowParams): PpqEvent[] {
  const {
    relStart,
    relEnd,
    pattern,
    params,
    timeSigNumerator = 4,
    timeSigDenominator = 4,
  } = wp;

  const {
    mode,
    ratioPresetIndex,
    customRatioNumerator,
    customRatioDenominator,
    loopControl,
    crossfaderX,
    density,
    kitRootNote,
    outputVelocity,
    gate,
    seed,
    bpm,
    baseGroove,
    compoundGroove,
  } = params;

  const events: PpqEvent[] = [];

  const barLenPpq = barLengthInPpq(timeSigNumerator, timeSigDenominator);
  const baseSteps = pattern.base.stepCount;
  const compoundSteps = pattern.compound.stepCount;

  const baseStepLenPpq = barLenPpq / baseSteps;

  const baseActiveMask = maskForSteps(baseSteps);
  const compoundActiveMask = maskForSteps(compoundSteps);

  // Apply active masks to lane masks
  const baseLaneMasks: number[] = [];
  const compoundLaneMasks: number[] = [];
  const baseLaneAccentMasks: number[] = [];
  const compoundLaneAccentMasks: number[] = [];
  const laneNotes: number[] = [];

  for (let lane = 0; lane < NUM_INSTRUMENTS; lane++) {
    baseLaneMasks[lane] = (pattern.base.laneMasks[lane] ?? 0) & baseActiveMask;
    compoundLaneMasks[lane] = (pattern.compound.laneMasks[lane] ?? 0) & compoundActiveMask;
    baseLaneAccentMasks[lane] = (pattern.base.accentMasks[lane] ?? 0) & baseLaneMasks[lane]!;
    compoundLaneAccentMasks[lane] = (pattern.compound.accentMasks[lane] ?? 0) & compoundLaneMasks[lane]!;
    laneNotes[lane] = noteForLane(kitRootNote, lane);
  }

  const isPhaseMode = mode === 'phase';
  const ratio = getSelectedRatio(ratioPresetIndex, customRatioNumerator, customRatioDenominator);
  const isMutualReset = loopControl === 'mutual-reset';

  const compoundBaseStepLenPpq = barLenPpq / compoundSteps;
  const compoundStepLenPpq = isPhaseMode
    ? compoundBaseStepLenPpq / Math.max(0.000001, ratio)
    : compoundBaseStepLenPpq;

  // Velocity computation
  const vel = Math.max(0, Math.min(1, outputVelocity / 127));
  const baseVelAccent = vel + (baseGroove.accent * (1 - vel));
  const compoundVelAccent = vel + (compoundGroove.accent * (1 - vel));

  // Inner function: schedule notes for a single step
  const scheduleNotesForStep = (
    layer: Layer,
    stepNumber: number,
    stepIndex: number,
    relStepPpq: number,
    stepLenPpq: number,
    laneMasksForLayer: number[],
    laneAccentMasksForLayer: number[],
    groove: GrooveParams,
  ) => {
    // Determine base window for crossfader
    const baseWindow = Math.floor(relStepPpq / baseStepLenPpq);
    if (chooseLayerForWindow(crossfaderX, seed, baseWindow) !== layer) return;

    const bit = 1 << stepIndex;
    const stepSwing = computeSwingOffset(stepIndex, stepLenPpq, groove.swing);
    const accentedVel = layer === 'base' ? baseVelAccent : compoundVelAccent;

    for (let lane = 0; lane < NUM_INSTRUMENTS; lane++) {
      if ((laneMasksForLayer[lane]! & bit) === 0) continue;

      if (!passDensity(density, seed, baseWindow, layer, lane, stepNumber)) continue;

      const noteNumber = laneNotes[lane]!;
      const accented = (laneAccentMasksForLayer[lane]! & bit) !== 0;
      const laneVel = accented ? accentedVel : vel;

      const layback = computeLaybackOffset(lane, bpm, stepLenPpq, groove.laybackMs);
      const humanize = computeHumanizeOffset(
        layer, lane, stepNumber, stepIndex, bpm, stepLenPpq, groove.humanizeMs, seed,
      );
      const totalDelay = Math.min(stepSwing + layback + humanize, stepLenPpq * 0.95);

      const relNoteOnPpq = relStepPpq + totalDelay;

      if (relNoteOnPpq >= relStart && relNoteOnPpq < relEnd) {
        events.push({
          relPpq: relNoteOnPpq,
          noteNumber,
          velocity: laneVel,
          isNoteOn: true,
          layer,
        });
      }

      const relNoteOffPpq = relNoteOnPpq + gate * stepLenPpq;
      if (relNoteOffPpq >= relStart && relNoteOffPpq < relEnd) {
        events.push({
          relPpq: relNoteOffPpq,
          noteNumber,
          velocity: 0,
          isNoteOn: false,
          layer,
        });
      }
    }
  };

  // --- Step iteration ---
  if (!isMutualReset) {
    // Base layer (Independent mode)
    {
      let step = Math.floor(relStart / baseStepLenPpq);
      if (step * baseStepLenPpq < relStart - 1e-9) step++;

      for (; ; step++) {
        const relStepPpq = step * baseStepLenPpq;
        if (relStepPpq >= relEnd) break;

        let stepIndex = step % baseSteps;
        if (stepIndex < 0) stepIndex += baseSteps;

        scheduleNotesForStep(
          'base', step, stepIndex, relStepPpq, baseStepLenPpq,
          baseLaneMasks, baseLaneAccentMasks, baseGroove,
        );
      }
    }

    // Compound layer (Independent mode)
    {
      let step = Math.floor(relStart / compoundStepLenPpq);
      if (step * compoundStepLenPpq < relStart - 1e-9) step++;

      for (; ; step++) {
        const relStepPpq = step * compoundStepLenPpq;
        if (relStepPpq >= relEnd) break;

        let stepIndex = step % compoundSteps;
        if (stepIndex < 0) stepIndex += compoundSteps;

        scheduleNotesForStep(
          'compound', step, stepIndex, relStepPpq, compoundStepLenPpq,
          compoundLaneMasks, compoundLaneAccentMasks, compoundGroove,
        );
      }
    }
  } else {
    // Mutual Reset mode: both loops restart at cycle boundaries
    const baseLoopLenPpq = baseStepLenPpq * baseSteps;
    const compoundLoopLenPpq = compoundStepLenPpq * compoundSteps;
    const cycleLenPpq = Math.max(1e-9, Math.min(baseLoopLenPpq, compoundLoopLenPpq));

    let cycle = Math.floor(relStart / cycleLenPpq);

    for (; ; cycle++) {
      const cycleStart = cycle * cycleLenPpq;
      if (cycleStart >= relEnd) break;

      const cycleEnd = cycleStart + cycleLenPpq;
      const windowStart = Math.max(relStart, cycleStart);
      const windowEnd = Math.min(relEnd, cycleEnd);

      // Base steps restart at cycle start
      {
        let k = Math.floor((windowStart - cycleStart) / baseStepLenPpq);
        if (cycleStart + k * baseStepLenPpq < windowStart - 1e-9) k++;

        for (; ; k++) {
          const relStepPpq = cycleStart + k * baseStepLenPpq;
          if (relStepPpq >= windowEnd) break;

          const stepIndex = k % baseSteps;
          const stepNumber = Math.floor(relStepPpq / baseStepLenPpq);

          scheduleNotesForStep(
            'base', stepNumber, stepIndex, relStepPpq, baseStepLenPpq,
            baseLaneMasks, baseLaneAccentMasks, baseGroove,
          );
        }
      }

      // Compound steps restart at cycle start
      {
        const stepLen = compoundStepLenPpq;

        let k = Math.floor((windowStart - cycleStart) / stepLen);
        if (cycleStart + k * stepLen < windowStart - 1e-9) k++;

        for (; ; k++) {
          const relStepPpq = cycleStart + k * stepLen;
          if (relStepPpq >= windowEnd) break;

          const stepIndex = k % compoundSteps;
          const stepNumber = Math.floor(relStepPpq / stepLen);

          scheduleNotesForStep(
            'compound', stepNumber, stepIndex, relStepPpq, stepLen,
            compoundLaneMasks, compoundLaneAccentMasks, compoundGroove,
          );
        }
      }
    }
  }

  // Sort: by PPQ time, then note-off before note-on at same time
  events.sort((a, b) => {
    if (a.relPpq !== b.relPpq) return a.relPpq - b.relPpq;
    if (a.isNoteOn !== b.isNoteOn) return a.isNoteOn ? 1 : -1;
    return 0;
  });

  return events;
}
