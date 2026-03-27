import React from 'react';
import { RING_COLORS } from '../../engine/constants';

interface ConcentricRingsProps {
  basePhase: number;     // 0..1
  compoundPhase: number; // 0..1
  ratio: number;         // e.g. 1.5 for 3:2
  isPlaying: boolean;
  mode: 'sync' | 'phase';
  loopControl: 'independent' | 'mutual-reset';
  style?: React.CSSProperties;
}

function pointOnCircle(cx: number, cy: number, radius: number, phase: number): [number, number] {
  const theta = -Math.PI / 2 + phase * Math.PI * 2;
  return [cx + Math.cos(theta) * radius, cy + Math.sin(theta) * radius];
}

export const ConcentricRings: React.FC<ConcentricRingsProps> = ({
  basePhase,
  compoundPhase,
  ratio,
  isPlaying,
  mode,
  loopControl,
  style,
}) => {
  const size = 260;
  const center = size / 2;
  const padding = 24;
  const outerRadius = (size / 2) - padding - 14;
  const strokeWidth = 12;
  const markerR = 8;

  const deviation = Math.max(ratio, 1 / ratio);
  let innerRadius = outerRadius / deviation;
  innerRadius = Math.max(outerRadius * 0.42, Math.min(outerRadius * 0.91, innerRadius));

  const [bx, by] = isPlaying ? pointOnCircle(center, center, outerRadius, basePhase) : [center, center - outerRadius];
  const [cx, cy] = isPlaying ? pointOnCircle(center, center, innerRadius, compoundPhase) : [center, center - innerRadius];

  const statusText = isPlaying ? 'Playing' : 'Stopped';
  const modeText = mode === 'phase' ? 'Phase' : 'Sync';
  const loopText = loopControl === 'mutual-reset' ? 'Mutual Reset' : 'Independent';

  return (
    <div
      style={{
        background: 'radial-gradient(circle at top, rgba(255,255,255,0.08), rgba(255,255,255,0.01) 58%, rgba(0,0,0,0.15))',
        border: '1px solid var(--panel-border)',
        borderRadius: 'var(--radius-lg)',
        padding: '18px',
        boxShadow: 'var(--shadow-panel)',
        ...style,
      }}
    >
      <svg viewBox={`0 0 ${size} ${size}`} width="100%" style={{ display: 'block', maxHeight: '240px' }}>
        <defs>
          <linearGradient id="baseRingGrad" x1="0%" y1="0%" x2="100%" y2="100%">
            <stop offset="0%" stopColor={RING_COLORS.baseStrokeA} stopOpacity="0.95" />
            <stop offset="100%" stopColor={RING_COLORS.baseStrokeB} stopOpacity="0.85" />
          </linearGradient>
          <linearGradient id="compRingGrad" x1="0%" y1="0%" x2="100%" y2="100%">
            <stop offset="0%" stopColor={RING_COLORS.compStrokeA} stopOpacity="0.95" />
            <stop offset="100%" stopColor={RING_COLORS.compStrokeB} stopOpacity="0.85" />
          </linearGradient>
        </defs>

        {/* Outer ring (Base) */}
        <circle
          cx={center} cy={center} r={outerRadius}
          fill="none" stroke="url(#baseRingGrad)" strokeWidth={strokeWidth}
        />
        <circle
          cx={center} cy={center} r={outerRadius}
          fill="none" stroke="rgba(255,255,255,0.05)" strokeWidth="1"
          strokeDasharray="2 12"
        />

        {/* Inner ring (Compound) */}
        <circle
          cx={center} cy={center} r={innerRadius}
          fill="none" stroke="url(#compRingGrad)" strokeWidth={strokeWidth}
        />
        <circle
          cx={center} cy={center} r={innerRadius}
          fill="none" stroke="rgba(255,255,255,0.04)" strokeWidth="1"
          strokeDasharray="2 12"
        />

        {/* Base marker background */}
        <circle cx={bx} cy={by} r={markerR + 2} fill="rgba(0,0,0,0.55)" />
        {/* Base marker */}
        <circle cx={bx} cy={by} r={markerR} fill={RING_COLORS.baseMarker} />

        {/* Compound marker background */}
        <circle cx={cx} cy={cy} r={markerR + 2} fill="rgba(0,0,0,0.55)" />
        {/* Compound marker */}
        <circle cx={cx} cy={cy} r={markerR} fill={RING_COLORS.compMarker} />

        {/* Labels */}
        <text x={padding} y={padding + 4} fill="rgba(255,255,255,0.55)" fontSize="10" fontFamily="monospace" letterSpacing="2">
          Base
        </text>
        <text x={size - padding - 54} y={size - padding + 4} fill="rgba(255,255,255,0.55)" fontSize="10" fontFamily="monospace" letterSpacing="2">
          Compound
        </text>
      </svg>

      <div
        style={{
          textAlign: 'center',
          fontSize: '11px',
          color: 'var(--text-muted)',
          marginTop: '8px',
          letterSpacing: '0.04em',
          textTransform: 'uppercase',
        }}
      >
        {statusText} &middot; {modeText} &middot; {loopText}
      </div>
    </div>
  );
};
