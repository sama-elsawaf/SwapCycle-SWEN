import { afterEach, describe, expect, it, vi } from 'vitest';

import {
  closeDispute,
  disputeEvidenceUrl,
  getDispute,
  getModerationQueue,
  reportProblem,
  uploadDisputeEvidence,
} from './disputes';
import { callAt, errorBody, jsonResponse, mockFetch } from './testUtils';

const EXCHANGE = '11111111-1111-4111-8111-111111111111';
const TRANSFER = '22222222-2222-4222-8222-222222222222';
const DISPUTE = '33333333-3333-4333-8333-333333333333';
const PHOTO = '44444444-4444-4444-8444-444444444444';

afterEach(() => {
  vi.unstubAllGlobals();
});

describe('disputes api', () => {
  it('reports a problem as JSON with credentials', async () => {
    const fetchMock = mockFetch(jsonResponse(201, { data: { id: DISPUTE } }));
    await reportProblem(EXCHANGE, { transferId: TRANSFER, kind: 'NOT_RECEIVED', description: 'Never arrived.' });
    const { url, init } = callAt(fetchMock);
    expect(url).toBe(`/api/exchanges/${EXCHANGE}/disputes`);
    expect(init.method).toBe('POST');
    expect(init.credentials).toBe('include');
    expect(JSON.parse(init.body as string)).toEqual({
      transferId: TRANSFER,
      kind: 'NOT_RECEIVED',
      description: 'Never arrived.',
    });
  });

  it('refuses ids that cannot be ids without a request', async () => {
    const fetchMock = mockFetch(jsonResponse(200, { data: {} }));
    await expect(getDispute(EXCHANGE, '../../moderation/disputes')).rejects.toMatchObject({ status: 404 });
    expect(fetchMock).not.toHaveBeenCalled();
  });

  it('uploads evidence as multipart field "file" and checks the type first', async () => {
    const fetchMock = mockFetch(jsonResponse(201, { data: { id: PHOTO } }));
    const photo = new File(['x'], 'p.png', { type: 'image/png' });
    await uploadDisputeEvidence(EXCHANGE, DISPUTE, photo);
    const { url, init } = callAt(fetchMock);
    expect(url).toBe(`/api/exchanges/${EXCHANGE}/disputes/${DISPUTE}/evidence`);
    expect((init.body as FormData).get('file')).toBeInstanceOf(File);

    const gif = new File(['x'], 'p.gif', { type: 'image/gif' });
    await expect(uploadDisputeEvidence(EXCHANGE, DISPUTE, gif)).rejects.toMatchObject({ code: 'VALIDATION_FAILED' });
    expect(fetchMock).toHaveBeenCalledTimes(1);
  });

  it('builds evidence URLs through the authorised route', () => {
    expect(disputeEvidenceUrl(EXCHANGE, DISPUTE, PHOTO)).toBe(
      `/api/exchanges/${EXCHANGE}/disputes/${DISPUTE}/evidence/${PHOTO}`,
    );
  });

  it('pages the moderation queue with a status filter', async () => {
    const fetchMock = mockFetch(jsonResponse(200, { data: { items: [], page: 2, pageSize: 20, total: 0 } }));
    await getModerationQueue({ status: 'RESOLVED', page: 2, pageSize: 20 });
    const { url } = callAt(fetchMock);
    expect(url).toContain('/api/moderation/disputes?');
    expect(url).toContain('status=RESOLVED');
    expect(url).toContain('page=2');
  });

  it('passes the server error on, e.g. 403 for a reader on moderation routes', async () => {
    mockFetch(jsonResponse(403, errorBody('FORBIDDEN', 'Moderators only.')));
    await expect(closeDispute(DISPUTE, { outcome: 'RESOLVED', resolution: 'Book returned.' })).rejects.toMatchObject({
      status: 403,
      code: 'FORBIDDEN',
    });
  });
});
