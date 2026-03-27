/**
 * Web Audio API lookahead scheduler for PolyPhaseBlender.
 *
 * Uses AudioContext.currentTime as the high-precision clock source.
 * A setInterval loop runs every SCHEDULER_INTERVAL_MS and schedules
 * events up to SCHEDULER_LOOKAHEAD_MS ahead.
 *
 * In browser mode, MIDI timestamps are converted from AudioContext time
 * domain to performance.now() domain for MIDIOutput.send().
 *
 */

import type { DualPattern, SequencerParams, TransportSnapshot } from './types';
import {
  SCHEDULER_LOOKAHEAD_MS,
  SCHEDULER_INTERVAL_MS,
  MIDI_CHANNEL,
  barLengthInPpq,
} from './constants';
import { computeEventsForWindow, computeStepIndices } from './sequencer-engine';
import type { PpqEvent } from './sequencer-engine';
import { sendNoteOn, sendNoteOff, sendAllNotesOff } from './midi-output';
import { getSelectedRatio } from './ratio';

/** Callback for UI step updates */
export type StepCallback = (baseStep: number, compoundStep: number) => void;

export class Scheduler {
  private audioCtx: AudioContext | null = null;
  private midiOutput: MIDIOutput | null = null;
  private intervalId: ReturnType<typeof setInterval> | null = null;

  private isPlaying = false;
  private ppqPosition = 0;
  private ppqOrigin = 0;

  private lastScheduledPpq = 0;

  private pattern: DualPattern | null = null;
  private params: SequencerParams | null = null;

  private stepCallback: StepCallback | null = null;
  /**
   * AudioContext.currentTime (seconds) at which playback started.
   * Set to -1 until the AudioContext is actually running (handles
   * async resume from suspended state).
   */
  private playStartTimeS = 0;

  /** Set the AudioContext (caller creates and owns it) */
  setAudioContext(ctx: AudioContext): void {
    this.audioCtx = ctx;
  }

  /** Set the MIDI output device */
  setMidiOutput(output: MIDIOutput | null): void {
    this.midiOutput = output;
  }

  /** Set step callback for UI updates */
  setStepCallback(cb: StepCallback | null): void {
    this.stepCallback = cb;
  }

  /** Update pattern data (can be called while playing) */
  setPattern(p: DualPattern): void {
    this.pattern = p;
  }

  /** Update sequencer params (can be called while playing) */
  setParams(p: SequencerParams): void {
    this.params = p;
  }

  /** Start playback */
  start(): void {
    if (this.isPlaying) return;
    if (!this.audioCtx || !this.pattern || !this.params) return;

    // Resume AudioContext if suspended (browser autoplay policy)
    if (this.audioCtx.state === 'suspended') {
      this.audioCtx.resume();
    }

    this.isPlaying = true;
    this.ppqPosition = 0;
    this.ppqOrigin = 0;
    this.lastScheduledPpq = 0;

    // Lazy-anchor: set to -1 so the first valid tick anchors it
    // when AudioContext.currentTime is actually advancing.
    this.playStartTimeS = -1;

    this.intervalId = setInterval(() => this.schedulerTick(), SCHEDULER_INTERVAL_MS);
  }

  /** Stop playback */
  stop(): void {
    if (!this.isPlaying) return;
    this.isPlaying = false;

    if (this.intervalId !== null) {
      clearInterval(this.intervalId);
      this.intervalId = null;
    }

    // Kill all notes immediately
    if (this.midiOutput) {
      sendAllNotesOff(this.midiOutput, MIDI_CHANNEL, this.params?.kitRootNote);
    }

    if (this.stepCallback) {
      this.stepCallback(-1, -1);
    }
  }

  /** Get current transport state snapshot */
  getTransportSnapshot(): TransportSnapshot {
    const p = this.params;
    return {
      isPlaying: this.isPlaying,
      bpm: p?.bpm ?? 120,
      ppqPosition: this.ppqPosition,
      ppqOrigin: this.ppqOrigin,
      timeSigNumerator: 4,
      timeSigDenominator: 4,
      baseStepIndex: -1,
      compoundStepIndex: -1,
    };
  }

  /** Is playback currently active */
  get playing(): boolean {
    return this.isPlaying;
  }

  /** Core scheduler tick - runs every SCHEDULER_INTERVAL_MS */
  private schedulerTick(): void {
    if (!this.audioCtx || !this.pattern || !this.params || !this.isPlaying) return;

    const now = this.audioCtx.currentTime;

    // Wait for AudioContext to actually be running (handles async resume)
    if (now <= 0) return;

    // Lazy-anchor: set playStartTimeS on the first tick where time is valid
    if (this.playStartTimeS < 0) {
      this.playStartTimeS = now;
    }

    const bpm = this.params.bpm > 0 ? this.params.bpm : 120;
    const elapsedS = now - this.playStartTimeS;

    // Current PPQ position derived from elapsed time
    this.ppqPosition = (elapsedS * bpm) / 60.0;

    // Lookahead window in PPQ
    const lookaheadS = SCHEDULER_LOOKAHEAD_MS / 1000;
    const lookaheadPpq = (lookaheadS * bpm) / 60.0;

    const relStart = this.lastScheduledPpq;
    const relEnd = this.ppqPosition + lookaheadPpq;

    if (relEnd <= relStart) return;

    // Compute step indices for UI
    const isPhaseMode = this.params.mode === 'phase';
    const ratio = getSelectedRatio(
      this.params.ratioPresetIndex,
      this.params.customRatioNumerator,
      this.params.customRatioDenominator,
    );
    const barLen = barLengthInPpq(4, 4);
    const baseStepLen = barLen / this.pattern.base.stepCount;
    const compoundBaseStepLen = barLen / this.pattern.compound.stepCount;
    const compoundStepLen = isPhaseMode
      ? compoundBaseStepLen / Math.max(0.000001, ratio)
      : compoundBaseStepLen;
    const isMutualReset = this.params.loopControl === 'mutual-reset';

    const stepIndices = computeStepIndices(
      this.ppqPosition,
      baseStepLen,
      compoundStepLen,
      this.pattern.base.stepCount,
      this.pattern.compound.stepCount,
      isMutualReset,
    );

    if (this.stepCallback) {
      this.stepCallback(stepIndices.base, stepIndices.compound);
    }

    // Compute events for the lookahead window
    const events = computeEventsForWindow({
      relStart,
      relEnd,
      pattern: this.pattern,
      params: this.params,
    });

    // Schedule MIDI events
    if (events.length > 0 && this.midiOutput) {
      this.scheduleEvents(events, bpm, now);
    }

    this.lastScheduledPpq = relEnd;
  }

  /**
   * Convert PPQ-timed events to real-time and send to MIDI output.
   *
   * MIDIOutput.send() expects DOMHighResTimeStamp (performance.now() domain).
   * We convert from AudioContext time by computing the delta and adding to
   * the current performance.now().
   */
  private scheduleEvents(events: PpqEvent[], bpm: number, audioNowS: number): void {
    if (!this.midiOutput) return;

    const perfNow = performance.now();

    for (const evt of events) {
      // Convert relPpq to absolute AudioContext time in seconds
      const audioTimeS = this.playStartTimeS + (evt.relPpq * 60.0) / bpm;
      // Convert AudioContext time → performance.now() domain
      const midiTimestampMs = perfNow + (audioTimeS - audioNowS) * 1000;

      if (evt.isNoteOn) {
        const vel = Math.max(1, Math.min(127, Math.round(evt.velocity * 127)));
        sendNoteOn(this.midiOutput, MIDI_CHANNEL, evt.noteNumber, vel, midiTimestampMs);
      } else {
        sendNoteOff(this.midiOutput, MIDI_CHANNEL, evt.noteNumber, midiTimestampMs);
      }
    }
  }

}
