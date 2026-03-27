import { useEffect, useRef } from 'react';
import type { DualPattern, LaneMasks } from '../engine/types';
import { useSequencerStore } from '../state/sequencer-store';
import { useUiStore } from '../state/ui-store';
import {
  addHostEventListener,
  emitHostEvent,
  isJuceHosted,
  type HostStatePayload,
  type HostTransportPayload,
} from '../host/juce-host';

function toLaneMasks(values: number[]): LaneMasks {
  return [
    values[0] ?? 0,
    values[1] ?? 0,
    values[2] ?? 0,
    values[3] ?? 0,
    values[4] ?? 0,
    values[5] ?? 0,
    values[6] ?? 0,
    values[7] ?? 0,
  ] as LaneMasks;
}

function clonePattern(pattern: HostStatePayload['pattern']): DualPattern {
  return {
    base: {
      stepCount: pattern.base.stepCount,
      laneMasks: toLaneMasks(pattern.base.laneMasks),
      accentMasks: toLaneMasks(pattern.base.accentMasks),
    },
    compound: {
      stepCount: pattern.compound.stepCount,
      laneMasks: toLaneMasks(pattern.compound.laneMasks),
      accentMasks: toLaneMasks(pattern.compound.accentMasks),
    },
  };
}

function buildOutgoingState(state: ReturnType<typeof useSequencerStore.getState>) {
  return {
    params: {
      mode: state.mode,
      ratioPresetIndex: state.ratioPresetIndex,
      customRatioNumerator: state.customRatioNumerator,
      customRatioDenominator: state.customRatioDenominator,
      loopControl: state.loopControl,
      crossfaderX: state.crossfaderX,
      density: state.density,
      kitRootNote: state.kitRootNote,
      outputVelocity: state.outputVelocity,
      gate: state.gate,
      seed: state.seed,
      baseGroove: state.baseGroove,
      compoundGroove: state.compoundGroove,
    },
    pattern: state.pattern,
  };
}

export function useJuceHostBridge() {
  const suppressOutgoing = useRef(false);
  const hasInitialState = useRef(false);
  const lastSentState = useRef('');

  useEffect(() => {
    if (!isJuceHosted()) {
      return;
    }

    const applyTransport = (transport: HostTransportPayload) => {
      suppressOutgoing.current = true;
      useSequencerStore.setState({
        isPlaying: transport.isPlaying,
        bpm: transport.bpm,
      });
      useUiStore.getState().setPlayheadPositions(transport.baseStepIndex, transport.compoundStepIndex);
      suppressOutgoing.current = false;
    };

    const applyState = (payload: HostStatePayload) => {
      suppressOutgoing.current = true;

      useSequencerStore.setState({
        pattern: clonePattern(payload.pattern),
        mode: payload.params.mode,
        ratioPresetIndex: payload.params.ratioPresetIndex,
        customRatioNumerator: payload.params.customRatioNumerator,
        customRatioDenominator: payload.params.customRatioDenominator,
        loopControl: payload.params.loopControl,
        crossfaderX: payload.params.crossfaderX,
        density: payload.params.density,
        kitRootNote: payload.params.kitRootNote,
        outputVelocity: payload.params.outputVelocity,
        gate: payload.params.gate,
        seed: payload.params.seed,
        bpm: payload.params.bpm,
        baseGroove: { ...payload.params.baseGroove },
        compoundGroove: { ...payload.params.compoundGroove },
        _undoStack: [],
        _redoStack: [],
      });

      lastSentState.current = JSON.stringify(buildOutgoingState(useSequencerStore.getState()));
      hasInitialState.current = true;
      suppressOutgoing.current = false;
    };

    const unsubscribeState = addHostEventListener<HostStatePayload>('ppb-state', applyState);
    const unsubscribeTransport = addHostEventListener<HostTransportPayload>('ppb-transport', applyTransport);

    const unsubscribeSequencer = useSequencerStore.subscribe((state) => {
      if (suppressOutgoing.current || !hasInitialState.current) {
        return;
      }

      const outgoing = buildOutgoingState(state);
      const serialised = JSON.stringify(outgoing);
      if (serialised === lastSentState.current) {
        return;
      }

      lastSentState.current = serialised;
      emitHostEvent('ppb-set-state', outgoing);
    });

    emitHostEvent('ppb-ready', {});

    return () => {
      unsubscribeSequencer();
      unsubscribeState();
      unsubscribeTransport();
    };
  }, []);
}
