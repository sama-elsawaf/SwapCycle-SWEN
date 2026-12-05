import { afterEach, describe, expect, it, vi } from 'vitest';
import { MAX_MESSAGE_LENGTH, checkMessageBody, listMessages, sendMessage } from './chat';
import { callAt, errorBody, jsonResponse, mockFetch } from './testUtils';

const EXCHANGE_ID = '3f2b8c1e-5d44-4b8e-9a0a-1c2d3e4f5a6b';

afterEach(() => {
  vi.unstubAllGlobals();
});

describe('chat', () => {
  it('lists messages for an exchange with pagination', async () => {
    const page = { items: [], page: 2, pageSize: 10, total: 0 };
    const fetchMock = mockFetch(jsonResponse(200, { data: page }));
    await expect(listMessages(EXCHANGE_ID, { page: 2, pageSize: 10 })).resolves.toEqual(page);
    const { url, init } = callAt(fetchMock);
    expect(url).toBe(`/api/exchanges/${EXCHANGE_ID}/messages?page=2&pageSize=10`);
    expect(init.method).toBe('GET');
  });

  it('sends a message as JSON and returns it', async () => {
    const message = { id: '7', senderName: 'Sara', body: 'Hi!', mine: true, createdAt: '2026-12-05T10:00:00Z' };
    const fetchMock = mockFetch(jsonResponse(201, { data: message }));
    await expect(sendMessage(EXCHANGE_ID, 'Hi!')).resolves.toEqual(message);
    const { url, init } = callAt(fetchMock);
    expect(url).toBe(`/api/exchanges/${EXCHANGE_ID}/messages`);
    expect(init.method).toBe('POST');
    expect(JSON.parse(init.body as string)).toEqual({ body: 'Hi!' });
  });

  it('refuses empty and too-long messages without calling the server', async () => {
    const fetchMock = mockFetch();
    await expect(sendMessage(EXCHANGE_ID, '   ')).rejects.toMatchObject({ code: 'VALIDATION_FAILED' });
    await expect(sendMessage(EXCHANGE_ID, 'a'.repeat(MAX_MESSAGE_LENGTH + 1))).rejects.toMatchObject({
      code: 'VALIDATION_FAILED',
    });
    expect(fetchMock).toHaveBeenCalledTimes(0);
  });

  it('counts characters, not bytes', () => {
    expect(checkMessageBody('é'.repeat(MAX_MESSAGE_LENGTH))).toBeNull();
    expect(checkMessageBody('😀'.repeat(MAX_MESSAGE_LENGTH))).toBeNull();
    expect(checkMessageBody('a'.repeat(MAX_MESSAGE_LENGTH + 1))).not.toBeNull();
  });

  it('shows a closed exchange as CONFLICT', async () => {
    mockFetch(jsonResponse(409, errorBody('CONFLICT', 'This exchange is closed, so the chat is read-only.')));
    await expect(sendMessage(EXCHANGE_ID, 'Hello')).rejects.toMatchObject({ status: 409, code: 'CONFLICT' });
  });

  it('keeps Retry-After when sending too fast', async () => {
    mockFetch(jsonResponse(429, errorBody('RATE_LIMITED', 'Slow down'), { 'Retry-After': '20' }));
    await expect(sendMessage(EXCHANGE_ID, 'Hello')).rejects.toMatchObject({
      code: 'RATE_LIMITED',
      retryAfterSeconds: 20,
    });
  });

  it('a non-participant gets NOT_FOUND', async () => {
    mockFetch(jsonResponse(404, errorBody('NOT_FOUND', 'Exchange not found.')));
    await expect(listMessages(EXCHANGE_ID)).rejects.toMatchObject({ status: 404, code: 'NOT_FOUND' });
  });
});
