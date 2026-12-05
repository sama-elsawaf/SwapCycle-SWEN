import { fireEvent, render, screen, waitFor } from '@testing-library/react';
import { MemoryRouter, Route, Routes } from 'react-router-dom';
import { beforeEach, describe, expect, it, vi } from 'vitest';

import { ApiError } from '../../api/client';
import * as chatApi from '../../api/chat';
import * as proposalsApi from '../../api/proposals';
import { makeUser } from '../../utils/testHelpers';
import ExchangeChat from './ExchangeChat';

vi.mock('../../api/chat', async (importOriginal) => ({
  ...(await importOriginal<typeof import('../../api/chat')>()),
  listMessages: vi.fn(),
  sendMessage: vi.fn(),
}));
vi.mock('../../api/proposals', () => ({ getExchange: vi.fn() }));
vi.mock('../../hooks/useAuth', () => ({
  useAuth: () => ({ user: makeUser(), status: 'authenticated' }),
}));

const listMessages = vi.mocked(chatApi.listMessages);
const sendMessage = vi.mocked(chatApi.sendMessage);
const getExchange = vi.mocked(proposalsApi.getExchange);

const exchangeWith = (status: string) =>
  ({
    id: 'ex1',
    status,
    participants: [
      { user: { id: makeUser().id, displayName: 'Me' } },
      { user: { id: 'other', displayName: 'Ali' } },
    ],
  }) as never;

const message = (id: string, body: string, mine = false) => ({
  id,
  senderName: mine ? 'Me' : 'Ali',
  body,
  mine,
  createdAt: '2026-12-05T09:00:00Z',
});

const page = (items: ReturnType<typeof message>[]) => ({ items, page: 1, pageSize: 50, total: items.length });

function renderChat() {
  return render(
    <MemoryRouter initialEntries={['/exchanges/ex1/chat']}>
      <Routes>
        <Route path="/exchanges/:exchangeId/chat" element={<ExchangeChat />} />
      </Routes>
    </MemoryRouter>,
  );
}

describe('ExchangeChat', () => {
  beforeEach(() => {
    vi.resetAllMocks();
    getExchange.mockResolvedValue(exchangeWith('ACTIVE'));
    listMessages.mockResolvedValue(page([]));
  });

  it('shows messages oldest first', async () => {
    // The server sends newest first.
    listMessages.mockResolvedValue(page([message('2', 'Tuesday works'), message('1', 'Hi Ali', true)]));
    renderChat();
    const log = await screen.findByRole('log');
    await waitFor(() => expect(log.textContent).toContain('Tuesday works'));
    expect(log.textContent!.indexOf('Hi Ali')).toBeLessThan(log.textContent!.indexOf('Tuesday works'));
  });

  it('invites you to say hello when there are no messages', async () => {
    renderChat();
    expect(await screen.findByText(/No messages yet/)).toBeInTheDocument();
  });

  it('sends the message, clears the box and shows it', async () => {
    sendMessage.mockResolvedValue(message('5', 'See you there', true));
    renderChat();
    const box = await screen.findByLabelText('Message', { exact: true });
    fireEvent.change(box, { target: { value: 'See you there' } });
    fireEvent.click(screen.getByRole('button', { name: 'Send' }));
    expect(await screen.findByText('See you there')).toBeInTheDocument();
    expect(sendMessage).toHaveBeenCalledTimes(1);
    expect(sendMessage.mock.calls[0][0]).toBe('ex1');
    expect(box).toHaveValue('');
  });

  it('keeps the text and shows the server message when sending fails', async () => {
    sendMessage.mockRejectedValue(new ApiError(409, 'CONFLICT', 'This exchange is closed, so the chat is read-only.'));
    renderChat();
    const box = await screen.findByLabelText('Message', { exact: true });
    fireEvent.change(box, { target: { value: 'too late' } });
    fireEvent.click(screen.getByRole('button', { name: 'Send' }));
    expect(await screen.findByRole('alert')).toHaveTextContent('closed, so the chat is read-only');
    expect(box).toHaveValue('too late');
  });

  it('turns Send off for empty and too-long messages', async () => {
    renderChat();
    const box = await screen.findByLabelText('Message', { exact: true });
    const send = screen.getByRole('button', { name: 'Send' });
    expect(send).toBeDisabled();
    fireEvent.change(box, { target: { value: 'a'.repeat(chatApi.MAX_MESSAGE_LENGTH + 1) } });
    expect(send).toBeDisabled();
  });

  it('is read-only for a closed exchange but still shows the history', async () => {
    getExchange.mockResolvedValue(exchangeWith('COMPLETED'));
    listMessages.mockResolvedValue(page([message('1', 'Thanks for the swap!')]));
    renderChat();
    expect(await screen.findByText('Thanks for the swap!')).toBeInTheDocument();
    expect(screen.getByText(/chat is read-only/)).toBeInTheDocument();
    expect(screen.queryByRole('button', { name: 'Send' })).not.toBeInTheDocument();
  });

  it('shows "Chat not found" when the exchange is not yours', async () => {
    getExchange.mockRejectedValue(new ApiError(404, 'NOT_FOUND', 'Exchange not found.'));
    renderChat();
    expect(await screen.findByText('Chat not found')).toBeInTheDocument();
  });

  it('shows message text literally and never as HTML', async () => {
    listMessages.mockResolvedValue(page([message('1', '<b>bold?</b><img src=x>')]));
    renderChat();
    const log = await screen.findByRole('log');
    await waitFor(() => expect(log.textContent).toContain('<b>bold?</b>'));
    expect(log.querySelector('b, img')).toBeNull();
  });
});
