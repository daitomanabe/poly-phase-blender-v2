import React from 'react';

interface ButtonProps extends React.ButtonHTMLAttributes<HTMLButtonElement> {
  variant?: 'default' | 'accent' | 'warn' | 'ghost';
  size?: 'sm' | 'md';
  active?: boolean;
}

/**
 * FIL Design System Button — Technical, rectangular, subtle radius.
 * States: default → hover (border-white, bg #222, translateY -2px) → active → disabled.
 */
export const Button: React.FC<ButtonProps> = ({
  variant = 'default',
  size = 'md',
  active = false,
  style,
  disabled,
  children,
  onMouseEnter,
  onMouseLeave,
  ...rest
}) => {
  const [hovered, setHovered] = React.useState(false);

  const accentColor = variant === 'warn' ? 'var(--warn)' : 'var(--accent)';
  const isAccented = variant === 'accent' || variant === 'warn';
  const isGhost = variant === 'ghost';

  const baseBg = isGhost
    ? 'transparent'
    : active && isAccented
      ? `linear-gradient(180deg, ${accentColor}36, rgba(255,255,255,0.03))`
      : 'linear-gradient(180deg, rgba(255,255,255,0.06), rgba(255,255,255,0.03))';

  const hoverBg = isGhost
    ? 'rgba(255,255,255,0.05)'
    : 'linear-gradient(180deg, rgba(255,255,255,0.12), rgba(255,255,255,0.05))';

  const baseBorder = isGhost
    ? 'transparent'
    : active
      ? accentColor
      : 'var(--panel-border)';

  const hoverBorder = isGhost
    ? 'var(--panel-border)'
    : 'var(--panel-text)';

  return (
    <button
      style={{
        display: 'inline-flex',
        alignItems: 'center',
        justifyContent: 'center',
        gap: 'var(--sp-2)',
        padding: size === 'sm' ? 'var(--sp-1) var(--sp-2)' : 'var(--sp-2) var(--sp-4)',
        background: hovered && !disabled ? hoverBg : baseBg,
        color: 'var(--panel-text)',
        border: `1px solid ${hovered && !disabled ? hoverBorder : baseBorder}`,
        borderRadius: 'var(--radius-md)',
        fontWeight: 'var(--fw-bold)' as unknown as number,
        fontSize: size === 'sm' ? 'var(--fs-xs)' : 'var(--fs-control)',
        letterSpacing: '0.03em',
        textTransform: 'uppercase',
        transition: `all var(--duration-normal) var(--ease-default)`,
        cursor: disabled ? 'not-allowed' : 'pointer',
        whiteSpace: 'nowrap',
        transform: hovered && !disabled ? 'translateY(-1px)' : 'none',
        opacity: disabled ? 0.5 : 1,
        boxShadow: isGhost ? 'none' : 'var(--shadow-edge)',
        ...style,
      }}
      disabled={disabled}
      onMouseEnter={(e) => { setHovered(true); onMouseEnter?.(e); }}
      onMouseLeave={(e) => { setHovered(false); onMouseLeave?.(e); }}
      {...rest}
    >
      {children}
    </button>
  );
};
