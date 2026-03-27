import React, { useCallback } from 'react';

interface SliderProps {
  value: number;
  min: number;
  max: number;
  step?: number;
  onChange: (value: number) => void;
  label?: string;
  displayValue?: string;
  vertical?: boolean;
  style?: React.CSSProperties;
}

export const Slider: React.FC<SliderProps> = ({
  value,
  min,
  max,
  step = 0.01,
  onChange,
  label,
  displayValue,
  vertical = false,
  style,
}) => {
  const handleChange = useCallback(
    (e: React.ChangeEvent<HTMLInputElement>) => {
      onChange(parseFloat(e.target.value));
    },
    [onChange],
  );

  return (
    <div
      style={{
        display: 'flex',
        flexDirection: vertical ? 'column' : 'row',
        alignItems: 'center',
        gap: 'var(--sp-2)',
        ...style,
      }}
    >
      {label && (
        <span
          style={{
            fontSize: '10px',
            color: 'var(--text-faint)',
            fontFamily: 'var(--font-mono)',
            letterSpacing: 'var(--ls-ultra)',
            textTransform: 'uppercase',
            minWidth: vertical ? 'auto' : '72px',
          }}
        >
          {label}
        </span>
      )}
      <input
        type="range"
        min={min}
        max={max}
        step={step}
        value={value}
        onChange={handleChange}
        style={{
          flex: 1,
          accentColor: 'var(--accent)',
          ...(vertical && {
            writingMode: 'vertical-lr' as const,
            direction: 'rtl' as const,
            height: '100%',
            width: '28px',
          }),
        }}
      />
      {displayValue !== undefined && (
        <span
          style={{
            minWidth: '54px',
            padding: '2px 8px',
            borderRadius: '999px',
            background: 'rgba(255,255,255,0.05)',
            fontSize: '12px',
            fontWeight: 600,
            textAlign: 'right',
            color: 'var(--panel-text)',
            fontVariantNumeric: 'tabular-nums',
          }}
        >
          {displayValue}
        </span>
      )}
    </div>
  );
};
