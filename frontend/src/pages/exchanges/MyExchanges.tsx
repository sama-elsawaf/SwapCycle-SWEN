import { useState } from 'react';
import { Link } from 'react-router-dom';

import { listExchanges } from '../../api/proposals';
import ExchangeSummary from '../../components/exchange/ExchangeSummary';
import { useAsync } from '../../hooks/useAsync';
import { LIMITS } from '../../utils/constants';
import { errorMessage } from '../../utils/errors';
import { Alert, EmptyState, LoadingState, PageHeading, Pagination, linkClass } from '../PageParts';

type Tab = 'open' | 'closed';

/** Your exchanges: current ones first, finished ones on the second tab. */
export default function MyExchanges() {
  const [tab, setTab] = useState<Tab>('open');
  const [page, setPage] = useState(1);
  const { data, error, loading } = useAsync(
    () => listExchanges(tab, { page, pageSize: LIMITS.pageSize }),
    [tab, page],
  );

  const tabButton = (value: Tab, label: string) => (
    <button
      type="button"
      role="tab"
      aria-selected={tab === value}
      onClick={() => {
        setTab(value);
        setPage(1);
      }}
      className={
        'rounded-full px-4 py-2 text-sm font-medium focus-visible:outline focus-visible:outline-2 focus-visible:outline-rose-deep ' +
        (tab === value ? 'bg-pink-light text-navy-deep' : 'text-navy hover:bg-pink-light')
      }
    >
      {label}
    </button>
  );

  return (
    <div>
      <PageHeading title="My exchanges" subtitle="Offers you have made and received." />
      <div role="tablist" aria-label="Exchange state" className="mb-4 flex gap-2">
        {tabButton('open', 'Current')}
        {tabButton('closed', 'Finished')}
      </div>
      {loading && <LoadingState label="Loading your exchanges…" />}
      {!loading && error !== undefined && <Alert tone="error">{errorMessage(error)}</Alert>}
      {!loading && data && data.items.length === 0 && (
        <EmptyState title={tab === 'open' ? 'No current exchanges' : 'No finished exchanges yet'}>
          <Link to="/search" className={linkClass}>Find a book</Link> to offer a swap.
        </EmptyState>
      )}
      {!loading && data && data.items.length > 0 && (
        <>
          <ul className="space-y-4">
            {data.items.map((exchange) => (
              <li key={exchange.id}>
                <Link
                  to={`/exchanges/${exchange.id}`}
                  className="block rounded-card focus-visible:outline focus-visible:outline-2 focus-visible:outline-offset-2 focus-visible:outline-rose-deep"
                >
                  <ExchangeSummary exchange={exchange} />
                </Link>
              </li>
            ))}
          </ul>
          <Pagination page={data.page} pageSize={data.pageSize} total={data.total} onChange={setPage} />
        </>
      )}
    </div>
  );
}
