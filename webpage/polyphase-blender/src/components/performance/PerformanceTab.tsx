import React, { useCallback } from 'react';
import { Button } from '../shared/Button';
import { Slider } from '../shared/Slider';
import { Select } from '../shared/Select';
import { ToggleGroup } from '../shared/ToggleGroup';
import { LabeledPill } from '../shared/LabeledPill';
import { SegmentedTabs } from '../shared/SegmentedTabs';
import { ConcentricRings } from './ConcentricRings';
import { RATIO_PRESETS, noteNumberToName } from '../../engine/constants';
import { getSelectedRatio } from '../../engine/ratio';
import { useSequencerStore } from '../../state/sequencer-store';
import { useMidiStore } from '../../state/midi-store';
import { useUiStore } from '../../state/ui-store';
import { isJuceHosted } from '../../host/juce-host';

const sectionStyle: React.CSSProperties = {
  border: '1px solid var(--panel-border)',
  borderRadius: 'var(--radius-lg)',
  padding: 'var(--sp-4)',
  background: 'linear-gradient(180deg, rgba(255,255,255,0.06), rgba(255,255,255,0.016))',
  boxShadow: 'var(--shadow-panel)',
};

const metricStyle: React.CSSProperties = {
  border: '1px solid var(--panel-border)',
  borderRadius: 'var(--radius-md)',
  padding: 'var(--sp-2) var(--sp-3)',
  background: 'linear-gradient(180deg, rgba(255,255,255,0.05), rgba(255,255,255,0.018))',
  boxShadow: 'var(--shadow-edge)',
};

export const PerformanceTab: React.FC = () => {
  const [activePanel, setActivePanel] = React.useState<'motion' | 'blend' | 'output'>('motion');
  const hostMode = isJuceHosted();
  const {
    isPlaying, bpm, mode, ratioPresetIndex, customRatioNumerator, customRatioDenominator,
    loopControl, crossfaderX, density, kitRootNote, outputVelocity, gate, seed,
    togglePlay, stop, setBpm, setMode, setRatioPreset, setCustomRatio,
    setLoopControl, setCrossfaderX, setDensity, setKitRootNote, setOutputVelocity,
    setGate, setSeed, randomizeSeed,
  } = useSequencerStore();

  const { baseStepIndex, compoundStepIndex } = useUiStore();
  const { outputs, selectedOutputId, selectOutput, isSupported } = useMidiStore();

  const ratio = getSelectedRatio(ratioPresetIndex, customRatioNumerator, customRatioDenominator);

  const pattern = useSequencerStore((s) => s.pattern);
  const baseStepCount = pattern.base.stepCount;
  const compoundStepCount = pattern.compound.stepCount;
  const basePhase = baseStepIndex >= 0 ? baseStepIndex / baseStepCount : 0;
  const compoundPhase = compoundStepIndex >= 0 ? compoundStepIndex / compoundStepCount : 0;

  const ratioOptions = [
    ...RATIO_PRESETS.map((r, i) => ({ value: String(i), label: r.label })),
    { value: '7', label: 'Custom' },
  ];

  const midiOutputOptions = outputs
    .filter((o) => o.state === 'connected')
    .map((o) => ({ value: o.id, label: o.name }));
  const selectedMidiName = outputs.find((o) => o.id === selectedOutputId)?.name;
  const hasMidi = isSupported && selectedOutputId !== null;
  const routeLabel = hostMode
    ? 'Host-routed MIDI'
    : hasMidi
      ? (selectedMidiName ?? 'Connected Output')
      : 'No Output';
  const transportLabel = hostMode
    ? (isPlaying ? 'Following DAW' : 'Waiting for DAW')
    : (isPlaying ? 'Internal Transport' : 'Stopped');
  const ratioLabel = ratioPresetIndex === 7
    ? `${customRatioNumerator}:${customRatioDenominator}`
    : RATIO_PRESETS[ratioPresetIndex]?.label ?? '1:1';

  const handleMidiOutputChange = useCallback((v: string) => selectOutput(v), [selectOutput]);
  const handleModeChange = useCallback(
    (v: string) => setMode(v === 'Phase' ? 'phase' : 'sync'),
    [setMode],
  );
  const handleLoopChange = useCallback(
    (v: string) => setLoopControl(v === 'Mutual Reset' ? 'mutual-reset' : 'independent'),
    [setLoopControl],
  );
  const handleRatioChange = useCallback((v: string) => setRatioPreset(parseInt(v, 10)), [setRatioPreset]);

  return (
    <div style={{ display: 'flex', flexDirection: 'column', gap: 'var(--sp-3)', height: '100%', minHeight: 0 }}>
      <div
        style={{
          display: 'grid',
          gridTemplateColumns: 'minmax(0, 1.15fr) minmax(340px, 0.85fr)',
          gap: 'var(--sp-3)',
          flexShrink: 0,
        }}
      >
        <section style={{ ...sectionStyle, display: 'flex', flexDirection: 'column', gap: 'var(--sp-4)' }}>
          <div style={{ display: 'flex', flexDirection: 'column', gap: '6px' }}>
            <span
              style={{
                fontSize: '10px',
                color: 'var(--text-faint)',
                fontFamily: 'var(--font-mono)',
                letterSpacing: 'var(--ls-ultra)',
                textTransform: 'uppercase',
              }}
            >
              Performance Deck
            </span>
            <h2
              style={{
                fontFamily: 'var(--font-display)',
                fontSize: 'clamp(1.2rem, 1.4vw, 1.7rem)',
                fontWeight: 'var(--fw-extra-light)' as unknown as number,
                letterSpacing: '0.05em',
                textTransform: 'uppercase',
                lineHeight: 0.98,
              }}
            >
              Shape the transport, blend, and rhythmic tension in one pass.
            </h2>
            <p style={{ maxWidth: '720px', color: 'var(--text-muted)', fontSize: 'var(--fs-xs)' }}>
              Live surface for transport, orbit, and blend.
            </p>
          </div>

          <div
            style={{
              display: 'grid',
              gridTemplateColumns: 'repeat(auto-fit, minmax(132px, 1fr))',
              gap: 'var(--sp-2)',
            }}
          >
            {[
              { label: 'Route', value: routeLabel },
              { label: 'Transport', value: transportLabel },
              { label: 'Ratio', value: ratioLabel },
              { label: 'Tempo', value: `${bpm.toFixed(1)} BPM` },
            ].map((item) => (
              <div key={item.label} style={metricStyle}>
                <div
                  style={{
                    fontSize: '10px',
                    color: 'var(--text-faint)',
                    fontFamily: 'var(--font-mono)',
                    letterSpacing: 'var(--ls-ultra)',
                    textTransform: 'uppercase',
                  }}
                >
                  {item.label}
                </div>
                <div style={{ marginTop: '4px', fontSize: 'var(--fs-control)', fontWeight: 600 }}>
                  {item.value}
                </div>
              </div>
            ))}
          </div>

          <div style={{ display: 'flex', gap: 'var(--sp-2)', flexWrap: 'wrap', alignItems: 'center' }}>
            {hostMode ? (
              <>
                <LabeledPill label="Transport">
                  <span style={{ fontSize: '13px', fontWeight: 600 }}>
                    {isPlaying ? 'Following Host Playback' : 'Waiting for Host Playback'}
                  </span>
                </LabeledPill>
                <LabeledPill label="Tempo">
                  <span style={{ fontSize: '13px', fontWeight: 600 }}>{bpm.toFixed(1)} BPM</span>
                </LabeledPill>
              </>
            ) : (
              <>
                <Button
                  variant="accent"
                  active={isPlaying}
                  onClick={isPlaying ? stop : togglePlay}
                  style={{ minWidth: '144px' }}
                >
                  {isPlaying ? 'Stop' : 'Play'}
                </Button>
                <LabeledPill label="BPM" style={{ flex: '1 1 260px' }}>
                  <Slider value={bpm} min={20} max={300} step={1} onChange={setBpm} displayValue={String(Math.round(bpm))} />
                </LabeledPill>
              </>
            )}
          </div>
        </section>

        <section style={{ ...sectionStyle, display: 'flex', flexDirection: 'column', gap: 'var(--sp-3)' }}>
          <div>
            <div
              style={{
                fontSize: '10px',
                color: 'var(--text-faint)',
                fontFamily: 'var(--font-mono)',
                letterSpacing: 'var(--ls-ultra)',
                textTransform: 'uppercase',
              }}
            >
              Orbit Monitor
            </div>
            <h3 style={{ marginTop: '6px', fontSize: '18px', letterSpacing: '0.03em' }}>
              Base and compound phase relationship
            </h3>
          </div>

          <ConcentricRings
            basePhase={basePhase}
            compoundPhase={compoundPhase}
            ratio={ratio}
            isPlaying={isPlaying}
            mode={mode}
            loopControl={loopControl}
          />
        </section>
      </div>

      <div style={{ display: 'grid', gap: 'var(--sp-3)', flexShrink: 0 }}>
        <SegmentedTabs
          activeTab={activePanel}
          onChange={(tabId) => setActivePanel(tabId as 'motion' | 'blend' | 'output')}
          items={[
            { id: 'motion', index: '01', label: 'Motion', hint: 'Mode / ratio / loop' },
            { id: 'blend', index: '02', label: 'Blend', hint: 'Crossfader / density' },
            { id: 'output', index: '03', label: 'Output', hint: 'Routing / articulation' },
          ]}
        />
      </div>

      {activePanel === 'motion' && (
        <section style={{ ...sectionStyle, display: 'flex', flexDirection: 'column', gap: 'var(--sp-3)' }}>
          <div>
            <div
              style={{
                fontSize: '10px',
                color: 'var(--text-faint)',
                fontFamily: 'var(--font-mono)',
                letterSpacing: 'var(--ls-ultra)',
                textTransform: 'uppercase',
              }}
            >
              Motion Controls
            </div>
            <h3 style={{ marginTop: '6px', fontSize: '18px', letterSpacing: '0.03em' }}>
              Sync model and loop behavior
            </h3>
          </div>

          <LabeledPill label="Mode">
            <ToggleGroup options={['Sync', 'Phase']} value={mode === 'phase' ? 'Phase' : 'Sync'} onChange={handleModeChange} />
          </LabeledPill>

          <LabeledPill label="Ratio">
            <Select value={String(ratioPresetIndex)} options={ratioOptions} onChange={handleRatioChange} style={{ maxWidth: '180px' }} />
          </LabeledPill>

          {ratioPresetIndex === 7 && (
            <LabeledPill label="Custom">
              <div style={{ display: 'flex', alignItems: 'center', gap: '6px' }}>
                <input
                  type="number" min={1} max={16} value={customRatioNumerator}
                  onChange={(e) => setCustomRatio(parseInt(e.target.value, 10) || 1, customRatioDenominator)}
                  style={{ width: '58px', textAlign: 'center' }}
                />
                <span style={{ color: 'var(--text-faint)' }}>:</span>
                <input
                  type="number" min={1} max={16} value={customRatioDenominator}
                  onChange={(e) => setCustomRatio(customRatioNumerator, parseInt(e.target.value, 10) || 1)}
                  style={{ width: '58px', textAlign: 'center' }}
                />
              </div>
            </LabeledPill>
          )}

          <LabeledPill label="Loop">
            <ToggleGroup
              options={['Independent', 'Mutual Reset']}
              value={loopControl === 'mutual-reset' ? 'Mutual Reset' : 'Independent'}
              onChange={handleLoopChange}
            />
          </LabeledPill>
        </section>
      )}

      {activePanel === 'blend' && (
        <section style={{ ...sectionStyle, display: 'flex', flexDirection: 'column', gap: 'var(--sp-3)' }}>
          <div>
            <div
              style={{
                fontSize: '10px',
                color: 'var(--text-faint)',
                fontFamily: 'var(--font-mono)',
                letterSpacing: 'var(--ls-ultra)',
                textTransform: 'uppercase',
              }}
            >
              Blend Deck
            </div>
            <h3 style={{ marginTop: '6px', fontSize: '18px', letterSpacing: '0.03em' }}>
              Bias the active layer and event density
            </h3>
          </div>

          <div>
            <div style={{ display: 'flex', justifyContent: 'space-between', alignItems: 'center', marginBottom: '8px' }}>
              <span style={{ fontSize: '12px', color: 'var(--text-muted)' }}>Crossfader X (Base &harr; Compound)</span>
              <span style={{ fontSize: '12px', color: 'var(--panel-text)', fontWeight: 600 }}>{crossfaderX.toFixed(2)}</span>
            </div>
            <Slider value={crossfaderX} min={0} max={1} step={0.01} onChange={setCrossfaderX} />
            <div style={{ display: 'flex', justifyContent: 'space-between', fontSize: '11px', color: 'var(--text-faint)', marginTop: '4px' }}>
              <span>Base</span>
              <span>Compound</span>
            </div>
          </div>

          <div>
            <div style={{ display: 'flex', justifyContent: 'space-between', alignItems: 'center', marginBottom: '8px' }}>
              <span style={{ fontSize: '12px', color: 'var(--text-muted)' }}>Density</span>
              <span style={{ fontSize: '12px', color: 'var(--panel-text)', fontWeight: 600 }}>{density.toFixed(2)}</span>
            </div>
            <Slider value={density} min={0} max={1} step={0.01} onChange={setDensity} />
          </div>
        </section>
      )}

      {activePanel === 'output' && (
        <section style={{ ...sectionStyle, display: 'flex', flexDirection: 'column', gap: 'var(--sp-3)' }}>
        <div>
          <div
            style={{
              fontSize: '10px',
              color: 'var(--text-faint)',
              fontFamily: 'var(--font-mono)',
              letterSpacing: 'var(--ls-ultra)',
              textTransform: 'uppercase',
            }}
          >
            Output Map
          </div>
          <h3 style={{ marginTop: '6px', fontSize: '18px', letterSpacing: '0.03em' }}>
            Drum routing and phrase articulation
          </h3>
        </div>

        <div style={{ display: 'grid', gridTemplateColumns: 'repeat(auto-fit, minmax(260px, 1fr))', gap: 'var(--sp-3)' }}>
          <LabeledPill label="MIDI Out">
            {hostMode ? (
              <span style={{ fontSize: '13px', color: 'var(--text-muted)' }}>Host-managed routing</span>
            ) : !isSupported ? (
              <span style={{ fontSize: '13px', color: 'var(--warn)' }}>Web MIDI not supported</span>
            ) : midiOutputOptions.length === 0 ? (
              <span style={{ fontSize: '13px', color: 'var(--text-faint)', fontStyle: 'italic' }}>No connected output devices</span>
            ) : (
              <Select value={selectedOutputId ?? ''} options={midiOutputOptions} onChange={handleMidiOutputChange} />
            )}
          </LabeledPill>

          <LabeledPill label="Kit Root">
            <div style={{ display: 'flex', alignItems: 'center', gap: '8px', width: '100%' }}>
              <Slider value={kitRootNote} min={0} max={127} step={1} onChange={setKitRootNote} displayValue={String(kitRootNote)} style={{ flex: 1 }} />
              <span style={{ fontSize: '12px', color: 'var(--text-muted)', minWidth: '36px' }}>
                {noteNumberToName(kitRootNote)}
              </span>
            </div>
          </LabeledPill>

          <LabeledPill label="Velocity">
            <Slider value={outputVelocity} min={1} max={127} step={1} onChange={setOutputVelocity} displayValue={String(outputVelocity)} style={{ width: '100%' }} />
          </LabeledPill>

          <LabeledPill label="Gate">
            <Slider value={gate} min={0.05} max={1} step={0.01} onChange={setGate} displayValue={`${Math.round(gate * 100)}%`} style={{ width: '100%' }} />
          </LabeledPill>

          <LabeledPill label="Seed" style={{ gridColumn: '1 / -1' }}>
            <div style={{ display: 'flex', alignItems: 'center', gap: '8px', width: '100%' }}>
              <Slider value={seed} min={0} max={2147483647} step={1} onChange={setSeed} displayValue={String(seed)} style={{ flex: 1 }} />
              <Button variant="warn" onClick={randomizeSeed} style={{ minWidth: '104px' }}>
                Reseed
              </Button>
            </div>
          </LabeledPill>
        </div>
      </section>
      )}
    </div>
  );
};
