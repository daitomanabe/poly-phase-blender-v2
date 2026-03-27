import React from 'react';

interface LabeledPillProps {
  label: string;
  children: React.ReactNode;
  style?: React.CSSProperties;
}

/**
 * FIL Design System LabeledPill — Technical label + content capsule.
 * Matches C++ LabeledPillComponent: bordered container with label prefix.
 */
export const LabeledPill: React.FC<LabeledPillProps> = ({ label, children, style }) => {
  return (
    <div
      style={{
        display: 'flex',
        alignItems: 'stretch',
        border: '1px solid var(--panel-border)',
        borderRadius: 'var(--radius-md)',
        overflow: 'hidden',
        transition: `border-color var(--duration-fast) var(--ease-default)`,
        background: 'linear-gradient(180deg, rgba(255,255,255,0.035), rgba(255,255,255,0.018))',
        boxShadow: 'var(--shadow-edge)',
        ...style,
      }}
    >
      <div
        style={{
          padding: 'var(--sp-1) var(--sp-2)',
          fontSize: '10px',
          fontWeight: 'var(--fw-bold)' as unknown as number,
          color: 'var(--text-faint)',
          background: 'rgba(255,255,255,0.03)',
          borderRight: '1px solid var(--panel-border)',
          whiteSpace: 'nowrap',
          textTransform: 'uppercase',
          letterSpacing: 'var(--ls-ultra)',
          display: 'flex',
          alignItems: 'center',
          fontFamily: 'var(--font-mono)',
        }}
      >
        {label}
      </div>
      <div
        style={{
          flex: 1,
          padding: 'var(--sp-1) var(--sp-2)',
          minWidth: 0,
          display: 'flex',
          alignItems: 'center',
          background: 'linear-gradient(180deg, rgba(255,255,255,0.02), rgba(255,255,255,0.0))',
        }}
      >
        {children}
      </div>
    </div>
  );
};
