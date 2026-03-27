import React, { useCallback, useRef } from 'react';
import { LANE_LABELS, LANE_COLORS, NUM_INSTRUMENTS, maskForSteps } from '../../engine/constants';
import type { LaneMasks } from '../../engine/types';

interface DrumStepSequencerProps {
  stepCount: 16 | 24;
  laneMasks: LaneMasks;
  accentMasks: LaneMasks;
  playheadStep: number;
  onLaneChange: (lane: number, mask: number, accentMask: number) => void;
  onEditGestureStart?: () => void;
  onEditGestureEnd?: () => void;
}

const CELL_GAP = 3;
const HEADER_H = 22;
const LANE_LABEL_W = 44;
const OUTER_PAD = 8;

function getStepLevel(laneMasks: LaneMasks, accentMasks: LaneMasks, lane: number, step: number): number {
  const bit = 1 << step;
  if ((accentMasks[lane]! & bit) !== 0) return 2;
  if ((laneMasks[lane]! & bit) !== 0) return 1;
  return 0;
}

function setStepLevel(
  laneMasks: LaneMasks,
  accentMasks: LaneMasks,
  lane: number,
  step: number,
  level: number,
  stepCount: number,
): { mask: number; accentMask: number } {
  const bit = 1 << step;
  const active = maskForSteps(stepCount);
  let mask = laneMasks[lane]!;
  let accent = accentMasks[lane]!;

  if (level === 0) {
    mask &= ~bit;
    accent &= ~bit;
  } else if (level === 1) {
    mask |= bit;
    accent &= ~bit;
  } else {
    mask |= bit;
    accent |= bit;
  }

  mask &= active;
  accent &= active;
  accent &= mask;

  return { mask, accentMask: accent };
}

export const DrumStepSequencer: React.FC<DrumStepSequencerProps> = ({
  stepCount,
  laneMasks,
  accentMasks,
  playheadStep,
  onLaneChange,
  onEditGestureStart,
  onEditGestureEnd,
}) => {
  const containerRef = useRef<HTMLDivElement>(null);
  const dragPaintLevel = useRef(-1);
  const dragLastCell = useRef<{ lane: number; step: number } | null>(null);

  const getCellFromPosition = useCallback(
    (clientX: number, clientY: number): { lane: number; step: number } | null => {
      const el = containerRef.current;
      if (!el) return null;
      const rect = el.getBoundingClientRect();
      const x = clientX - rect.left - OUTER_PAD - LANE_LABEL_W - CELL_GAP;
      const y = clientY - rect.top - OUTER_PAD - HEADER_H - CELL_GAP;
      if (x < 0 || y < 0) return null;

      const gridW = rect.width - OUTER_PAD * 2 - LANE_LABEL_W - CELL_GAP;
      const gridH = rect.height - OUTER_PAD * 2 - HEADER_H - CELL_GAP;
      const cellW = gridW / stepCount;
      const rowH = gridH / NUM_INSTRUMENTS;

      const step = Math.floor(x / cellW);
      const rowFromTop = Math.floor(y / rowH);
      // BD (lane 0) is at the bottom
      const lane = NUM_INSTRUMENTS - 1 - rowFromTop;

      if (step < 0 || step >= stepCount || lane < 0 || lane >= NUM_INSTRUMENTS) return null;
      return { lane, step };
    },
    [stepCount],
  );

  const handlePointerDown = useCallback(
    (e: React.PointerEvent) => {
      const cell = getCellFromPosition(e.clientX, e.clientY);
      if (!cell) return;

      (e.target as HTMLElement).setPointerCapture(e.pointerId);
      onEditGestureStart?.();

      const isRightClick = e.button === 2 || e.ctrlKey;
      if (isRightClick) {
        dragPaintLevel.current = 0;
      } else {
        const current = getStepLevel(laneMasks, accentMasks, cell.lane, cell.step);
        dragPaintLevel.current = (current + 1) % 3;
      }

      dragLastCell.current = cell;
      const { mask, accentMask } = setStepLevel(
        laneMasks, accentMasks, cell.lane, cell.step, dragPaintLevel.current, stepCount,
      );
      onLaneChange(cell.lane, mask, accentMask);
    },
    [getCellFromPosition, laneMasks, accentMasks, stepCount, onLaneChange, onEditGestureStart],
  );

  const handlePointerMove = useCallback(
    (e: React.PointerEvent) => {
      if (dragPaintLevel.current < 0) return;
      const cell = getCellFromPosition(e.clientX, e.clientY);
      if (!cell) return;
      if (dragLastCell.current?.lane === cell.lane && dragLastCell.current?.step === cell.step) return;

      dragLastCell.current = cell;
      const current = getStepLevel(laneMasks, accentMasks, cell.lane, cell.step);
      if (current !== dragPaintLevel.current) {
        const { mask, accentMask } = setStepLevel(
          laneMasks, accentMasks, cell.lane, cell.step, dragPaintLevel.current, stepCount,
        );
        onLaneChange(cell.lane, mask, accentMask);
      }
    },
    [getCellFromPosition, laneMasks, accentMasks, stepCount, onLaneChange],
  );

  const handlePointerUp = useCallback(() => {
    dragPaintLevel.current = -1;
    dragLastCell.current = null;
    onEditGestureEnd?.();
  }, [onEditGestureEnd]);

  const handleContextMenu = useCallback((e: React.MouseEvent) => {
    e.preventDefault();
  }, []);

  return (
    <div
      ref={containerRef}
      onPointerDown={handlePointerDown}
      onPointerMove={handlePointerMove}
      onPointerUp={handlePointerUp}
      onContextMenu={handleContextMenu}
      style={{
        background: 'var(--panel-control-bg)',
        border: '1px solid var(--panel-border)',
        borderRadius: 'var(--radius-sm)',
        padding: OUTER_PAD,
        userSelect: 'none',
        touchAction: 'none',
        cursor: 'pointer',
      }}
    >
      {/* Header - step numbers */}
      <div style={{ display: 'flex', marginLeft: LANE_LABEL_W + CELL_GAP, height: HEADER_H, alignItems: 'center' }}>
        {Array.from({ length: stepCount }, (_, step) => {
          const isMajor = stepCount === 16 ? step % 4 === 0 : step % 6 === 0;
          const isPlayhead = step === playheadStep;
          return (
            <div
              key={step}
              style={{
                flex: 1,
                textAlign: 'center',
                fontSize: '10px',
                fontWeight: 700,
                color: isPlayhead
                  ? 'var(--panel-text)'
                  : isMajor
                    ? 'rgba(255,255,255,0.9)'
                    : 'var(--text-faint)',
                ...(isPlayhead && {
                  border: '1.5px solid rgba(255,255,255,0.75)',
                  borderRadius: 'var(--radius-sm)',
                }),
              }}
            >
              {step + 1}
            </div>
          );
        })}
      </div>

      {/* Grid rows (top to bottom: RS, CP, MT, LT, OH, CH, SD, BD) */}
      {Array.from({ length: NUM_INSTRUMENTS }, (_, rowIdx) => {
        const lane = NUM_INSTRUMENTS - 1 - rowIdx;
        const color = LANE_COLORS[lane]!;
        const label = LANE_LABELS[lane]!;

        return (
          <div key={lane} style={{ display: 'flex', alignItems: 'stretch', marginTop: CELL_GAP }}>
            {/* Lane label */}
            <div
              style={{
                width: LANE_LABEL_W,
                display: 'flex',
                alignItems: 'center',
                paddingLeft: '6px',
                fontSize: '11px',
                fontWeight: 700,
                color: 'var(--panel-text)',
                background: `${color}2e`,
                borderRadius: 'var(--radius-sm)',
              }}
            >
              {label}
            </div>

            {/* Cells */}
            <div style={{ flex: 1, display: 'flex', gap: 0, marginLeft: CELL_GAP }}>
              {Array.from({ length: stepCount }, (_, step) => {
                const bit = 1 << step;
                const accented = (accentMasks[lane]! & bit) !== 0;
                const on = ((laneMasks[lane]! & bit) !== 0) || accented;
                const isPlayhead = step === playheadStep;
                const isMajorBorder = stepCount === 16 ? step % 4 === 0 : step % 6 === 0;

                return (
                  <div
                    key={step}
                    style={{
                      flex: 1,
                      aspectRatio: '1',
                      minHeight: '18px',
                      background: on ? (accented ? `${color}6b` : `${color}40`) : 'var(--canvas-bg)',
                      border: `1px solid ${on ? (accented ? `${color}f2` : `${color}bf`) : 'var(--panel-border)'}`,
                      borderRadius: 'var(--radius-sm)',
                      position: 'relative',
                      ...(isPlayhead && {
                        boxShadow: '0 0 0 1.5px rgba(255,255,255,0.75)',
                      }),
                      ...(isMajorBorder && step > 0 && {
                        marginLeft: '2px',
                      }),
                      display: 'flex',
                      alignItems: 'center',
                      justifyContent: 'center',
                    }}
                  >
                    {accented && (
                      <div
                        style={{
                          width: '35%',
                          height: '35%',
                          borderRadius: '50%',
                          background: `${color}e6`,
                        }}
                      />
                    )}
                  </div>
                );
              })}
            </div>
          </div>
        );
      })}
    </div>
  );
};
