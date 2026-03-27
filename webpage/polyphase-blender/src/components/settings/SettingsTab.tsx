import React from 'react';
import { useMidiStore } from '../../state/midi-store';
import { isJuceHosted } from '../../host/juce-host';
import { SegmentedTabs } from '../shared/SegmentedTabs';

const sectionStyle: React.CSSProperties = {
  border: '1px solid var(--panel-border)',
  borderRadius: 'var(--radius-lg)',
  padding: 'var(--sp-4)',
  background: 'linear-gradient(180deg, rgba(255,255,255,0.055), rgba(255,255,255,0.016))',
  boxShadow: 'var(--shadow-panel)',
};

/**
 * FIL Design System SettingsTab — Technical, minimal, gallery-like.
 * Shows MIDI device list, connection status, browser compatibility.
 */
export const SettingsTab: React.FC = () => {
  const [activePanel, setActivePanel] = React.useState<'routing' | 'runtime' | 'about'>('routing');
  const hostMode = isJuceHosted();
  const { outputs, selectedOutputId, isSupported, selectOutput } = useMidiStore();
  const connectedOutputs = outputs.filter((device) => device.state === 'connected').length;

  return (
    <div style={{ display: 'flex', flexDirection: 'column', gap: 'var(--sp-3)', height: '100%', minHeight: 0 }}>
      <section
        style={{
          ...sectionStyle,
          display: 'grid',
          gridTemplateColumns: 'minmax(0, 1.15fr) minmax(280px, 0.85fr)',
          gap: 'var(--sp-3)',
          flexShrink: 0,
        }}
      >
        <div style={{ display: 'flex', flexDirection: 'column', gap: 'var(--sp-3)' }}>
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
              System Surface
            </div>
            <h2
              style={{
                marginTop: '6px',
                fontFamily: 'var(--font-display)',
                fontSize: 'clamp(1.15rem, 1.35vw, 1.5rem)',
                fontWeight: 'var(--fw-extra-light)' as unknown as number,
                letterSpacing: '0.05em',
                textTransform: 'uppercase',
              }}
            >
              Verify routing, host context, and runtime assumptions.
            </h2>
          </div>

          <p style={{ color: 'var(--text-muted)', maxWidth: '700px', fontSize: 'var(--fs-xs)' }}>
            Confirm host mode, MIDI availability, and active routing.
          </p>
        </div>

        <div
          style={{
            display: 'grid',
            gridTemplateColumns: 'repeat(auto-fit, minmax(140px, 1fr))',
            gap: 'var(--sp-2)',
          }}
        >
          {[
            { label: 'Runtime', value: hostMode ? 'JUCE Host' : 'Browser' },
            { label: 'MIDI API', value: hostMode ? 'Host Managed' : (isSupported ? 'Available' : 'Unavailable') },
            { label: 'Outputs', value: hostMode ? 'DAW Routed' : String(connectedOutputs) },
          ].map((item) => (
            <div
              key={item.label}
              style={{
                border: '1px solid var(--panel-border)',
                borderRadius: 'var(--radius-md)',
                padding: 'var(--sp-2) var(--sp-3)',
                background: 'linear-gradient(180deg, rgba(255,255,255,0.05), rgba(255,255,255,0.018))',
                boxShadow: 'var(--shadow-edge)',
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
                {item.label}
              </div>
              <div style={{ marginTop: '4px', fontSize: 'var(--fs-control)', fontWeight: 600 }}>
                {item.value}
              </div>
            </div>
          ))}
        </div>
      </section>

      <SegmentedTabs
        activeTab={activePanel}
        onChange={(tabId) => setActivePanel(tabId as 'routing' | 'runtime' | 'about')}
        items={[
          { id: 'routing', index: '01', label: 'Routing', hint: 'MIDI output selection' },
          { id: 'runtime', index: '02', label: 'Runtime', hint: 'Host / API diagnostics' },
          { id: 'about', index: '03', label: 'About', hint: 'Behavior / constraints' },
        ]}
      />

      {activePanel === 'runtime' && !hostMode && !isSupported && (
        <div
          style={{
            padding: 'var(--sp-4)',
            border: '1px solid var(--warn)',
            borderRadius: 'var(--radius-lg)',
            background: 'rgba(255, 107, 107, 0.08)',
            boxShadow: 'var(--shadow-panel)',
          }}
        >
          <h3 style={{ fontSize: 'var(--fs-control)', fontWeight: 'var(--fw-bold)' as unknown as number, color: 'var(--warn)', marginBottom: 'var(--sp-2)' }}>
            Web MIDI API Not Available
          </h3>
          <p style={{ fontSize: 'var(--fs-small)', color: 'var(--text-muted)', lineHeight: 1.6 }}>
            Your browser does not support the Web MIDI API. Please use <strong>Chrome</strong>, <strong>Edge</strong>, or <strong>Opera</strong> to access MIDI devices.
            Firefox and Safari are not supported.
          </p>
        </div>
      )}

      {activePanel === 'routing' && (
        <section style={sectionStyle}>
          <h2
            style={{
              fontSize: 'var(--fs-small)',
              fontWeight: 'var(--fw-extra-light)' as unknown as number,
              letterSpacing: 'var(--ls-wide)',
              color: 'var(--text-muted)',
              textTransform: 'uppercase',
              borderBottom: '1px solid var(--panel-border)',
              paddingBottom: 'var(--sp-2)',
              marginBottom: 'var(--sp-3)',
            }}
          >
            MIDI Output Devices
          </h2>

          {hostMode && (
            <p style={{ fontSize: 'var(--fs-small)', color: 'var(--text-muted)' }}>
              The JUCE plugin host manages transport and MIDI routing. Device selection is handled by your DAW.
            </p>
          )}

          {!hostMode && isSupported && outputs.length === 0 && (
            <p style={{ fontSize: 'var(--fs-small)', color: 'var(--text-faint)', fontStyle: 'italic' }}>
              No MIDI output devices detected. Connect a USB MIDI device and it will appear here automatically.
            </p>
          )}

          {!hostMode && (
            <div style={{ display: 'flex', flexDirection: 'column', gap: 'var(--sp-2)' }}>
              {outputs.map((device) => {
                const isSelected = device.id === selectedOutputId;
                const isConnected = device.state === 'connected';
                return (
                  <button
                    key={device.id}
                    onClick={() => selectOutput(device.id)}
                    style={{
                      display: 'flex',
                      alignItems: 'center',
                      justifyContent: 'space-between',
                      padding: 'var(--sp-3) var(--sp-4)',
                      background: isSelected
                        ? 'linear-gradient(180deg, rgba(121,223,177,0.14), rgba(255,255,255,0.02))'
                        : 'linear-gradient(180deg, rgba(255,255,255,0.03), rgba(255,255,255,0.01))',
                      border: `1px solid ${isSelected ? 'rgba(121,223,177,0.6)' : 'var(--panel-border)'}`,
                      borderRadius: 'var(--radius-md)',
                      cursor: 'pointer',
                      transition: `all var(--duration-normal) var(--ease-default)`,
                      textAlign: 'left',
                      boxShadow: 'var(--shadow-edge)',
                    }}
                  >
                    <div>
                      <div style={{ fontSize: 'var(--fs-control)', fontWeight: 'var(--fw-bold)' as unknown as number, color: 'var(--panel-text)' }}>
                        {device.name || 'Unknown Device'}
                      </div>
                      {device.manufacturer && (
                        <div style={{ fontSize: 'var(--fs-xs)', color: 'var(--text-faint)', marginTop: '2px', fontFamily: 'var(--font-mono)' }}>
                          {device.manufacturer}
                        </div>
                      )}
                    </div>
                    <div style={{ display: 'flex', alignItems: 'center', gap: 'var(--sp-2)' }}>
                      <span
                        style={{
                          width: '8px',
                          height: '8px',
                          borderRadius: '50%',
                          background: isConnected ? 'var(--accent)' : 'var(--warn)',
                        }}
                      />
                      <span style={{ fontSize: 'var(--fs-xs)', color: 'var(--text-muted)', fontFamily: 'var(--font-mono)' }}>
                        {isConnected ? 'Connected' : 'Disconnected'}
                      </span>
                      {isSelected && (
                        <span
                          style={{
                            fontSize: '10px',
                            fontWeight: 'var(--fw-bold)' as unknown as number,
                            color: 'var(--accent)',
                            textTransform: 'uppercase',
                            letterSpacing: 'var(--ls-wide)',
                          }}
                        >
                          Active
                        </span>
                      )}
                    </div>
                  </button>
                );
              })}
            </div>
          )}
        </section>
      )}

      {activePanel === 'runtime' && (
        <section style={sectionStyle}>
          <h2
            style={{
              fontSize: 'var(--fs-small)',
              fontWeight: 'var(--fw-extra-light)' as unknown as number,
              letterSpacing: 'var(--ls-wide)',
              color: 'var(--text-muted)',
              textTransform: 'uppercase',
              borderBottom: '1px solid var(--panel-border)',
              paddingBottom: 'var(--sp-2)',
              marginBottom: 'var(--sp-3)',
            }}
          >
            Runtime Diagnostics
          </h2>
          <div style={{ display: 'grid', gridTemplateColumns: 'repeat(auto-fit, minmax(180px, 1fr))', gap: 'var(--sp-3)' }}>
            {[
              { label: 'Runtime', value: hostMode ? 'JUCE Host' : 'Browser' },
              { label: 'MIDI API', value: hostMode ? 'Host Managed' : (isSupported ? 'Available' : 'Unavailable') },
              { label: 'Connected Outputs', value: hostMode ? 'DAW Routed' : String(connectedOutputs) },
            ].map((item) => (
              <div
                key={item.label}
                style={{
                  border: '1px solid var(--panel-border)',
                  borderRadius: 'var(--radius-md)',
                  padding: 'var(--sp-3)',
                  background: 'linear-gradient(180deg, rgba(255,255,255,0.05), rgba(255,255,255,0.018))',
                  boxShadow: 'var(--shadow-edge)',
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
                  {item.label}
                </div>
                <div style={{ marginTop: '4px', fontSize: 'var(--fs-control)', fontWeight: 600 }}>
                  {item.value}
                </div>
              </div>
            ))}
          </div>
        </section>
      )}

      {activePanel === 'about' && (
        <section style={sectionStyle}>
          <h2
            style={{
              fontSize: 'var(--fs-small)',
              fontWeight: 'var(--fw-extra-light)' as unknown as number,
              letterSpacing: 'var(--ls-wide)',
              color: 'var(--text-muted)',
              textTransform: 'uppercase',
              borderBottom: '1px solid var(--panel-border)',
              paddingBottom: 'var(--sp-2)',
              marginBottom: 'var(--sp-3)',
            }}
          >
            About
          </h2>
          <div style={{ fontSize: 'var(--fs-small)', color: 'var(--text-secondary)', lineHeight: 1.8 }}>
            <p>PolyPhase Blender is a polyrhythmic MIDI sequencer with crossfader blending across a paired base and compound cycle.</p>
            <p style={{ marginTop: 'var(--sp-2)' }}>
              {hostMode
                ? 'Inside the JUCE plug-in, MIDI output and transport are managed by the host DAW.'
                : 'Browser mode outputs MIDI only. Connect it to external hardware or a software instrument and let Web MIDI handle scheduling.'}
            </p>
            <p style={{ marginTop: 'var(--sp-2)', fontFamily: 'var(--font-mono)', fontSize: 'var(--fs-xs)', color: 'var(--text-faint)' }}>
              MIDI Channel: 1 (fixed) &middot; Default kit root: C1 (36)
            </p>
          </div>
        </section>
      )}
    </div>
  );
};
