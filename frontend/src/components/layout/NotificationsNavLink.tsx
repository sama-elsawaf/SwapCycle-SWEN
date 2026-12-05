import { NavLink } from 'react-router-dom';

import { useUnreadCount } from '../../hooks/useUnreadCount';

/** The "Notifications" link in the nav bar, with a badge when something is unread. */
export default function NotificationsNavLink({
  className,
}: {
  className: (state: { isActive: boolean }) => string;
}) {
  const count = useUnreadCount();
  return (
    <NavLink to="/notifications" className={className}>
      Notifications
      {count > 0 && (
        <span className="ml-2 inline-flex min-w-[1.25rem] items-center justify-center rounded-full bg-navy px-1.5 text-xs font-semibold text-white">
          {count > 99 ? '99+' : count}
          <span className="sr-only"> unread</span>
        </span>
      )}
    </NavLink>
  );
}
