import React from 'react';

type TabId = 'performance' | 'edit' | 'settings';

interface TabBarProps {
  activeTab: TabId;
  onTabChange: (tab: TabId) => void;
}

const TABS: { id: TabId; label: string; index: string; hint: string }[] = [
  { id: 'performance', label: 'Performance', index: '01', hint: 'Transport / blend' },
  { id: 'edit', label: 'Edit', index: '02', hint: 'Pattern / groove' },
  { id: 'settings', label: 'Settings', index: '03', hint: 'I/O / runtime' },
];

/**
 * FIL Design System TabBar — Technical toggle buttons with architectural borders.
 */
export const TabBar: React.FC<TabBarProps> = ({ activeTab, onTabChange }) => {
  const [hoveredTab, setHoveredTab] = React.useState<TabId | null>(null);

  return (
    <nav
      style={{
        display: 'grid',
        gridTemplateColumns: 'repeat(3, minmax(0, 1fr))',
        gap: 'var(--sp-2)',
        padding: '6px',
        border: '1px solid var(--panel-border)',
        borderRadius: 'var(--radius-lg)',
        background: 'linear-gradient(180deg, rgba(255,255,255,0.03), rgba(255,255,255,0.015))',
        boxShadow: 'var(--shadow-edge)',
      }}
    >
      {TABS.map((tab) => {
        const isActive = activeTab === tab.id;
        const isHovered = hoveredTab === tab.id;
        return (
          <button
            key={tab.id}
            onClick={() => onTabChange(tab.id)}
            onMouseEnter={() => setHoveredTab(tab.id)}
            onMouseLeave={() => setHoveredTab(null)}
            style={{
              display: 'flex',
              flexDirection: 'column',
              alignItems: 'flex-start',
              gap: '2px',
              minHeight: '56px',
              padding: '10px var(--sp-2)',
              background: isActive
                ? 'linear-gradient(180deg, rgba(121,223,177,0.18), rgba(255,255,255,0.04))'
                : (isHovered ? 'rgba(255,255,255,0.05)' : 'transparent'),
              color: isActive ? 'var(--panel-text)' : 'var(--text-muted)',
              border: `1px solid ${isActive ? 'rgba(121,223,177,0.55)' : (isHovered ? 'var(--panel-border-strong)' : 'transparent')}`,
              borderRadius: 'var(--radius-md)',
              cursor: 'pointer',
              transition: `all var(--duration-normal) var(--ease-default)`,
              transform: isHovered ? 'translateY(-1px)' : 'none',
              textAlign: 'left',
              boxShadow: isActive ? 'var(--shadow-glow)' : 'none',
            }}
          >
            <span
              style={{
                fontSize: '10px',
                fontFamily: 'var(--font-mono)',
                letterSpacing: 'var(--ls-ultra)',
                textTransform: 'uppercase',
                color: isActive ? 'rgba(255,255,255,0.84)' : 'var(--text-faint)',
              }}
            >
              {tab.index}
            </span>
            <span
              style={{
                fontSize: '14px',
                fontWeight: 'var(--fw-bold)' as unknown as number,
                letterSpacing: '0.03em',
              }}
            >
              {tab.label}
            </span>
            <span
              style={{
                fontSize: '10px',
                color: isActive ? 'rgba(255,255,255,0.72)' : 'var(--text-faint)',
              }}
            >
              {tab.hint}
            </span>
          </button>
        );
      })}
    </nav>
  );
};
