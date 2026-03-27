import { create } from 'zustand';
import type { MidiDeviceInfo } from '../engine/types';

export interface MidiStore {
  midiAccess: MIDIAccess | null;
  outputs: MidiDeviceInfo[];
  selectedOutputId: string | null;
  isSupported: boolean;

  setMidiAccess: (access: MIDIAccess) => void;
  refreshOutputs: () => void;
  selectOutput: (id: string | null) => void;
  getSelectedOutput: () => MIDIOutput | null;
}

function extractOutputs(access: MIDIAccess): MidiDeviceInfo[] {
  const outputs: MidiDeviceInfo[] = [];
  access.outputs.forEach((output) => {
    outputs.push({
      id: output.id,
      name: output.name ?? 'Unknown',
      manufacturer: output.manufacturer ?? '',
      state: output.state as 'connected' | 'disconnected',
    });
  });
  return outputs;
}

export const useMidiStore = create<MidiStore>((set, get) => ({
  midiAccess: null,
  outputs: [],
  selectedOutputId: null,
  isSupported: typeof navigator !== 'undefined' && 'requestMIDIAccess' in navigator,

  setMidiAccess: (access) => {
    const outputs = extractOutputs(access);
    const { selectedOutputId } = get();
    let autoSelect = selectedOutputId;
    if (!autoSelect) {
      const firstConnected = outputs.find((o) => o.state === 'connected');
      if (firstConnected) autoSelect = firstConnected.id;
    }
    set({ midiAccess: access, outputs, selectedOutputId: autoSelect });
  },

  refreshOutputs: () => {
    const { midiAccess, selectedOutputId } = get();
    if (!midiAccess) return;
    const outputs = extractOutputs(midiAccess);
    let newSelectedId = selectedOutputId;
    if (newSelectedId) {
      const still = outputs.find((o) => o.id === newSelectedId && o.state === 'connected');
      if (!still) newSelectedId = null;
    }
    if (!newSelectedId) {
      const first = outputs.find((o) => o.state === 'connected');
      if (first) newSelectedId = first.id;
    }
    set({ outputs, selectedOutputId: newSelectedId });
  },

  selectOutput: (id) => {
    set({ selectedOutputId: id });
  },

  getSelectedOutput: () => {
    const { midiAccess, selectedOutputId } = get();
    if (!midiAccess || !selectedOutputId) return null;
    return midiAccess.outputs.get(selectedOutputId) ?? null;
  },
}));
