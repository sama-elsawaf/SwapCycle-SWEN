import { Link, useParams } from 'react-router-dom';

import { isApiError } from '../../api/client';
import { getHandover } from '../../api/handover';
import Badge from '../../components/ui/Badge';
import Card from '../../components/ui/Card';
import { useAsync } from '../../hooks/useAsync';
import { errorMessage } from '../../utils/errors';
import { formatDateTime } from '../../utils/format';
import { Alert, LoadingState, PageHeading, linkClass } from '../PageParts';

/** Shown when every book in the exchange has changed hands. */
export default function ExchangeCompleted() {
  const { exchangeId = '' } = useParams();
  const { data: handover, error, loading } = useAsync(() => getHandover(exchangeId), [exchangeId]);
  const gone = isApiError(error) && error.status === 404;

  return (
    <div>
      {loading && <LoadingState label="Loading the exchange…" />}
      {!loading && gone && <Alert tone="error">This exchange was not found, or you are not part of it.</Alert>}
      {!loading && error !== undefined && !gone && <Alert tone="error">{errorMessage(error)}</Alert>}

      {handover && handover.state !== 'COMPLETE' && (
        <div className="space-y-4">
          <PageHeading title="Not finished yet" />
          <Alert tone="info">
            {handover.completedCount} of {handover.totalCount} books have been handed over so far.{' '}
            <Link to={`/exchanges/${exchangeId}/handover`} className={linkClass}>
              Go back to the handover
            </Link>
          </Alert>
        </div>
      )}

      {handover && handover.state === 'COMPLETE' && (
        <div className="space-y-4">
          <PageHeading title="Exchange completed" subtitle="Every book has found its new reader. Thank you for swapping!" />
          <ul className="space-y-3" aria-label="Books exchanged">
            {handover.transfers.map((transfer) => (
              <li key={transfer.id}>
                <Card>
                  <div className="flex flex-wrap items-start justify-between gap-3">
                    <div className="min-w-0">
                      <p className="break-words font-semibold text-navy">{transfer.bookTitle}</p>
                      <p className="text-sm text-slate">by {transfer.bookAuthor}</p>
                      <p className="mt-1 text-sm text-navy">
                        {transfer.giverName} <span aria-hidden="true">→</span>
                        <span className="sr-only">gave to</span> {transfer.receiverName}
                      </p>
                    </div>
                    <div className="text-right">
                      <Badge tone="success">Handed over</Badge>
                      {transfer.completedAt && (
                        <p className="mt-1 text-xs text-slate">{formatDateTime(transfer.completedAt)}</p>
                      )}
                    </div>
                  </div>
                </Card>
              </li>
            ))}
          </ul>
          <p className="text-navy">
            <Link to={`/exchanges/${exchangeId}/review`} className={linkClass}>
              Review the readers you swapped with
            </Link>
            {' · '}
            <Link to={`/exchanges/${exchangeId}/disputes/new`} className={linkClass}>
              Report a problem
            </Link>
            {' · '}
            <Link to="/matches" className={linkClass}>
              Find another swap
            </Link>
            {' · '}
            <Link to="/my-books" className={linkClass}>
              Back to my books
            </Link>
          </p>
        </div>
      )}
    </div>
  );
}
