import { useState } from 'react';
import { Link, useNavigate, useParams } from 'react-router-dom';

import { isApiError } from '../../api/client';
import { confirmHandover, createHandoverCode, getHandover } from '../../api/handover';
import Badge from '../../components/ui/Badge';
import Button from '../../components/ui/Button';
import Card from '../../components/ui/Card';
import Input from '../../components/ui/Input';
import { useAsync } from '../../hooks/useAsync';
import type { HandoverStatus, HandoverTransfer, IssuedCode } from '../../types';
import { errorMessage } from '../../utils/errors';
import { formatDateTime } from '../../utils/format';
import { Alert, BackLink, LoadingState, PageHeading, linkClass } from '../PageParts';
import HandoverNav from './HandoverNav';

function statusBadge(transfer: HandoverTransfer) {
  if (transfer.status === 'COMPLETED') return <Badge tone="success">Handed over</Badge>;
  if (transfer.status === 'OVERDUE') return <Badge tone="danger">Overdue</Badge>;
  return <Badge tone="warning">Waiting</Badge>;
}

/** One book changing hands. The giver shows a code; the receiver types it in. */
function TransferCard({
  transfer,
  exchangeId,
  onUpdated,
}: {
  transfer: HandoverTransfer;
  exchangeId: string;
  onUpdated: (status: HandoverStatus) => void;
}) {
  const [issued, setIssued] = useState<IssuedCode>();
  const [code, setCode] = useState('');
  const [busy, setBusy] = useState(false);
  const [problem, setProblem] = useState<string>();
  const done = transfer.status === 'COMPLETED';

  async function showCode() {
    setBusy(true);
    setProblem(undefined);
    try {
      setIssued(await createHandoverCode(exchangeId, transfer.id));
    } catch (failure) {
      setProblem(errorMessage(failure));
    } finally {
      setBusy(false);
    }
  }

  async function confirm() {
    setBusy(true);
    setProblem(undefined);
    try {
      onUpdated(await confirmHandover(exchangeId, transfer.id, code.trim()));
      setCode('');
    } catch (failure) {
      setProblem(errorMessage(failure));
    } finally {
      setBusy(false);
    }
  }

  return (
    <li>
      <Card>
        <div className="flex flex-wrap items-start justify-between gap-3">
          <div className="min-w-0">
            <h2 className="break-words font-display text-xl font-semibold text-navy">{transfer.bookTitle}</h2>
            <p className="text-sm text-slate">by {transfer.bookAuthor}</p>
            <p className="mt-2 text-navy">
              {transfer.giverName} <span aria-hidden="true">→</span>
              <span className="sr-only">gives to</span> {transfer.receiverName}
            </p>
          </div>
          {statusBadge(transfer)}
        </div>

        {done && transfer.completedAt && (
          <p className="mt-3 text-sm text-slate">Handed over {formatDateTime(transfer.completedAt)}.</p>
        )}
        {!done && transfer.status === 'OVERDUE' && (
          <p className="mt-3 text-sm text-danger">
            This handover is late. You can still finish it with a code.
          </p>
        )}

        {!done && transfer.role === 'GIVER' && (
          <div className="mt-4">
            {issued ? (
              <div className="rounded-card border border-soft bg-pink-light/40 p-4 text-center" aria-live="polite">
                <p className="text-sm text-slate">Your code for {transfer.receiverName}</p>
                <p className="my-2 font-mono text-4xl font-bold tracking-[0.3em] text-navy" aria-label={`Code ${issued.code.split('').join(' ')}`}>
                  {issued.code}
                </p>
                <p className="text-sm text-slate">
                  Valid until {formatDateTime(issued.expiresAt)}. Only show it when you are handing over the book in
                  person.
                </p>
              </div>
            ) : (
              <p className="mb-3 text-sm text-slate">
                When you meet, show the code to {transfer.receiverName} so they can confirm they have the book.
              </p>
            )}
            <div className="mt-3">
              <Button variant="secondary" onClick={showCode} loading={busy}>
                {issued ? 'Make a new code' : 'Show my code'}
              </Button>
            </div>
          </div>
        )}

        {!done && transfer.role === 'RECEIVER' && (
          <div className="mt-4">
            <div className="max-w-xs">
              <Input
                label="Code from the giver"
                inputMode="numeric"
                autoComplete="off"
                maxLength={6}
                placeholder="6 digits"
                value={code}
                onChange={(event) => setCode(event.target.value.replace(/\D/g, ''))}
                hint={`Ask ${transfer.giverName} for the code when you have the book in your hands.`}
              />
            </div>
            <div className="mt-3">
              <Button onClick={confirm} loading={busy} disabled={code.length !== 6}>
                I received this book
              </Button>
            </div>
          </div>
        )}

        {!done && transfer.role === 'OBSERVER' && (
          <p className="mt-3 text-sm text-slate">This handover is between the other readers.</p>
        )}

        {problem && (
          <div className="mt-3">
            <Alert tone="error">{problem}</Alert>
          </div>
        )}
      </Card>
    </li>
  );
}

/** Handing over the books: shows each transfer and lets the giver and receiver confirm it with a code. */
export default function HandoverConfirmation() {
  const { exchangeId = '' } = useParams();
  const navigate = useNavigate();
  const { data: handover, error, loading, setData } = useAsync(() => getHandover(exchangeId), [exchangeId]);
  const gone = isApiError(error) && error.status === 404;

  function updated(status: HandoverStatus) {
    setData(status);
    if (status.state === 'COMPLETE') navigate(`/exchanges/${exchangeId}/completed`);
  }

  return (
    <div>
      <div className="mb-2">
        <BackLink to={`/exchanges/${exchangeId}/meeting`} label="Back to the meeting" />
      </div>
      <PageHeading title="Hand over your books" subtitle="Confirm each book with a one-time code when you meet." />
      <HandoverNav exchangeId={exchangeId} />
      <div className="space-y-4">
        {loading && <LoadingState label="Loading the handover…" />}
        {!loading && gone && <Alert tone="error">This exchange was not found, or you are not part of it.</Alert>}
        {!loading && error !== undefined && !gone && <Alert tone="error">{errorMessage(error)}</Alert>}

        {handover && (
          <>
            <Alert tone={handover.state === 'COMPLETE' ? 'success' : 'info'}>
              {handover.completedCount} of {handover.totalCount} {handover.totalCount === 1 ? 'book' : 'books'} handed
              over
              {handover.state === 'PARTIAL' && ': the exchange is only partly done, the rest are still to come'}.
            </Alert>
            <ul className="space-y-4" aria-label="Books in this exchange">
              {handover.transfers.map((transfer) => (
                <TransferCard key={transfer.id} transfer={transfer} exchangeId={exchangeId} onUpdated={updated} />
              ))}
            </ul>
            <p className="text-navy">
              Something wrong?{' '}
              <Link to={`/exchanges/${exchangeId}/disputes/new`} className={linkClass}>
                Report a problem
              </Link>
              {' · '}
              <Link to={`/exchanges/${exchangeId}/disputes`} className={linkClass}>
                See problem reports
              </Link>
            </p>
          </>
        )}
      </div>
    </div>
  );
}
