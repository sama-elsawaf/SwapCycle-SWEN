import { fireEvent, render, screen, waitFor } from '@testing-library/react';
import { MemoryRouter } from 'react-router-dom';
import { beforeEach, describe, expect, it, vi } from 'vitest';

import { ApiError } from '../../api/client';
import * as api from '../../api/notifications';
import Notifications from './Notifications';

vi.mock('../../api/notifications', async (importOriginal) => ({
  ...(await importOriginal<typeof import('../../api/notifications')>()),
  listNotifications: vi.fn(),
  markNotificationRead: vi.fn(),
  markAllNotificationsRead: vi.fn(),
}));

const listNotifications = vi.mocked(api.listNotifications);
const markNotificationRead = vi.mocked(api.markNotificationRead);
const markAllNotificationsRead = vi.mocked(api.markAllNotificationsRead);

const note = (id: string, type: string, message: string, extra: object = {}) =>
  ({ id, type, message, exchangeId: null, copyId: null, read: false, createdAt: '2026-12-05T08:00:00Z', ...extra }) as never;

const page = (items: unknown[]) => ({ items, page: 1, pageSize: 20, total: items.length }) as never;

const sample = () => [
  note('n1', 'NEW_MESSAGE', 'Ali sent you a message.', { exchangeId: 'ex1' }),
  note('n2', 'PROPOSAL_ACCEPTED', 'A reader accepted your exchange.', { exchangeId: 'ex2' }),
  note('n3', 'WANTED_BOOK_LISTED', 'A wanted book was listed.', { copyId: 'c1', read: true }),
];

const renderPage = () =>
  render(
    <MemoryRouter>
      <Notifications />
    </MemoryRouter>,
  );

describe('Notifications', () => {
  beforeEach(() => {
    vi.resetAllMocks();
    listNotifications.mockResolvedValue(page(sample()));
    markNotificationRead.mockResolvedValue(undefined as never);
    markAllNotificationsRead.mockResolvedValue(undefined as never);
  });

  it('lists notifications and links each one to the right place', async () => {
    renderPage();
    expect(await screen.findByText('Ali sent you a message.')).toBeInTheDocument();
    expect(screen.getByRole('link', { name: 'Open chat' })).toHaveAttribute('href', '/exchanges/ex1/chat');
    expect(screen.getByRole('link', { name: 'View exchange' })).toHaveAttribute('href', '/exchanges/ex2');
    expect(screen.getByRole('link', { name: 'View book' })).toHaveAttribute('href', '/books/c1');
    expect(screen.getAllByText('New')).toHaveLength(2);
  });

  it('marks one notification as read', async () => {
    renderPage();
    fireEvent.click(await screen.findByRole('button', { name: 'Mark as read: Ali sent you a message.' }));
    expect(markNotificationRead).toHaveBeenCalledWith('n1');
    await waitFor(() => expect(screen.getAllByText('New')).toHaveLength(1));
  });

  it('marks everything as read', async () => {
    renderPage();
    await screen.findByText('Ali sent you a message.');
    // After "mark all", the page asks the server again and gets everything as read.
    listNotifications.mockResolvedValue(
      page([
        note('n1', 'NEW_MESSAGE', 'Ali sent you a message.', { exchangeId: 'ex1', read: true }),
        note('n2', 'PROPOSAL_ACCEPTED', 'A reader accepted your exchange.', { exchangeId: 'ex2', read: true }),
      ]),
    );
    fireEvent.click(screen.getByRole('button', { name: 'Mark all as read' }));
    expect(markAllNotificationsRead).toHaveBeenCalledTimes(1);
    await waitFor(() => expect(screen.queryByText('New')).not.toBeInTheDocument());
  });

  it('asks the server for unread ones only on the Unread tab', async () => {
    renderPage();
    await screen.findByText('Ali sent you a message.');
    fireEvent.click(screen.getByRole('button', { name: 'Unread' }));
    await waitFor(() =>
      expect(listNotifications).toHaveBeenLastCalledWith(expect.objectContaining({ unread: true })),
    );
  });

  it('shows friendly empty states', async () => {
    listNotifications.mockResolvedValue(page([]));
    renderPage();
    expect(await screen.findByText('No notifications yet')).toBeInTheDocument();
    fireEvent.click(screen.getByRole('button', { name: 'Unread' }));
    expect(await screen.findByText('No unread notifications')).toBeInTheDocument();
  });

  it('shows the error when the list cannot load', async () => {
    listNotifications.mockRejectedValue(new ApiError(500, 'INTERNAL', 'Something went wrong.'));
    renderPage();
    expect(await screen.findByRole('alert')).toHaveTextContent('Something went wrong.');
  });

  it('shows message text literally and never as HTML', async () => {
    listNotifications.mockResolvedValue(page([note('n1', 'NEW_MATCH', '<b>hi</b><img src=x>')]));
    const { container } = renderPage();
    expect(await screen.findByText('<b>hi</b><img src=x>')).toBeInTheDocument();
    expect(container.querySelector('b, img')).toBeNull();
  });
});
