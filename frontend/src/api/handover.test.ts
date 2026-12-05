import { afterEach, describe, expect, it, vi } from 'vitest';

import {
  chooseMeetingPoint,
  confirmHandover,
  createHandoverCode,
  getHandover,
  getMeeting,
  listMeetingPoints,
  proposeTime,
  voteForTime,
} from './handover';
import { callAt, jsonResponse, mockFetch } from './testUtils';

const EXCHANGE = '11111111-1111-4111-8111-111111111111';
const TRANSFER = '22222222-2222-4222-8222-222222222222';
const OPTION = '33333333-3333-4333-8333-333333333333';

afterEach(() => {
  vi.unstubAllGlobals();
});

describe('handover api', () => {
  it('lists the meeting points', async () => {
    const fetchMock = mockFetch(jsonResponse(200, { data: [] }));
    await expect(listMeetingPoints()).resolves.toEqual([]);
    const { url, init } = callAt(fetchMock);
    expect(url).toBe('/api/meeting-points');
    expect(init.credentials).toBe('include');
  });

  it('gets the meeting for an exchange', async () => {
    const fetchMock = mockFetch(jsonResponse(200, { data: { exchangeId: EXCHANGE } }));
    await getMeeting(EXCHANGE);
    expect(callAt(fetchMock).url).toBe(`/api/exchanges/${EXCHANGE}/meeting`);
  });

  it('refuses ids that cannot be ids without calling the server', async () => {
    const fetchMock = mockFetch();
    await expect(getMeeting('../users/me')).rejects.toMatchObject({ status: 404, code: 'NOT_FOUND' });
    await expect(getHandover('nope')).rejects.toMatchObject({ status: 404 });
    await expect(voteForTime(EXCHANGE, '../x')).rejects.toMatchObject({ status: 404 });
    await expect(createHandoverCode(EXCHANGE, '1 2')).rejects.toMatchObject({ status: 404 });
    expect(fetchMock).not.toHaveBeenCalled();
  });

  it('chooses a meeting point with PATCH', async () => {
    const fetchMock = mockFetch(jsonResponse(200, { data: {} }));
    await chooseMeetingPoint(EXCHANGE, 2);
    const { url, init } = callAt(fetchMock);
    expect(url).toBe(`/api/exchanges/${EXCHANGE}/meeting`);
    expect(init.method).toBe('PATCH');
    expect(JSON.parse(init.body as string)).toEqual({ meetingPointId: 2 });
  });

  it('proposes a time and votes for one', async () => {
    const fetchMock = mockFetch(jsonResponse(201, { data: {} }), jsonResponse(200, { data: {} }));
    await proposeTime(EXCHANGE, '2026-12-06T10:00:00Z');
    expect(callAt(fetchMock, 0).url).toBe(`/api/exchanges/${EXCHANGE}/meeting/times`);
    expect(JSON.parse(callAt(fetchMock, 0).init.body as string)).toEqual({ startsAt: '2026-12-06T10:00:00Z' });
    await voteForTime(EXCHANGE, OPTION);
    expect(callAt(fetchMock, 1).url).toBe(`/api/exchanges/${EXCHANGE}/meeting/times/${OPTION}/vote`);
    expect(callAt(fetchMock, 1).init.method).toBe('POST');
  });

  it('asks for a code and confirms one', async () => {
    const fetchMock = mockFetch(jsonResponse(201, { data: { code: '123456', expiresAt: 'x' } }), jsonResponse(200, { data: {} }));
    await expect(createHandoverCode(EXCHANGE, TRANSFER)).resolves.toEqual({ code: '123456', expiresAt: 'x' });
    expect(callAt(fetchMock, 0).url).toBe(`/api/exchanges/${EXCHANGE}/handover/transfers/${TRANSFER}/code`);
    await confirmHandover(EXCHANGE, TRANSFER, '123456');
    expect(callAt(fetchMock, 1).url).toBe(`/api/exchanges/${EXCHANGE}/handover/transfers/${TRANSFER}/confirm`);
    expect(JSON.parse(callAt(fetchMock, 1).init.body as string)).toEqual({ code: '123456' });
  });

  it('does not send a code that is not 6 digits', async () => {
    const fetchMock = mockFetch();
    await expect(confirmHandover(EXCHANGE, TRANSFER, '12345')).rejects.toMatchObject({ status: 400, code: 'VALIDATION_FAILED' });
    await expect(confirmHandover(EXCHANGE, TRANSFER, '12ab56')).rejects.toMatchObject({ status: 400 });
    expect(fetchMock).not.toHaveBeenCalled();
  });
});
