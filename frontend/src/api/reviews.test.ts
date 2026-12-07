import { afterEach, describe, expect, it, vi } from 'vitest';

import { getExchangeReviews, getReaderReviews, leaveReview } from './reviews';
import { callAt, errorBody, jsonResponse, mockFetch } from './testUtils';

const EXCHANGE = '11111111-1111-4111-8111-111111111111';
const TRANSFER = '22222222-2222-4222-8222-222222222222';
const READER = '33333333-3333-4333-8333-333333333333';

afterEach(() => {
  vi.unstubAllGlobals();
});

describe('reviews api', () => {
  it('gets who you can review in an exchange, with credentials', async () => {
    const fetchMock = mockFetch(jsonResponse(200, { data: { targets: [] } }));
    await expect(getExchangeReviews(EXCHANGE)).resolves.toEqual({ targets: [] });
    const { url, init } = callAt(fetchMock);
    expect(url).toBe(`/api/exchanges/${EXCHANGE}/reviews`);
    expect(init.credentials).toBe('include');
  });

  it('posts a review as JSON', async () => {
    const fetchMock = mockFetch(jsonResponse(201, { data: { id: 'r1', rating: 5 } }));
    await leaveReview(EXCHANGE, { transferId: TRANSFER, rating: 5, comment: 'Great' });
    const { url, init } = callAt(fetchMock);
    expect(url).toBe(`/api/exchanges/${EXCHANGE}/reviews`);
    expect(init.method).toBe('POST');
    expect(JSON.parse(init.body as string)).toEqual({ transferId: TRANSFER, rating: 5, comment: 'Great' });
  });

  it('passes the server error on, e.g. a second review', async () => {
    mockFetch(jsonResponse(409, errorBody('CONFLICT', 'You have already reviewed Ali for this exchange.')));
    await expect(leaveReview(EXCHANGE, { transferId: TRANSFER, rating: 3 })).rejects.toMatchObject({
      status: 409,
      message: 'You have already reviewed Ali for this exchange.',
    });
  });

  it('pages through a reader’s reviews', async () => {
    const fetchMock = mockFetch(jsonResponse(200, { data: { items: [], page: 2, pageSize: 10, total: 0 } }));
    await getReaderReviews(READER, { page: 2, pageSize: 10 });
    expect(callAt(fetchMock).url).toBe(`/api/users/${READER}/reviews?page=2&pageSize=10`);
  });

  it('refuses ids that cannot be ids without calling the server', async () => {
    const fetchMock = mockFetch();
    await expect(getExchangeReviews('../users/me')).rejects.toMatchObject({ status: 404 });
    await expect(getReaderReviews('me')).rejects.toMatchObject({ status: 404 });
    await expect(leaveReview('x', { transferId: TRANSFER, rating: 5 })).rejects.toMatchObject({ status: 404 });
    expect(fetchMock).not.toHaveBeenCalled();
  });
});
