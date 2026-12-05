import { afterEach, describe, expect, it, vi } from 'vitest';
import {
  getUnreadCount,
  listNotifications,
  markAllNotificationsRead,
  markNotificationRead,
} from './notifications';
import { callAt, errorBody, jsonResponse, mockFetch } from './testUtils';

const NOTIFICATION_ID = '9c1d2e3f-4a5b-4c6d-8e7f-0a1b2c3d4e5f';

afterEach(() => {
  vi.unstubAllGlobals();
});

describe('notifications', () => {
  it('lists notifications with no filters by default', async () => {
    const page = { items: [], page: 1, pageSize: 20, total: 0 };
    const fetchMock = mockFetch(jsonResponse(200, { data: page }));
    await expect(listNotifications()).resolves.toEqual(page);
    expect(callAt(fetchMock).url).toBe('/api/notifications');
  });

  it('asks only for unread ones when told to', async () => {
    const fetchMock = mockFetch(jsonResponse(200, { data: { items: [], page: 1, pageSize: 5, total: 0 } }));
    await listNotifications({ unread: true, pageSize: 5 });
    expect(callAt(fetchMock).url).toBe('/api/notifications?pageSize=5&unread=true');
  });

  it('leaves unread out when it is false', async () => {
    const fetchMock = mockFetch(jsonResponse(200, { data: { items: [], page: 1, pageSize: 20, total: 0 } }));
    await listNotifications({ unread: false });
    expect(callAt(fetchMock).url).toBe('/api/notifications');
  });

  it('returns the unread count as a number', async () => {
    const fetchMock = mockFetch(jsonResponse(200, { data: { count: 4 } }));
    await expect(getUnreadCount()).resolves.toBe(4);
    expect(callAt(fetchMock).url).toBe('/api/notifications/unread-count');
  });

  it('marks one notification as read', async () => {
    const fetchMock = mockFetch(jsonResponse(204));
    await expect(markNotificationRead(NOTIFICATION_ID)).resolves.toBeUndefined();
    const { url, init } = callAt(fetchMock);
    expect(url).toBe(`/api/notifications/${NOTIFICATION_ID}/read`);
    expect(init.method).toBe('POST');
  });

  it("someone else's notification is NOT_FOUND", async () => {
    mockFetch(jsonResponse(404, errorBody('NOT_FOUND', 'Notification not found.')));
    await expect(markNotificationRead(NOTIFICATION_ID)).rejects.toMatchObject({ status: 404 });
  });

  it('marks all as read and returns how many changed', async () => {
    const fetchMock = mockFetch(jsonResponse(200, { data: { updated: 3 } }));
    await expect(markAllNotificationsRead()).resolves.toBe(3);
    const { url, init } = callAt(fetchMock);
    expect(url).toBe('/api/notifications/read-all');
    expect(init.method).toBe('POST');
  });
});
