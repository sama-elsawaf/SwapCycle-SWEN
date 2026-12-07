import { useState } from 'react';
import { useLocation, useParams, Link } from 'react-router-dom';

import { acceptExchange, getExchange, rejectExchange, reviseExchange, withdrawExchange } from '../../api/proposals';
import ExchangeSummary from '../../components/exchange/ExchangeSummary';
import Button from '../../components/ui/Button';
import Card from '../../components/ui/Card';
import { useAsync } from '../../hooks/useAsync';
import { useAuth } from '../../hooks/useAuth';
import { useMyBooks } from '../../hooks/useBooks';
import { EVENT_LABELS } from '../../types';
import type { Exchange } from '../../types';
import { errorMessage, isNotFound } from '../../utils/errors';
import { Alert, BackLink, EmptyState, LoadingState, PageHeading, linkClass } from '../PageParts';

type Action = 'accept' | 'reject' | 'withdraw';

const ACTIONS: Record<Action, (id: string) => Promise<Exchange>> = {
  accept: acceptExchange,
  reject: rejectExchange,
  withdraw: withdrawExchange,
};

const DONE_MESSAGE: Record<Action, string> = {
  accept: 'You accepted this exchange.',
  reject: 'You declined this exchange. The books are available again.',
  withdraw: 'This exchange was cancelled. The books are available again.',
};

/** One exchange: who gives what, each answer, and what you can do next. */
export default function ExchangePage() {
  const { exchangeId = '' } = useParams();
  const { user } = useAuth();
  const location = useLocation();
  const { data, error, loading, setData } = useAsync(() => getExchange(exchangeId), [exchangeId]);
  const [busy, setBusy] = useState<Action>();
  const [actionError, setActionError] = useState<string>();
  const [notice, setNotice] = useState<string | undefined>(
    (location.state as { created?: boolean } | null)?.created ? 'Offer sent. Your book is held until it is answered.' : undefined,
  );
  const [confirmingWithdraw, setConfirmingWithdraw] = useState(false);
  const [changingOffer, setChangingOffer] = useState(false);
  const [selectedBookId, setSelectedBookId] = useState<string>();
  const [revising, setRevising] = useState(false);
  const mineBooks = useMyBooks(1);

  async function run(action: Action) {
    setBusy(action);
    setActionError(undefined);
    setNotice(undefined);
    try {
      setData(await ACTIONS[action](exchangeId));
      setNotice(DONE_MESSAGE[action]);
      setConfirmingWithdraw(false);
    } catch (failure) {
      setActionError(errorMessage(failure));
      // The exchange may have changed under us (expired, cancelled): show the truth.
      try {
        setData(await getExchange(exchangeId));
      } catch {
        /* keep what is on screen */
      }
    } finally {
      setBusy(undefined);
    }
  }

  if (loading) return <LoadingState label="Loading exchange…" />;
  if (!data) {
    return isNotFound(error) ? (
      <EmptyState title="Exchange not found">It may not exist, or you may not be part of it.</EmptyState>
    ) : (
      <Alert tone="error">{errorMessage(error)}</Alert>
    );
  }

  const exchange = data;
  const mine = exchange.participants.find((participant) => participant.user.id === user?.id);
  const canAnswer = data.status === 'PROPOSED' && mine?.response === 'PENDING';
  const canWithdraw = data.status === 'PROPOSED' || data.status === 'ACTIVE';
  const canRevise = mine !== undefined && data.proposerId === user?.id &&
    (data.status === 'PROPOSED' || data.status === 'CANCELLED');
  const availableMineBooks = (mineBooks.data?.items ?? []).filter((book) =>
    book.status === 'AVAILABLE' || book.id === mine?.gives.copyId,
  );

  async function revise() {
    if (!selectedBookId) {
      setActionError('Choose a replacement book.');
      return;
    }
    if (!mine) return;

    const copyIds = exchange.participants.map((participant) => participant.gives.copyId);
    const mineIndex = exchange.participants.findIndex((participant) => participant.user.id === mine.user.id);
    if (mineIndex < 0) return;
    copyIds[mineIndex] = selectedBookId;

    setRevising(true);
    setActionError(undefined);
    try {
      setData(await reviseExchange(exchangeId, copyIds));
      setChangingOffer(false);
      setSelectedBookId(undefined);
      setNotice('Offer updated. The other participants must answer again.');
    } catch (failure) {
      setActionError(errorMessage(failure));
    } finally {
      setRevising(false);
    }
  }

  const nameOf = (id: string | null) =>
    id ? (data.participants.find((participant) => participant.user.id === id)?.user.displayName ?? 'A reader') : 'SwapCycle';

  return (
    <div className="mx-auto max-w-2xl space-y-6">
      <BackLink to="/exchanges" label="Back to my exchanges" />
      <PageHeading title="Exchange" />
      {notice && <Alert tone="success">{notice}</Alert>}
      {actionError && <Alert tone="error">{actionError}</Alert>}

      <ExchangeSummary exchange={data} />

      {data.status === 'ACTIVE' && (
        <Alert tone="info">
          Everyone accepted.{' '}
          <Link to={`/exchanges/${data.id}/meeting`} className={linkClass}>
            Arrange where and when to meet
          </Link>
          .
        </Alert>
      )}
      {data.replacedByExchangeId && (
        <Alert tone="info">This offer was replaced by a newer one.</Alert>
      )}

      {(canAnswer || canWithdraw) && (
        <div className="flex flex-wrap items-center gap-3">
          {canAnswer && (
            <>
              <Button variant="primary" loading={busy === 'accept'} disabled={busy !== undefined} onClick={() => run('accept')}>
                Accept
              </Button>
              <Button variant="secondary" loading={busy === 'reject'} disabled={busy !== undefined} onClick={() => run('reject')}>
                Decline
              </Button>
            </>
          )}
          {canWithdraw &&
            (confirmingWithdraw ? (
              <div role="group" aria-label="Confirm cancel" className="flex flex-wrap items-center gap-3">
                <span className="text-navy">Cancel this exchange?</span>
                <Button variant="danger" loading={busy === 'withdraw'} disabled={busy !== undefined} onClick={() => run('withdraw')}>
                  Yes, cancel
                </Button>
                <Button variant="ghost" onClick={() => setConfirmingWithdraw(false)}>
                  Keep it
                </Button>
              </div>
            ) : (
              <Button variant="ghost" disabled={busy !== undefined} onClick={() => setConfirmingWithdraw(true)}>
                Cancel exchange
              </Button>
            ))}
        </div>
      )}
      {mine && (
        <Card>
          <h2 className="font-display text-lg font-semibold text-navy">Chat</h2>
          <p className="mt-1 text-sm text-slate">Agree where and when to meet.</p>
          <Link to={`/exchanges/${exchangeId}/chat`} className={linkClass}>
            Open chat
          </Link>
        </Card>
      )}
      {canRevise && (
        <Card>
          <h2 className="font-display text-lg font-semibold text-navy">Change this offer</h2>
          {changingOffer ? (
            <div className="mt-3 space-y-3">
              {mineBooks.loading && <LoadingState label="Loading your books…" />}
              {mineBooks.error !== undefined && <Alert tone="error">{errorMessage(mineBooks.error)}</Alert>}
              {!mineBooks.loading && availableMineBooks.length === 0 && mineBooks.error === undefined && (
                <EmptyState title="No replacement book is available">Your current book can still be kept.</EmptyState>
              )}
              {availableMineBooks.length > 0 && (
                <ul className="grid gap-3 sm:grid-cols-2">
                  {availableMineBooks.map((book) => (
                    <li key={book.id}>
                      <label className="block cursor-pointer">
                        <input
                          type="radio"
                          name="replacement-book"
                          className="sr-only peer"
                          checked={selectedBookId === book.id}
                          onChange={() => setSelectedBookId(book.id)}
                        />
                        <span className="block rounded-card border border-soft peer-checked:ring-2 peer-checked:ring-rose-deep peer-focus-visible:ring-2 peer-focus-visible:ring-navy">
                          <Card className="border-0">
                            <p className="font-semibold text-navy">{book.title}</p>
                            <p className="text-sm text-slate">{book.author}</p>
                          </Card>
                        </span>
                      </label>
                    </li>
                  ))}
                </ul>
              )}
              <div className="flex flex-wrap gap-3">
                <Button
                  variant="primary"
                  loading={revising}
                  disabled={!selectedBookId || revising}
                  onClick={revise}
                >
                  Send revised offer
                </Button>
                <Button variant="ghost" disabled={revising} onClick={() => {
                  setChangingOffer(false);
                  setSelectedBookId(undefined);
                  setActionError(undefined);
                }}>
                  Keep current offer
                </Button>
              </div>
            </div>
          ) : (
            <Button
              variant="secondary"
              className="mt-3"
              disabled={busy !== undefined}
              onClick={() => setChangingOffer(true)}
            >
              Change this offer
            </Button>
          )}
        </Card>
      )}

      <Card>
        <h2 className="font-display text-xl font-semibold text-navy">History</h2>
        <ol className="mt-3 space-y-2 text-sm text-navy">
          {data.events.map((event, index) => (
            <li key={index} className="flex justify-between gap-3">
              <span>
                {EVENT_LABELS[event.type]} · {nameOf(event.userId)}
              </span>
              <time dateTime={event.at} className="shrink-0 text-slate">
                {new Date(event.at).toLocaleString()}
              </time>
            </li>
          ))}
        </ol>
      </Card>
    </div>
  );
}
