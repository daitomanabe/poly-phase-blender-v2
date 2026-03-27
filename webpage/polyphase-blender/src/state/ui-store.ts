import { create } from 'zustand';

export interface UiStore {
  activeTab: 'performance' | 'edit' | 'settings';
  baseStepIndex: number;
  compoundStepIndex: number;

  setActiveTab: (tab: 'performance' | 'edit' | 'settings') => void;
  setPlayheadPositions: (baseStep: number, compoundStep: number) => void;
}

export const useUiStore = create<UiStore>((set) => ({
  activeTab: 'performance',
  baseStepIndex: -1,
  compoundStepIndex: -1,

  setActiveTab: (tab) => set({ activeTab: tab }),
  setPlayheadPositions: (baseStep, compoundStep) =>
    set({ baseStepIndex: baseStep, compoundStepIndex: compoundStep }),
}));
