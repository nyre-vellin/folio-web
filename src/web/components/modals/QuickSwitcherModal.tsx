import React, { useEffect, useMemo, useRef, useState } from 'react';
import { CornerDownLeft, FilePlus2, Search, Table2, X } from 'lucide-react';
import { searchWorkspace } from '../../core/workspaceGraph';
import { useWorkspace } from '../../store/WorkspaceContext';
import { PageIcon } from '../common/EmojiPicker';
import { ModalDialog } from '../common/ModalDialog';

interface QuickSwitcherModalProps {
  open: boolean;
  onClose: () => void;
}

function HighlightMatch({ text, query }: { text: string; query: string }) {
  const tokens = query
    .trim()
    .split(/\s+/)
    .filter(Boolean)
    .map((t) => t.replace(/[.*+?^${}()|[\]\\]/g, '\\$&'));
  if (tokens.length === 0) return <>{text}</>;
  const re = new RegExp(`(${tokens.join('|')})`, 'gi');
  const parts = text.split(re);
  return (
    <>
      {parts.map((part, idx) =>
        idx % 2 === 1 ? (
          <mark
            key={idx}
            className="rounded bg-[#FDECC8] px-0.5 text-inherit dark:bg-[#564328]"
          >
            {part}
          </mark>
        ) : (
          <React.Fragment key={idx}>{part}</React.Fragment>
        )
      )}
    </>
  );
}

export const QuickSwitcherModal: React.FC<QuickSwitcherModalProps> = ({ open, onClose }) => {
  const { workspace, selectPage, createPage } = useWorkspace();
  const [query, setQuery] = useState('');
  const [selectedIdx, setSelectedIdx] = useState(0);
  const inputRef = useRef<HTMLInputElement | null>(null);
  const activeOptionRef = useRef<HTMLButtonElement | null>(null);

  const hits = useMemo(() => searchWorkspace(workspace.pages, query), [workspace.pages, query]);

  const trimmed = query.trim();
  const showCreateRow =
    trimmed.length > 0 && !hits.some((h) => h.title.toLowerCase() === trimmed.toLowerCase());
  const totalCount = hits.length + (showCreateRow ? 1 : 0);

  useEffect(() => {
    activeOptionRef.current?.scrollIntoView({ block: 'nearest' });
  }, [selectedIdx]);

  useEffect(() => {
    if (open) {
      setQuery('');
      setSelectedIdx(0);
      requestAnimationFrame(() => inputRef.current?.focus());
    }
  }, [open]);

  useEffect(() => {
    setSelectedIdx(0);
  }, [query]);

  if (!open) return null;

  const activateIndex = (idx: number) => {
    if (idx < hits.length) {
      selectPage(hits[idx].pageId);
      onClose();
      return;
    }
    if (showCreateRow) {
      createPage({ kind: 'page', title: trimmed });
      onClose();
    }
  };

  return (
    <ModalDialog
      open={open}
      onClose={onClose}
      ariaLabel="Quick switcher search"
      alignTop
      className="w-full max-w-[600px] overflow-hidden rounded-xl bg-[var(--popover-bg)] notion-popover"
    >
      <div>
        {/* Search Header */}
        <div className="flex items-center gap-2.5 border-b border-[var(--border)] px-4 py-3">
          <Search className="h-4 w-4 shrink-0 text-[var(--muted-foreground)]" />
          <input
            ref={inputRef}
            autoFocus
            type="text"
            value={query}
            onChange={(e) => setQuery(e.target.value)}
            onKeyDown={(e) => {
              if (e.key === 'Escape') {
                e.preventDefault();
                onClose();
              } else if (e.key === 'ArrowDown') {
                e.preventDefault();
                setSelectedIdx((i) => (totalCount > 0 ? (i + 1) % totalCount : 0));
              } else if (e.key === 'ArrowUp') {
                e.preventDefault();
                setSelectedIdx((i) => (totalCount > 0 ? (i - 1 + totalCount) % totalCount : 0));
              } else if (e.key === 'Enter') {
                if (e.nativeEvent.isComposing || e.keyCode === 229) return;
                e.preventDefault();
                if (totalCount > 0) activateIndex(selectedIdx);
              }
            }}
            placeholder="Search pages, databases, or text..."
            className="w-full bg-transparent text-[14.5px] text-[var(--foreground)] placeholder:text-[var(--muted-foreground)]/65 focus:outline-none"
          />
          {query && (
            <button
              type="button"
              aria-label="Clear search"
              onClick={() => setQuery('')}
              className="rounded p-1 text-[var(--muted-foreground)] hover:bg-[var(--surface-hover)]"
            >
              <X className="h-3.5 w-3.5" />
            </button>
          )}
        </div>

        {/* Results */}
        <div className="max-h-[54vh] overflow-y-auto p-1.5">
          <div className="px-2.5 py-1 text-[11px] font-medium text-[var(--muted-foreground)]">
            {trimmed ? `Results (${hits.length})` : 'Recent Pages'}
          </div>

          {hits.map((hit, idx) => {
            const active = idx === selectedIdx;
            return (
              <button
                key={hit.pageId}
                ref={active ? activeOptionRef : undefined}
                type="button"
                onMouseEnter={() => setSelectedIdx(idx)}
                onClick={() => activateIndex(idx)}
                className={`flex w-full items-start justify-between gap-3 rounded-lg px-2.5 py-2 text-left transition-colors ${
                  active ? 'bg-[var(--surface-hover)]' : ''
                }`}
              >
                <div className="flex min-w-0 items-start gap-2.5">
                  <span className="mt-0.5 flex h-5 w-5 shrink-0 items-center justify-center text-base leading-none">
                    <PageIcon icon={hit.icon} kind={hit.kind} className="h-4 w-4 text-base" />
                  </span>
                  <div className="min-w-0">
                    <div className="flex items-center gap-1.5">
                      <span className="truncate text-[13.5px] font-medium text-[var(--foreground)]">
                        <HighlightMatch text={hit.title} query={trimmed} />
                      </span>
                      {hit.kind === 'database' && (
                        <span className="inline-flex items-center gap-0.5 rounded bg-[var(--background)] px-1.5 py-0.5 text-[10px] text-[var(--muted-foreground)] border border-[var(--border)]">
                          <Table2 className="h-2.5 w-2.5" />
                          Database
                        </span>
                      )}
                    </div>
                    {hit.breadcrumb && (
                      <div className="truncate text-[11.5px] text-[var(--muted-foreground)]">
                        {hit.breadcrumb}
                      </div>
                    )}
                    {trimmed && hit.snippet && (
                      <div className="mt-0.5 truncate text-[12px] text-[var(--muted-foreground)]/85">
                        <HighlightMatch text={hit.snippet} query={trimmed} />
                      </div>
                    )}
                  </div>
                </div>

                {active && (
                  <CornerDownLeft className="mt-1 h-3.5 w-3.5 shrink-0 text-[var(--muted-foreground)]" />
                )}
              </button>
            );
          })}

          {showCreateRow && (
            <button
              type="button"
              onMouseEnter={() => setSelectedIdx(hits.length)}
              onClick={() => activateIndex(hits.length)}
              className={`mt-1 flex w-full items-center gap-2.5 rounded-lg px-2.5 py-2 text-left text-[13.5px] transition-colors ${
                selectedIdx === hits.length ? 'bg-[var(--surface-hover)]' : ''
              }`}
            >
              <FilePlus2 className="h-4 w-4 text-[var(--accent)]" />
              <span className="text-[var(--foreground)]">
                Create page <strong className="font-semibold">“{trimmed}”</strong>
              </span>
            </button>
          )}

          {totalCount === 0 && (
            <div className="py-10 text-center text-xs text-[var(--muted-foreground)]">
              No matching pages found.
            </div>
          )}
        </div>

        {/* Footer keyboard hints */}
        <div className="flex items-center justify-between border-t border-[var(--border)] bg-[var(--sidebar-bg)] px-4 py-2 text-[11px] text-[var(--muted-foreground)]">
          <div className="flex items-center gap-3">
            <span>↑↓ Select</span>
            <span>↵ Open</span>
            <span>Esc Close</span>
          </div>
          <span>Offline Local Index</span>
        </div>
      </div>
    </ModalDialog>
  );
};
