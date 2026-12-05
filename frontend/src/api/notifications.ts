// Notifications: alerts for wanted books, new matches, proposal changes and
// chat messages. Only ever your own.
import { api, seg } from './client';
import type { Page, PageParams } from './types';

export const NOTIFICATION_TYPES = [
  'WANTED_BOOK_LISTED',
  'NEW_MATCH',
  'NEW_MESSAGE',
  'PROPOSAL_RECEIVED',
  'PROPOSAL_ACCEPTED',
  'PROPOSAL_ACTIVATED',
  'PROPOSAL_REJECTED',
  'PROPOSAL_WITHDRAWN',
  'PROPOSAL_REVISED',
  'PROPOSAL_EXPIRED',
] as const;
export type NotificationType = (typeof NOTIFICATION_TYPES)[number];

/** Called AppNotification so it does not clash with the browser's own Notification type. */
export interface AppNotification {
  id: string;
  type: NotificationType;
  /** Plain text. Show it as text, never as HTML. */
  message: string;
  /** Set for proposal and chat alerts: link to that exchange. */
  exchangeId: string | null;
  /** Set for wanted-book alerts: link to that listing. */
  copyId: string | null;
  read: boolean;
  createdAt: string;
}

export type NotificationPage = Page<AppNotification>;

export interface NotificationListParams extends PageParams {
  /** Only the ones you have not read yet. */
  unread?: boolean;
}

/** Your notifications, newest first. */
export function listNotifications(
  params: NotificationListParams = {},
  signal?: AbortSignal,
): Promise<NotificationPage> {
  const query = { page: params.page, pageSize: params.pageSize, unread: params.unread ? true : undefined };
  return api.get<NotificationPage>('/notifications', { query, signal });
}

/** The number for the unread badge. */
export async function getUnreadCount(signal?: AbortSignal): Promise<number> {
  const result = await api.get<{ count: number }>('/notifications/unread-count', { signal });
  return result.count;
}

/** Mark one notification as read. Marking it twice is fine. */
export function markNotificationRead(notificationId: string, signal?: AbortSignal): Promise<void> {
  return api.post<void>(`/notifications/${seg(notificationId)}/read`, { signal });
}

/** Mark all your notifications as read. Returns how many changed. */
export async function markAllNotificationsRead(signal?: AbortSignal): Promise<number> {
  const result = await api.post<{ updated: number }>('/notifications/read-all', { signal });
  return result.updated;
}
