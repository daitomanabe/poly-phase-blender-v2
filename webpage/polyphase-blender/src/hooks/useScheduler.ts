import { useEffect } from 'react';
import { useSequencerStore } from '../state/sequencer-store';
import { useMidiStore } from '../state/midi-store';
import { useUiStore } from '../state/ui-store';
import { Scheduler } from '../engine/scheduler';
import type { SequencerParams } from '../engine/types';
import { isJuceHosted } from '../host/juce-host';

/** Singleton scheduler instance, persists across hot-reloads */
let schedulerSingleton: Scheduler | null = null;
let audioCtxSingleton: AudioContext | null = null;

function getScheduler(): Scheduler {
  if (!schedulerSingleton) {
    schedulerSingleton = new Scheduler();
  }
  return schedulerSingleton;
}

function getAudioContext(): AudioContext {
  if (!audioCtxSingleton) {
    audioCtxSingleton = new AudioContext();
  }
  return audioCtxSingleton;
}

/** Build SequencerParams from the store state snapshot */
function buildParams(s: ReturnType<typeof useSequencerStore.getState>): SequencerParams {
  return {
    mode: s.mode,
    ratioPresetIndex: s.ratioPresetIndex,
    customRatioNumerator: s.customRatioNumerator,
    customRatioDenominator: s.customRatioDenominator,
    loopControl: s.loopControl,
    crossfaderX: s.crossfaderX,
    density: s.density,
    kitRootNote: s.kitRootNote,
    outputVelocity: s.outputVelocity,
    gate: s.gate,
    seed: s.seed,
    bpm: s.bpm,
    baseGroove: s.baseGroove,
    compoundGroove: s.compoundGroove,
  };
}

/**
 * Hook that wires the Scheduler engine to React stores.
 *
 * - Reacts to isPlaying changes to start/stop the scheduler
 * - Pushes pattern + params updates to the scheduler while playing
 * - Forwards step callbacks to the UI store for playhead display
 *
 * Compatible with React 18 StrictMode (no isInitialized guard —
 * cleanup properly tears down, re-mount properly re-subscribes).
 */
export function useScheduler() {
  useEffect(() => {
    if (isJuceHosted()) {
      return;
    }

    const scheduler = getScheduler();
    const audioCtx = getAudioContext();
    scheduler.setAudioContext(audioCtx);

    // Step callback → update UI playhead
    scheduler.setStepCallback((baseStep, compoundStep) => {
      useUiStore.getState().setPlayheadPositions(baseStep, compoundStep);
    });

    // Push initial state
    const initState = useSequencerStore.getState();
    scheduler.setPattern(initState.pattern);
    scheduler.setParams(buildParams(initState));
    const initMidi = useMidiStore.getState().getSelectedOutput();
    scheduler.setMidiOutput(initMidi);

    // Subscribe to sequencer store changes
    const unsubSequencer = useSequencerStore.subscribe((state, prevState) => {
      // Always push latest pattern + params to scheduler
      scheduler.setPattern(state.pattern);
      scheduler.setParams(buildParams(state));

      // Push MIDI output
      const midiOutput = useMidiStore.getState().getSelectedOutput();
      scheduler.setMidiOutput(midiOutput);

      // Handle play/stop transitions
      if (state.isPlaying && !prevState.isPlaying) {
        // Resume AudioContext in user-gesture context, then start scheduler.
        // start() will wait for currentTime > 0 before anchoring playStartTime.
        if (audioCtx.state === 'suspended') {
          audioCtx.resume();
        }
        scheduler.start();
      } else if (!state.isPlaying && prevState.isPlaying) {
        scheduler.stop();
      }
    });

    // Subscribe to MIDI store for device changes
    const unsubMidi = useMidiStore.subscribe(() => {
      const midiOutput = useMidiStore.getState().getSelectedOutput();
      scheduler.setMidiOutput(midiOutput);
    });

    return () => {
      unsubSequencer();
      unsubMidi();
      scheduler.stop();
      scheduler.setStepCallback(null);
    };
  }, []);
}
