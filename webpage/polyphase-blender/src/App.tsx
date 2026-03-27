import React, { useEffect } from 'react';
import { AppShell } from './components/layout/AppShell';
import { PerformanceTab } from './components/performance/PerformanceTab';
import { EditTab } from './components/edit/EditTab';
import { SettingsTab } from './components/settings/SettingsTab';
import { useUiStore } from './state/ui-store';
import { useSequencerStore } from './state/sequencer-store';
import { useMidiAccess } from './hooks/useMidiAccess';
import { useScheduler } from './hooks/useScheduler';
import { useJuceHostBridge } from './hooks/useJuceHostBridge';
import { isJuceHosted } from './host/juce-host';

export const App: React.FC = () => {
  const activeTab = useUiStore((s) => s.activeTab);
  const setActiveTab = useUiStore((s) => s.setActiveTab);
  const hostMode = isJuceHosted();

  // Initialize MIDI
  useMidiAccess();

  // Initialize scheduler (wires Scheduler class to stores)
  useScheduler();
  useJuceHostBridge();

  // Keyboard shortcuts
  useEffect(() => {
    const handleKeyDown = (e: KeyboardEvent) => {
      // Cmd/Ctrl+Z: Undo
      if ((e.metaKey || e.ctrlKey) && e.key === 'z' && !e.shiftKey) {
        e.preventDefault();
        useSequencerStore.getState().undo();
      }
      // Cmd/Ctrl+Shift+Z: Redo
      if ((e.metaKey || e.ctrlKey) && e.key === 'z' && e.shiftKey) {
        e.preventDefault();
        useSequencerStore.getState().redo();
      }
      // Space: toggle play/stop
      if (!hostMode && e.key === ' ' && e.target === document.body) {
        e.preventDefault();
        const s = useSequencerStore.getState();
        if (s.isPlaying) {
          s.stop();
        } else {
          s.togglePlay();
        }
      }
    };

    window.addEventListener('keydown', handleKeyDown);
    return () => window.removeEventListener('keydown', handleKeyDown);
  }, [hostMode]);

  return (
    <AppShell activeTab={activeTab} onTabChange={setActiveTab}>
      {activeTab === 'performance' && <PerformanceTab />}
      {activeTab === 'edit' && <EditTab />}
      {activeTab === 'settings' && <SettingsTab />}
    </AppShell>
  );
};
