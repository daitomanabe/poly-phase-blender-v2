import React, { useCallback } from 'react';
import { DrumStepSequencer } from './DrumStepSequencer';
import { Button } from '../shared/Button';
import { Slider } from '../shared/Slider';
import { Select } from '../shared/Select';
import { LabeledPill } from '../shared/LabeledPill';
import { SegmentedTabs } from '../shared/SegmentedTabs';
import { GENRE_LABELS } from '../../engine/constants';
import { useSequencerStore } from '../../state/sequencer-store';
import { useUiStore } from '../../state/ui-store';
import type { Layer, GrooveParams, LaneMasks } from '../../engine/types';

interface LayerSectionProps {
  layer: Layer;
  title: string;
  subtitle: string;
  pattern: { stepCount: 16 | 24; laneMasks: LaneMasks; accentMasks: LaneMasks };
  groove: GrooveParams;
  playheadStep: number;
  onLaneChange: (lane: number, mask: number, accentMask: number) => void;
  onGrooveChange: (params: Partial<GrooveParams>) => void;
  onClear: () => void;
  onShiftLeft: () => void;
  onShiftRight: () => void;
  onSetStepCount: (count: 16 | 24) => void;
  onGenerate: (genreId: number) => void;
  onPushUndo: () => void;
}

const LayerSection: React.FC<LayerSectionProps> = ({
  layer,
  title,
  subtitle,
  pattern,
  groove,
  playheadStep,
  onLaneChange,
  onGrooveChange,
  onClear,
  onShiftLeft,
  onShiftRight,
  onSetStepCount,
  onGenerate,
  onPushUndo,
}) => {
  const [selectedGenre, setSelectedGenre] = React.useState(0);

  const handleLaneChange = useCallback(
    (lane: number, mask: number, accentMask: number) => {
      onLaneChange(lane, mask, accentMask);
    },
    [onLaneChange],
  );

  const handleGenerate = useCallback(() => {
    onPushUndo();
    onGenerate(selectedGenre + 1);
  }, [onPushUndo, onGenerate, selectedGenre]);

  const accentColor = layer === 'base' ? 'var(--accent)' : 'var(--accent-hot)';

  return (
    <div
      style={{
        display: 'flex',
        flexDirection: 'column',
        gap: 'var(--sp-3)',
        height: '100%',
        minHeight: 0,
        border: '1px solid var(--panel-border)',
        borderRadius: 'var(--radius-lg)',
        padding: 'var(--sp-3)',
        transition: `border-color var(--duration-slow) var(--ease-default)`,
        background: 'linear-gradient(180deg, rgba(255,255,255,0.05), rgba(255,255,255,0.018))',
        boxShadow: 'var(--shadow-panel)',
      }}
    >
      <div style={{ display: 'flex', justifyContent: 'space-between', alignItems: 'flex-start', gap: 'var(--sp-3)', marginBottom: 'var(--sp-3)' }}>
        <div style={{ display: 'flex', flexDirection: 'column', gap: '4px', minWidth: 0 }}>
          <span
            style={{
              fontSize: '10px',
              color: 'var(--text-faint)',
              fontFamily: 'var(--font-mono)',
              letterSpacing: 'var(--ls-ultra)',
              textTransform: 'uppercase',
            }}
          >
            {subtitle}
          </span>
          <h3
            style={{
              fontSize: '18px',
              fontWeight: 'var(--fw-bold)' as unknown as number,
              color: 'var(--panel-text)',
              letterSpacing: '0.03em',
            }}
          >
            {title}
          </h3>
        </div>
        <LabeledPill label="Steps" style={{ borderColor: accentColor }}>
          <Select
            value={String(pattern.stepCount)}
            options={[
              { value: '16', label: '16' },
              { value: '24', label: '24' },
            ]}
            onChange={(v) => { onPushUndo(); onSetStepCount(parseInt(v, 10) as 16 | 24); }}
            style={{ width: '60px' }}
          />
        </LabeledPill>
      </div>

      <div
        style={{
          display: 'flex',
          alignItems: 'center',
          gap: 'var(--sp-2)',
          marginBottom: 'var(--sp-3)',
          fontSize: 'var(--fs-xs)',
          color: 'var(--text-muted)',
        }}
      >
        <span
          style={{
            width: '10px',
            height: '10px',
            borderRadius: '50%',
            background: accentColor,
            boxShadow: `0 0 20px ${layer === 'base' ? 'rgba(121,223,177,0.4)' : 'rgba(255,139,110,0.4)'}`,
          }}
        />
        <span>
          {layer === 'base'
            ? 'Anchor the groove and establish the reference cycle.'
            : 'Push against the base layer with offset phrasing and alternate density.'}
        </span>
      </div>

      <div
        style={{
          display: 'grid',
          gridTemplateColumns: 'minmax(0, 1.7fr) minmax(280px, 0.9fr)',
          gap: 'var(--sp-3)',
          alignItems: 'start',
          flex: 1,
          minHeight: 0,
        }}
      >
        <div
          style={{
            display: 'flex',
            flexDirection: 'column',
            gap: 'var(--sp-3)',
            minHeight: 0,
          }}
        >
          <DrumStepSequencer
            stepCount={pattern.stepCount}
            laneMasks={pattern.laneMasks}
            accentMasks={pattern.accentMasks}
            playheadStep={playheadStep}
            onLaneChange={handleLaneChange}
            onEditGestureStart={onPushUndo}
          />
        </div>

        <div style={{ display: 'grid', gap: 'var(--sp-2)' }}>
          <div
            style={{
              display: 'grid',
              gap: 'var(--sp-2)',
              border: '1px solid var(--panel-border)',
              borderRadius: 'var(--radius-md)',
              padding: 'var(--sp-2)',
              background: 'rgba(255,255,255,0.025)',
            }}
          >
            <Button size="sm" onClick={() => { onPushUndo(); onClear(); }}>Clear</Button>
            <Button size="sm" onClick={() => { onPushUndo(); onShiftLeft(); }}>Shift L</Button>
            <Button size="sm" onClick={() => { onPushUndo(); onShiftRight(); }}>Shift R</Button>
          </div>

          <div
            style={{
              display: 'grid',
              gap: 'var(--sp-2)',
              border: '1px solid var(--panel-border)',
              borderRadius: 'var(--radius-md)',
              padding: 'var(--sp-2)',
              background: 'rgba(255,255,255,0.025)',
            }}
          >
            <div
              style={{
                fontSize: '10px',
                color: 'var(--text-faint)',
                fontFamily: 'var(--font-mono)',
                letterSpacing: 'var(--ls-ultra)',
                textTransform: 'uppercase',
              }}
            >
              Generator
            </div>
            <Select
              value={String(selectedGenre)}
              options={GENRE_LABELS.map((g, i) => ({ value: String(i), label: g }))}
              onChange={(v) => setSelectedGenre(parseInt(v, 10))}
              style={{ width: '100%' }}
            />
            <Button size="sm" variant="accent" onClick={handleGenerate}>Generate</Button>
          </div>

          <div style={{ display: 'grid', gap: 'var(--sp-2)' }}>
            <LabeledPill label="Swing">
              <Slider value={groove.swing} min={0} max={1} step={0.01} onChange={(v) => onGrooveChange({ swing: v })} displayValue={groove.swing.toFixed(2)} />
            </LabeledPill>
            <LabeledPill label="Layback">
              <Slider value={groove.laybackMs} min={0} max={60} step={0.1} onChange={(v) => onGrooveChange({ laybackMs: v })} displayValue={`${groove.laybackMs.toFixed(1)}ms`} />
            </LabeledPill>
            <LabeledPill label="Humanize">
              <Slider value={groove.humanizeMs} min={0} max={40} step={0.1} onChange={(v) => onGrooveChange({ humanizeMs: v })} displayValue={`${groove.humanizeMs.toFixed(1)}ms`} />
            </LabeledPill>
            <LabeledPill label="Accent">
              <Slider value={groove.accent} min={0} max={1} step={0.01} onChange={(v) => onGrooveChange({ accent: v })} displayValue={groove.accent.toFixed(2)} />
            </LabeledPill>
          </div>
        </div>
      </div>
    </div>
  );
};

export const EditTab: React.FC = () => {
  const [activePanel, setActivePanel] = React.useState<'workflow' | 'base' | 'compound'>('base');
  const store = useSequencerStore();
  const { baseStepIndex, compoundStepIndex } = useUiStore();

  const handleBaseLaneChange = useCallback(
    (lane: number, mask: number, accentMask: number) => {
      store.setLaneMask('base', lane, mask);
      store.setLaneAccentMask('base', lane, accentMask);
    },
    [store],
  );

  const handleCompoundLaneChange = useCallback(
    (lane: number, mask: number, accentMask: number) => {
      store.setLaneMask('compound', lane, mask);
      store.setLaneAccentMask('compound', lane, accentMask);
    },
    [store],
  );

  return (
    <div style={{ display: 'flex', flexDirection: 'column', gap: 'var(--sp-3)', height: '100%', minHeight: 0 }}>
      <div
        style={{
          display: 'grid',
          gridTemplateColumns: 'minmax(0, 1.3fr) minmax(280px, 0.7fr)',
          gap: 'var(--sp-3)',
          flexShrink: 0,
        }}
      >
        <div
          style={{
            border: '1px solid var(--panel-border)',
            borderRadius: 'var(--radius-lg)',
            padding: 'var(--sp-3)',
            background: 'linear-gradient(180deg, rgba(255,255,255,0.06), rgba(255,255,255,0.015))',
            boxShadow: 'var(--shadow-panel)',
          }}
        >
          <div
            style={{
              fontSize: '10px',
              color: 'var(--text-faint)',
              fontFamily: 'var(--font-mono)',
              letterSpacing: 'var(--ls-ultra)',
              textTransform: 'uppercase',
            }}
          >
            Sequence Studio
          </div>
          <h2
            style={{
              marginTop: '6px',
              fontFamily: 'var(--font-display)',
              fontSize: 'clamp(1.1rem, 1.35vw, 1.5rem)',
              fontWeight: 'var(--fw-extra-light)' as unknown as number,
              letterSpacing: '0.05em',
              textTransform: 'uppercase',
            }}
          >
            Build the base and compound cycles side by side.
          </h2>
          <p style={{ marginTop: '6px', maxWidth: '720px', color: 'var(--text-muted)', fontSize: 'var(--fs-xs)' }}>
            Left click cycles off → on → accent. Control-click or right click clears.
          </p>
        </div>

        <div
          style={{
            border: '1px solid var(--panel-border)',
            borderRadius: 'var(--radius-lg)',
            padding: 'var(--sp-3)',
            background: 'linear-gradient(180deg, rgba(255,255,255,0.035), rgba(255,255,255,0.012))',
            boxShadow: 'var(--shadow-panel)',
            display: 'flex',
            flexDirection: 'column',
            gap: 'var(--sp-3)',
          }}
        >
          <div
            style={{
              fontSize: '10px',
              color: 'var(--text-faint)',
              fontFamily: 'var(--font-mono)',
              letterSpacing: 'var(--ls-ultra)',
              textTransform: 'uppercase',
            }}
          >
            Edit Actions
          </div>
          <div style={{ display: 'flex', gap: 'var(--sp-2)', flexWrap: 'wrap' }}>
            <Button size="sm" onClick={store.undo}>Undo</Button>
            <Button size="sm" onClick={store.redo}>Redo</Button>
            <Button size="sm" onClick={() => store.copyLayerToOther('base')}>Base &rarr; Compound</Button>
            <Button size="sm" onClick={() => store.copyLayerToOther('compound')}>Compound &rarr; Base</Button>
          </div>
          <p style={{ color: 'var(--text-faint)', fontSize: 'var(--fs-xs)' }}>
            Keep the base layer stable, then copy or mutate it into the compound layer when exploring more aggressive ratios.
          </p>
        </div>
      </div>

      <SegmentedTabs
        activeTab={activePanel}
        onChange={(tabId) => setActivePanel(tabId as 'workflow' | 'base' | 'compound')}
        items={[
          { id: 'workflow', index: '01', label: 'Workflow', hint: 'Copy / mutate / guide' },
          { id: 'base', index: '02', label: 'Base Layer', hint: 'Primary cycle editor' },
          { id: 'compound', index: '03', label: 'Compound Layer', hint: 'Counter cycle editor' },
        ]}
      />

      {activePanel === 'workflow' && (
        <div
          style={{
            display: 'grid',
            gridTemplateColumns: 'minmax(0, 1fr) minmax(320px, 0.8fr)',
            gap: 'var(--sp-3)',
            minHeight: 0,
          }}
        >
          <div
            style={{
              border: '1px solid var(--panel-border)',
              borderRadius: 'var(--radius-lg)',
              padding: 'var(--sp-3)',
              background: 'linear-gradient(180deg, rgba(255,255,255,0.05), rgba(255,255,255,0.015))',
              boxShadow: 'var(--shadow-panel)',
              display: 'flex',
              flexDirection: 'column',
              gap: 'var(--sp-3)',
            }}
          >
            <div
              style={{
                fontSize: '10px',
                color: 'var(--text-faint)',
                fontFamily: 'var(--font-mono)',
                letterSpacing: 'var(--ls-ultra)',
                textTransform: 'uppercase',
              }}
            >
              Editing Workflow
            </div>
            <h3 style={{ fontSize: '18px', letterSpacing: '0.03em' }}>
              Build stable first, then destabilize with the compound layer.
            </h3>
            <p style={{ color: 'var(--text-muted)' }}>
              Start with the base cycle as the reference groove. When the base layer feels grounded, copy it to compound and offset accents, swing, or step count to create the push-pull relationship.
            </p>
            <p style={{ color: 'var(--text-faint)', fontSize: 'var(--fs-small)' }}>
              Editing gestures: left click cycles off → on → accent. Control-click or right click clears a step. Use the genre generator to seed a lane map, then refine the lane accents manually.
            </p>
          </div>

          <div
            style={{
              border: '1px solid var(--panel-border)',
              borderRadius: 'var(--radius-lg)',
              padding: 'var(--sp-3)',
              background: 'linear-gradient(180deg, rgba(255,255,255,0.035), rgba(255,255,255,0.012))',
              boxShadow: 'var(--shadow-panel)',
              display: 'flex',
              flexDirection: 'column',
              gap: 'var(--sp-3)',
            }}
          >
            <div
              style={{
                fontSize: '10px',
                color: 'var(--text-faint)',
                fontFamily: 'var(--font-mono)',
                letterSpacing: 'var(--ls-ultra)',
                textTransform: 'uppercase',
              }}
            >
              Layer Status
            </div>
            <LabeledPill label="Base Steps">
              <span style={{ fontSize: '13px', fontWeight: 600 }}>{store.pattern.base.stepCount}</span>
            </LabeledPill>
            <LabeledPill label="Compound Steps">
              <span style={{ fontSize: '13px', fontWeight: 600 }}>{store.pattern.compound.stepCount}</span>
            </LabeledPill>
            <LabeledPill label="Playheads">
              <span style={{ fontSize: '13px', fontWeight: 600 }}>
                Base {baseStepIndex >= 0 ? baseStepIndex + 1 : '--'} / Compound {compoundStepIndex >= 0 ? compoundStepIndex + 1 : '--'}
              </span>
            </LabeledPill>
          </div>
        </div>
      )}

      {activePanel === 'base' && (
        <LayerSection
          layer="base"
          title="Base Pattern"
          subtitle="Primary cycle"
          pattern={store.pattern.base}
          groove={store.baseGroove}
          playheadStep={baseStepIndex}
          onLaneChange={handleBaseLaneChange}
          onGrooveChange={(p) => store.setBaseGroove({ ...store.baseGroove, ...p })}
          onClear={() => store.clearPattern('base')}
          onShiftLeft={() => store.shiftPatternLeft('base')}
          onShiftRight={() => store.shiftPatternRight('base')}
          onSetStepCount={(c) => store.setStepCount('base', c)}
          onGenerate={(g) => store.setPatternFromGenre('base', g)}
          onPushUndo={store.pushUndo}
        />
      )}

      {activePanel === 'compound' && (
        <LayerSection
          layer="compound"
          title="Compound Pattern"
          subtitle="Counter cycle"
          pattern={store.pattern.compound}
          groove={store.compoundGroove}
          playheadStep={compoundStepIndex}
          onLaneChange={handleCompoundLaneChange}
          onGrooveChange={(p) => store.setCompoundGroove({ ...store.compoundGroove, ...p })}
          onClear={() => store.clearPattern('compound')}
          onShiftLeft={() => store.shiftPatternLeft('compound')}
          onShiftRight={() => store.shiftPatternRight('compound')}
          onSetStepCount={(c) => store.setStepCount('compound', c)}
          onGenerate={(g) => store.setPatternFromGenre('compound', g)}
          onPushUndo={store.pushUndo}
        />
      )}
    </div>
  );
};
