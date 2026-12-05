import { useCallback, useEffect, useRef, useState } from 'react';

import { getUnreadCount } from '../api/notifications';

/** Fired when notifications were read, so the nav badge can update straight away. */
const NOTIFICATIONS_CHANGED = 'swapcycle:notifications-changed';

export function announceNotificationsChanged(): void {
  window.dispatchEvent(new Event(NOTIFICATIONS_CHANGED));
}

/**
 * The number for the unread badge. Checks again every minute and whenever
 * announceNotificationsChanged() is called. If a check fails (offline, session
 * ended) the last number stays on screen.
 */
export function useUnreadCount(intervalMs = 60_000): number {
  const [count, setCount] = useState(0);
  const mounted = useRef(true);

  const refresh = useCallback(() => {
    getUnreadCount().then(
      (value) => {
        if (mounted.current) setCount(value);
      },
      () => {
        /* keep the last number */
      },
    );
  }, []);

  useEffect(() => {
    mounted.current = true;
    refresh();
    const timer = window.setInterval(refresh, intervalMs);
    window.addEventListener(NOTIFICATIONS_CHANGED, refresh);
    return () => {
      mounted.current = false;
      window.clearInterval(timer);
      window.removeEventListener(NOTIFICATIONS_CHANGED, refresh);
    };
  }, [refresh, intervalMs]);

  return count;
}
