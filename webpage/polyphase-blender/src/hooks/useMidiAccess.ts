import { useEffect } from 'react';
import { useMidiStore } from '../state/midi-store';
import { isJuceHosted } from '../host/juce-host';

export function useMidiAccess() {
  const isSupported = useMidiStore((s) => s.isSupported);
  const outputs = useMidiStore((s) => s.outputs);
  const selectedOutputId = useMidiStore((s) => s.selectedOutputId);
  const setMidiAccess = useMidiStore((s) => s.setMidiAccess);
  const refreshOutputs = useMidiStore((s) => s.refreshOutputs);
  const selectOutput = useMidiStore((s) => s.selectOutput);

  useEffect(() => {
    if (isJuceHosted()) return;
    if (!isSupported) return;

    // Web MIDI mode (Chrome/Edge)
    let access: MIDIAccess | null = null;

    const handleStateChange = () => {
      refreshOutputs();
    };

    navigator.requestMIDIAccess({ sysex: false }).then(
      (midiAccess) => {
        access = midiAccess;
        setMidiAccess(midiAccess);
        midiAccess.addEventListener('statechange', handleStateChange);
      },
      (err) => {
        console.warn('Web MIDI access denied:', err);
      },
    );

    return () => {
      if (access) {
        access.removeEventListener('statechange', handleStateChange);
      }
    };
  }, [isSupported, setMidiAccess, refreshOutputs]);

  return {
    isSupported,
    outputs,
    selectedOutputId,
    selectOutput,
  };
}
