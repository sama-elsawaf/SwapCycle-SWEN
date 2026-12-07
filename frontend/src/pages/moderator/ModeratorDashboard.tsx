import { useState } from 'react';
import { Link } from 'react-router-dom';

import { getModerationQueue } from '../../api/disputes';
import type { DisputeState } from '../../types';
import Card from '../../components/ui/Card';
import { useAsync } from '../../hooks/useAsync';
import { errorMessage } from '../../utils/errors';
import { formatDateTime } from '../../utils/format';
import { PROBLEM_LABELS, STATE_LABELS, StateBadge } from '../disputes/DisputeParts';
import { Alert, EmptyState, LoadingState, PageHeading, Pagination, linkClass } from '../PageParts';

const PAGE_SIZE = 20;
type Filter = 'LIVE' | DisputeState;
const FILTERS: { value: Filter; label: string }[] = [
  { value: 'LIVE', label: 'Needs a decision' },
  { value: 'OPEN', label: STATE_LABELS.OPEN },
  { value: 'IN_REVIEW', label: 'In review' },
  { value: 'RESOLVED', label: STATE_LABELS.RESOLVED },
  { value: 'DISMISSED', label: STATE_LABELS.DISMISSED },
];

/** The moderation queue: reported problems, oldest first. */
export default function ModeratorDashboard() {
  const [filter, setFilter] = useState<Filter>('LIVE');
  const [page, setPage] = useState(1);
  const { data, error, loading } = useAsync(
    () => getModerationQueue({ status: filter === 'LIVE' ? undefined : filter, page, pageSize: PAGE_SIZE }),
    [filter, page],
  );

  return (
    <div className="space-y-6">
      <PageHeading title="Moderation" subtitle="Problems readers reported, oldest first." />
      <div role="tablist" aria-label="Report status" className="flex flex-wrap gap-2">
        {FILTERS.map(({ value, label }) => (
          <button
            key={value}
            type="button"
            role="tab"
            aria-selected={filter === value}
            onClick={() => {
              setFilter(value);
              setPage(1);
            }}
            className={
              'rounded-full px-4 py-2 text-sm font-medium focus-visible:outline focus-visible:outline-2 focus-visible:outline-rose-deep ' +
              (filter === value ? 'bg-pink-light text-navy-deep' : 'text-navy hover:bg-pink-light')
            }
          >
            {label}
          </button>
        ))}
      </div>

      {loading && <LoadingState label="Loading reports…" />}
      {!loading && error !== undefined && <Alert tone="error">{errorMessage(error)}</Alert>}
      {data && data.items.length === 0 && <EmptyState title="Nothing here">No reports with this status.</EmptyState>}
      {data && data.items.length > 0 && (
        <>
          <p className="text-sm text-slate">
            {data.total} {data.total === 1 ? 'report' : 'reports'}
          </p>
          <ul className="space-y-3" aria-label="Reports">
            {data.items.map((dispute) => (
              <li key={dispute.id}>
                <Card className="flex flex-wrap items-center justify-between gap-3">
                  <div>
                    <Link to={`/moderator/disputes/${dispute.id}`} className={linkClass}>
                      {PROBLEM_LABELS[dispute.kind]}: “{dispute.bookTitle}”
                    </Link>
                    <p className="text-sm text-slate">
                      {dispute.reportedBy} · {formatDateTime(dispute.createdAt)}
                    </p>
                  </div>
                  <StateBadge state={dispute.status} />
                </Card>
              </li>
            ))}
          </ul>
          <Pagination page={data.page} pageSize={data.pageSize} total={data.total} onChange={setPage} />
        </>
      )}
    </div>
  );
}
