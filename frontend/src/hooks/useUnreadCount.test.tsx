import { render, screen, waitFor } from '@testing-library/react';
import { MemoryRouter } from 'react-router-dom';
import { beforeEach, describe, expect, it, vi } from 'vitest';

import * as api from '../api/notifications';
import NotificationsNavLink from '../components/layout/NotificationsNavLink';
import { announceNotificationsChanged } from './useUnreadCount';

vi.mock('../api/notifications', async (importOriginal) => ({
  ...(await importOriginal<typeof import('../api/notifications')>()),
  getUnreadCount: vi.fn(),
}));
const getUnreadCount = vi.mocked(api.getUnreadCount);

const renderLink = () =>
  render(
    <MemoryRouter>
      <NotificationsNavLink className={() => 'link'} />
    </MemoryRouter>,
  );

describe('NotificationsNavLink', () => {
  beforeEach(() => vi.resetAllMocks());

  it('shows the unread number', async () => {
    getUnreadCount.mockResolvedValue(3 as never);
    renderLink();
    expect(await screen.findByText('3')).toBeInTheDocument();
  });

  it('shows nothing extra when there is nothing unread', async () => {
    getUnreadCount.mockResolvedValue(0 as never);
    renderLink();
    await waitFor(() => expect(getUnreadCount).toHaveBeenCalled());
    expect(screen.getByRole('link')).toHaveTextContent(/^Notifications$/);
  });

  it('caps big numbers at 99+', async () => {
    getUnreadCount.mockResolvedValue(250 as never);
    renderLink();
    expect(await screen.findByText('99+')).toBeInTheDocument();
  });

  it('refreshes when the notifications page announces a change', async () => {
    getUnreadCount.mockResolvedValueOnce(2 as never).mockResolvedValue(0 as never);
    renderLink();
    expect(await screen.findByText('2')).toBeInTheDocument();
    announceNotificationsChanged();
    await waitFor(() => expect(screen.queryByText('2')).not.toBeInTheDocument());
  });
});
