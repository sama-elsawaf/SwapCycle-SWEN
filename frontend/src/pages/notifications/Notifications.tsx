import { useState } from 'react';
import { Link } from 'react-router-dom';

import { listNotifications, markAllNotificationsRead, markNotificationRead } from '../../api/notifications';
import type { AppNotification, NotificationType } from '../../api/notifications';
import Badge from '../../components/ui/Badge';
import Button from '../../components/ui/Button';
import Card from '../../components/ui/Card';
import { useAsync } from '../../hooks/useAsync';
import { announceNotificationsChanged } from '../../hooks/useUnreadCount';
import { errorMessage } from '../../utils/errors';
import { Alert, EmptyState, LoadingState, PageHeading, Pagination, linkClass } from '../PageParts';

const PAGE_SIZE = 20;

const TYPE_LABELS: Record<NotificationType, string> = {
  WANTED_BOOK_LISTED: 'Wish list',
  NEW_MATCH: 'New swap',
  NEW_MESSAGE: 'Message',
  PROPOSAL_RECEIVED: 'Exchange',
  PROPOSAL_ACCEPTED: 'Exchange',
  PROPOSAL_ACTIVATED: 'Exchange',
  PROPOSAL_REJECTED: 'Exchange',
  PROPOSAL_WITHDRAWN: 'Exchange',
  PROPOSAL_REVISED: 'Exchange',
  PROPOSAL_EXPIRED: 'Exchange',
};

/** Where a notification leads. Messages open the chat; other exchange alerts open the exchange. */
function targetOf(notification: AppNotification): { to: string; label: string } | undefined {
  if (notification.type === 'NEW_MESSAGE' && notification.exchangeId) {
    return { to: `/exchanges/${notification.exchangeId}/chat`, label: 'Open chat' };
  }
  if (notification.exchangeId) return { to: `/exchanges/${notification.exchangeId}`, label: 'View exchange' };
  if (notification.copyId) return { to: `/books/${notification.copyId}`, label: 'View book' };
  if (notification.type === 'NEW_MATCH') return { to: '/matches', label: 'See suggested swaps' };
  return undefined;
}

const tabClass = (active: boolean) =>
  'rounded-full border px-4 py-2 text-sm font-medium focus-visible:outline focus-visible:outline-2 ' +
  'focus-visible:outline-offset-2 focus-visible:outline-rose-deep ' +
  (active ? 'border-rose-deep bg-pink-light text-navy-deep' : 'border-soft bg-white text-navy hover:bg-pink-light');

/** Alerts for wanted books, new swaps, exchange changes and chat messages. */
export default function Notifications() {
  const [unreadOnly, setUnreadOnly] = useState(false);
  const [page, setPage] = useState(1);
  const { data, error, loading, reload, setData } = useAsync(
    () => listNotifications({ page, pageSize: PAGE_SIZE, unread: unreadOnly }),
    [page, unreadOnly],
  );
  const [busy, setBusy] = useState(false);
  const [actionError, setActionError] = useState<string>();

  function chooseFilter(onlyUnread: boolean) {
    setUnreadOnly(onlyUnread);
    setPage(1);
  }

  async function markRead(notification: AppNotification) {
    if (notification.read) return;
    setActionError(undefined);
    try {
      await markNotificationRead(notification.id);
      setData((current) => {
        if (!current) return current;
        if (unreadOnly) {
          return {
            ...current,
            items: current.items.filter((item) => item.id !== notification.id),
            total: Math.max(0, current.total - 1),
          };
        }
        return {
          ...current,
          items: current.items.map((item) => (item.id === notification.id ? { ...item, read: true } : item)),
        };
      });
      announceNotificationsChanged();
    } catch (failure) {
      setActionError(errorMessage(failure));
      reload();
    }
  }

  async function markAllRead() {
    setBusy(true);
    setActionError(undefined);
    try {
      await markAllNotificationsRead();
      announceNotificationsChanged();
      reload();
    } catch (failure) {
      setActionError(errorMessage(failure));
    } finally {
      setBusy(false);
    }
  }

  const items = data?.items ?? [];

  return (
    <div className="mx-auto max-w-2xl">
      <PageHeading
        title="Notifications"
        subtitle="Wanted books, new swaps, changes to your exchanges and messages."
        action={
          <Button variant="secondary" loading={busy} disabled={busy} onClick={() => void markAllRead()}>
            Mark all as read
          </Button>
        }
      />

      <div role="group" aria-label="Show" className="mb-4 flex gap-2">
        <button type="button" aria-pressed={!unreadOnly} className={tabClass(!unreadOnly)} onClick={() => chooseFilter(false)}>
          All
        </button>
        <button type="button" aria-pressed={unreadOnly} className={tabClass(unreadOnly)} onClick={() => chooseFilter(true)}>
          Unread
        </button>
      </div>

      <div className="space-y-4">
        {actionError && <Alert tone="error">{actionError}</Alert>}
        {loading && !data && <LoadingState label="Loading notifications…" />}
        {error !== undefined && !loading && <Alert tone="error">{errorMessage(error)}</Alert>}
        {data && items.length === 0 && (
          <EmptyState title={unreadOnly ? 'No unread notifications' : 'No notifications yet'}>
            We will tell you here when a book you want is listed, a swap is suggested, an exchange changes or someone
            sends you a message.
          </EmptyState>
        )}

        {items.length > 0 && (
          <ul className="space-y-3">
            {items.map((notification) => {
              const target = targetOf(notification);
              return (
                <li key={notification.id}>
                  <Card className={notification.read ? '' : 'ring-2 ring-rose'}>
                    <div className="flex flex-wrap items-start justify-between gap-3">
                      <div className="min-w-0">
                        <div className="flex flex-wrap items-center gap-2">
                          {!notification.read && <Badge tone="success">New</Badge>}
                          <p className="text-xs font-semibold uppercase tracking-wide text-slate">
                            {TYPE_LABELS[notification.type]}
                          </p>
                        </div>
                        {/* Plain text only: React escapes it. */}
                        <p className={`mt-1 break-words text-navy ${notification.read ? '' : 'font-semibold'}`}>
                          {notification.message}
                        </p>
                        <time dateTime={notification.createdAt} className="mt-1 block text-sm text-slate">
                          {new Date(notification.createdAt).toLocaleString()}
                        </time>
                        {target && (
                          <Link
                            to={target.to}
                            onClick={() => void markRead(notification)}
                            className={`${linkClass} mt-2 inline-block text-sm`}
                          >
                            {target.label}
                          </Link>
                        )}
                      </div>
                      {!notification.read && (
                        <Button
                          variant="ghost"
                          aria-label={`Mark as read: ${notification.message}`}
                          onClick={() => void markRead(notification)}
                        >
                          Mark as read
                        </Button>
                      )}
                    </div>
                  </Card>
                </li>
              );
            })}
          </ul>
        )}
      </div>

      <Pagination page={page} pageSize={PAGE_SIZE} total={data?.total ?? 0} onChange={setPage} />
    </div>
  );
}
