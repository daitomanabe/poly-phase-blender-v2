/**
 * Web MIDI API wrapper for PolyPhaseBlender.
 */

import type { MidiDeviceInfo } from './types';
import { NUM_INSTRUMENTS, noteForLane } from './constants';

/**
 * Request MIDI access from the browser.
 * Returns null if Web MIDI is not available.
 */
export async function requestMidiAccess(): Promise<MIDIAccess | null> {
  if (!navigator.requestMIDIAccess) return null;
  try {
    return await navigator.requestMIDIAccess({ sysex: false });
  } catch {
    return null;
  }
}

/**
 * List all available MIDI outputs from a MIDIAccess object.
 */
export function getMidiOutputs(access: MIDIAccess): MidiDeviceInfo[] {
  const outputs: MidiDeviceInfo[] = [];
  access.outputs.forEach((output) => {
    outputs.push({
      id: output.id,
      name: output.name ?? 'Unknown',
      manufacturer: output.manufacturer ?? '',
      state: output.state === 'connected' ? 'connected' : 'disconnected',
    });
  });
  return outputs;
}

/**
 * Get a MIDIOutput by its id.
 */
export function getMidiOutputById(
  access: MIDIAccess,
  id: string,
): MIDIOutput | undefined {
  return access.outputs.get(id);
}

/**
 * Send a MIDI Note On message.
 * @param output - The MIDIOutput to send to
 * @param channel - 1-indexed MIDI channel (1..16)
 * @param note - MIDI note number (0..127)
 * @param velocity - Velocity (1..127)
 * @param timestamp - DOMHighResTimeStamp for scheduling (0 = send immediately)
 */
export function sendNoteOn(
  output: MIDIOutput,
  channel: number,
  note: number,
  velocity: number,
  timestamp?: number,
): void {
  const status = 0x90 | ((channel - 1) & 0x0f);
  const data = [status, note & 0x7f, velocity & 0x7f];
  if (timestamp !== undefined && timestamp > 0) {
    output.send(data, timestamp);
  } else {
    output.send(data);
  }
}

/**
 * Send a MIDI Note Off message.
 * @param output - The MIDIOutput to send to
 * @param channel - 1-indexed MIDI channel (1..16)
 * @param note - MIDI note number (0..127)
 * @param timestamp - DOMHighResTimeStamp for scheduling (0 = send immediately)
 */
export function sendNoteOff(
  output: MIDIOutput,
  channel: number,
  note: number,
  timestamp?: number,
): void {
  const status = 0x80 | ((channel - 1) & 0x0f);
  const data = [status, note & 0x7f, 0];
  if (timestamp !== undefined && timestamp > 0) {
    output.send(data, timestamp);
  } else {
    output.send(data);
  }
}

/**
 * Send All Notes Off (CC 123) and All Sound Off (CC 120) on a channel.
 * Also sends explicit note-offs for all instrument lanes.
 * @param output - The MIDIOutput
 * @param channel - 1-indexed MIDI channel
 * @param kitRootNote - Kit root note for computing per-lane note numbers
 */
export function sendAllNotesOff(
  output: MIDIOutput,
  channel: number,
  kitRootNote?: number,
): void {
  const ch = (channel - 1) & 0x0f;
  // CC 123 = All Notes Off
  output.send([0xb0 | ch, 123, 0]);
  // CC 120 = All Sound Off
  output.send([0xb0 | ch, 120, 0]);

  if (kitRootNote !== undefined) {
    for (let lane = 0; lane < NUM_INSTRUMENTS; lane++) {
      const note = noteForLane(kitRootNote, lane);
      output.send([0x80 | ch, note & 0x7f, 0]);
    }
  }
}
