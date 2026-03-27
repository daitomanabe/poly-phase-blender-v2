import React, { useCallback } from 'react';

interface SelectOption {
  value: string | number;
  label: string;
}

interface SelectProps {
  value: string | number;
  options: SelectOption[];
  onChange: (value: string) => void;
  style?: React.CSSProperties;
}

export const Select: React.FC<SelectProps> = ({ value, options, onChange, style }) => {
  const handleChange = useCallback(
    (e: React.ChangeEvent<HTMLSelectElement>) => {
      onChange(e.target.value);
    },
    [onChange],
  );

  return (
    <select
      value={value}
      onChange={handleChange}
      style={{
        width: '100%',
        minHeight: '34px',
        padding: '0.5rem 2rem 0.5rem 0.8rem',
        background: 'linear-gradient(180deg, rgba(255,255,255,0.06), rgba(255,255,255,0.025))',
        color: 'var(--panel-text)',
        border: '1px solid var(--panel-border)',
        borderRadius: 'var(--radius-md)',
        fontSize: '13px',
        fontWeight: 600,
        letterSpacing: '0.02em',
        cursor: 'pointer',
        appearance: 'none',
        backgroundImage: `url("data:image/svg+xml,%3Csvg xmlns='http://www.w3.org/2000/svg' width='10' height='6'%3E%3Cpath d='M0 0l5 6 5-6z' fill='rgba(255,255,255,0.6)'/%3E%3C/svg%3E")`,
        backgroundRepeat: 'no-repeat',
        backgroundPosition: 'right 12px center',
        boxShadow: 'var(--shadow-edge)',
        ...style,
      }}
    >
      {options.map((opt) => (
        <option key={opt.value} value={opt.value}>
          {opt.label}
        </option>
      ))}
    </select>
  );
};
