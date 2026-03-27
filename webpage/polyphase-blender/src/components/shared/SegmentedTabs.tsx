import React from 'react';

export interface SegmentedTabItem {
  id: string;
  label: string;
  hint: string;
  index?: string;
}

interface SegmentedTabsProps {
  activeTab: string;
  items: SegmentedTabItem[];
  onChange: (tabId: string) => void;
}

export const SegmentedTabs: React.FC<SegmentedTabsProps> = ({ activeTab, items, onChange }) => {
  const [hoveredTab, setHoveredTab] = React.useState<string | null>(null);

  return (
    <nav
      style={{
        display: 'flex',
        flexWrap: 'wrap',
        gap: 'var(--sp-2)',
        padding: '6px',
        border: '1px solid var(--panel-border)',
        borderRadius: 'var(--radius-lg)',
        background: 'linear-gradient(180deg, rgba(255,255,255,0.03), rgba(255,255,255,0.015))',
        boxShadow: 'var(--shadow-edge)',
      }}
    >
      {items.map((item) => {
        const isActive = activeTab === item.id;
        const isHovered = hoveredTab === item.id;

        return (
          <button
            key={item.id}
            onClick={() => onChange(item.id)}
            onMouseEnter={() => setHoveredTab(item.id)}
            onMouseLeave={() => setHoveredTab(null)}
            style={{
              display: 'flex',
              flex: '1 1 180px',
              flexDirection: 'column',
              alignItems: 'flex-start',
              gap: '2px',
              minHeight: '52px',
              padding: '10px var(--sp-2)',
              background: isActive
                ? 'linear-gradient(180deg, rgba(121,223,177,0.15), rgba(255,255,255,0.03))'
                : (isHovered ? 'rgba(255,255,255,0.045)' : 'transparent'),
              color: isActive ? 'var(--panel-text)' : 'var(--text-muted)',
              border: `1px solid ${isActive ? 'rgba(121,223,177,0.45)' : (isHovered ? 'var(--panel-border-strong)' : 'transparent')}`,
              borderRadius: 'var(--radius-md)',
              cursor: 'pointer',
              transition: `all var(--duration-normal) var(--ease-default)`,
              textAlign: 'left',
              boxShadow: isActive ? 'var(--shadow-glow)' : 'none',
            }}
          >
            {item.index && (
              <span
                style={{
                  fontSize: '10px',
                  fontFamily: 'var(--font-mono)',
                  letterSpacing: 'var(--ls-ultra)',
                  textTransform: 'uppercase',
                  color: isActive ? 'rgba(255,255,255,0.82)' : 'var(--text-faint)',
                }}
              >
                {item.index}
              </span>
            )}
            <span
              style={{
                fontSize: '13px',
                fontWeight: 'var(--fw-bold)' as unknown as number,
                letterSpacing: '0.03em',
              }}
            >
              {item.label}
            </span>
            <span
              style={{
                fontSize: '10px',
                color: isActive ? 'rgba(255,255,255,0.72)' : 'var(--text-faint)',
              }}
            >
              {item.hint}
            </span>
          </button>
        );
      })}
    </nav>
  );
};
