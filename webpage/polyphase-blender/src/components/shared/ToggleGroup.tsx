import React, { useCallback } from 'react';

interface ToggleGroupProps {
  options: string[];
  value: string;
  onChange: (value: string) => void;
  style?: React.CSSProperties;
}

export const ToggleGroup: React.FC<ToggleGroupProps> = ({ options, value, onChange, style }) => {
  return (
    <div
      style={{
        display: 'flex',
        border: '1px solid var(--panel-border)',
        borderRadius: 'var(--radius-md)',
        overflow: 'hidden',
        background: 'linear-gradient(180deg, rgba(255,255,255,0.03), rgba(255,255,255,0.015))',
        boxShadow: 'var(--shadow-edge)',
        ...style,
      }}
    >
      {options.map((opt) => (
        <ToggleButton key={opt} label={opt} isActive={value === opt} onClick={() => onChange(opt)} />
      ))}
    </div>
  );
};

const ToggleButton: React.FC<{ label: string; isActive: boolean; onClick: () => void }> = ({
  label,
  isActive,
  onClick,
}) => {
  const handleClick = useCallback(() => onClick(), [onClick]);
  return (
    <button
      onClick={handleClick}
      style={{
        padding: '0.55rem 0.9rem',
        fontSize: '13px',
        fontWeight: 600,
        background: isActive
          ? 'linear-gradient(180deg, rgba(121,223,177,0.9), rgba(121,223,177,0.76))'
          : 'transparent',
        color: isActive ? 'var(--canvas-bg)' : 'var(--panel-text)',
        border: 'none',
        borderRight: '1px solid var(--panel-border)',
        cursor: 'pointer',
        transition: 'all 0.15s',
        letterSpacing: '0.02em',
        flex: 1,
      }}
    >
      {label}
    </button>
  );
};
