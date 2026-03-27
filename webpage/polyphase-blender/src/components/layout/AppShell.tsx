import React from 'react';
import { TabBar } from './TabBar';
import { isJuceHosted } from '../../host/juce-host';

type TabId = 'performance' | 'edit' | 'settings';

interface AppShellProps {
  activeTab: TabId;
  onTabChange: (tab: TabId) => void;
  children: React.ReactNode;
}

/**
 * FIL Design System AppShell — Architectural, dark, gallery-like.
 * Fixed header with mix-blend-mode aesthetic, content area with ample negative space.
 */
export const AppShell: React.FC<AppShellProps> = ({ activeTab, onTabChange, children }) => {
  const hostMode = isJuceHosted();
  const activeLabel = activeTab === 'performance'
    ? 'Transport'
    : activeTab === 'edit'
      ? 'Sequence Studio'
      : 'System';

  return (
    <div
      style={{
        display: 'flex',
        flexDirection: 'column',
        height: '100%',
        position: 'relative',
        overflow: 'hidden',
        background:
          'radial-gradient(circle at top left, rgba(121,223,177,0.10), transparent 26%),'
          + 'linear-gradient(180deg, rgba(255,255,255,0.02), rgba(255,255,255,0.0) 30%),'
          + 'var(--canvas-bg)',
      }}
    >
      <div
        style={{
          position: 'absolute',
          inset: 0,
          pointerEvents: 'none',
          backgroundImage:
            'linear-gradient(rgba(255,255,255,0.05) 1px, transparent 1px),'
            + 'linear-gradient(90deg, rgba(255,255,255,0.05) 1px, transparent 1px)',
          backgroundSize: '120px 120px',
          opacity: 0.08,
          maskImage: 'linear-gradient(180deg, rgba(0,0,0,0.85), transparent 75%)',
        }}
      />

      <header
        style={{
          display: 'flex',
          alignItems: 'center',
          justifyContent: 'space-between',
          gap: 'var(--sp-3)',
          padding: 'var(--sp-3) var(--sp-4) var(--sp-2)',
          borderBottom: '1px solid var(--panel-border)',
          flexShrink: 0,
          background: 'linear-gradient(180deg, rgba(255,255,255,0.05), rgba(255,255,255,0.01))',
          backdropFilter: 'blur(18px)',
        }}
      >
        <div style={{ display: 'flex', flexDirection: 'column', gap: '2px', minWidth: 0 }}>
          <span
            style={{
              fontSize: 'var(--fs-micro)',
              fontFamily: 'var(--font-mono)',
              letterSpacing: 'var(--ls-ultra)',
              textTransform: 'uppercase',
              color: 'var(--text-faint)',
            }}
          >
            JUCE Plug-In Surface
          </span>
          <h1
            style={{
              fontFamily: 'var(--font-display)',
              fontSize: 'clamp(1.35rem, 1.6vw, 2rem)',
              fontWeight: 'var(--fw-extra-light)' as unknown as number,
              letterSpacing: '0.08em',
              color: 'var(--panel-text)',
              lineHeight: 0.92,
              textTransform: 'uppercase',
            }}
          >
            PolyPhase Blender
          </h1>
        </div>

        <div style={{ display: 'flex', gap: 'var(--sp-2)', flexWrap: 'wrap', justifyContent: 'flex-end' }}>
          {[
            { label: 'Runtime', value: hostMode ? 'JUCE Host' : 'Browser' },
            { label: 'View', value: activeLabel },
            { label: 'Surface', value: 'WebUI v0.1' },
          ].map((item) => (
            <div
              key={item.label}
              style={{
                minWidth: '112px',
                padding: '6px var(--sp-2)',
                border: '1px solid var(--panel-border)',
                borderRadius: 'var(--radius-md)',
                background: 'linear-gradient(180deg, rgba(255,255,255,0.06), rgba(255,255,255,0.02))',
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
              <div
                style={{
                  marginTop: '2px',
                  fontSize: '12px',
                  fontWeight: 'var(--fw-bold)' as unknown as number,
                  color: 'var(--panel-text)',
                }}
              >
                {item.value}
              </div>
            </div>
          ))}
        </div>
      </header>

      <div
        style={{
          padding: 'var(--sp-2) var(--sp-4) var(--sp-2)',
          borderBottom: '1px solid rgba(255,255,255,0.05)',
          flexShrink: 0,
        }}
      >
        <TabBar activeTab={activeTab} onTabChange={onTabChange} />
      </div>

      <main
        style={{
          flex: 1,
          overflow: 'hidden',
          padding: 'var(--sp-3) var(--sp-4) var(--sp-4)',
          minHeight: 0,
        }}
      >
        <div
          style={{
            maxWidth: 'var(--max-width)',
            margin: '0 auto',
            height: '100%',
            minHeight: 0,
          }}
        >
          {children}
        </div>
      </main>
    </div>
  );
};
