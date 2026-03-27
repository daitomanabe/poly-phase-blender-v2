declare global {
  interface Window {
    __JUCE__?: {
      backend?: {
        addEventListener: (eventId: string, listener: (payload: unknown) => void) => [string, number];
        removeEventListener: (token: [string, number]) => void;
        emitEvent: (eventId: string, payload: unknown) => void;
      };
      initialisationData?: Record<string, unknown[]>;
    };
  }
}

export interface HostPatternPayload {
  stepCount: 16 | 24;
  laneMasks: number[];
  accentMasks: number[];
}

export interface HostStatePayload {
  params: {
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
    baseGroove: {
      swing: number;
      laybackMs: number;
      humanizeMs: number;
      accent: number;
    };
    compoundGroove: {
      swing: number;
      laybackMs: number;
      humanizeMs: number;
      accent: number;
    };
  };
  pattern: {
    base: HostPatternPayload;
    compound: HostPatternPayload;
  };
  host?: {
    runtime?: string;
    midiManagedByHost?: boolean;
    transportManagedByHost?: boolean;
  };
}

export interface HostTransportPayload {
  isPlaying: boolean;
  bpm: number;
  ppqPosition: number;
  ppqOrigin: number;
  timeSigNumerator: number;
  timeSigDenominator: number;
  baseStepIndex: number;
  compoundStepIndex: number;
  isInternalClock?: boolean;
}

export function isJuceHosted(): boolean {
  return typeof window !== 'undefined'
    && typeof window.__JUCE__?.backend?.emitEvent === 'function';
}

export function emitHostEvent(eventId: string, payload: unknown): void {
  window.__JUCE__?.backend?.emitEvent(eventId, payload);
}

export function addHostEventListener<T>(eventId: string, listener: (payload: T) => void): () => void {
  const backend = window.__JUCE__?.backend;
  if (!backend) {
    return () => {};
  }

  const token = backend.addEventListener(eventId, (payload) => listener(payload as T));
  return () => backend.removeEventListener(token);
}
