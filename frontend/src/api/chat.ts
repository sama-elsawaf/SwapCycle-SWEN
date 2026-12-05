// Exchange chat: read and send messages. Only readers who take part in the
// exchange can use it; anyone else gets a 404 from the server.
import { ApiError, api, seg } from './client';
import type { Page, PageParams } from './types';

/** Same limit as the server and the database. */
export const MAX_MESSAGE_LENGTH = 1000;

export interface ChatMessage {
  id: string;
  senderName: string;
  /** Plain text. Show it as text, never as HTML. */
  body: string;
  /** True when you wrote it. The sender's id is never sent. */
  mine: boolean;
  createdAt: string;
}

export type ChatMessagePage = Page<ChatMessage>;

/** Returns a message if the text cannot be sent, otherwise null. Counts characters, not bytes. */
export function checkMessageBody(body: string): string | null {
  const length = Array.from(body.trim()).length;
  if (length < 1) return 'Write a message first.';
  if (length > MAX_MESSAGE_LENGTH) return `Messages can be at most ${MAX_MESSAGE_LENGTH} characters.`;
  return null;
}

/** One page of the chat, newest message first. Reverse it to show oldest first. */
export function listMessages(
  exchangeId: string,
  params: PageParams = {},
  signal?: AbortSignal,
): Promise<ChatMessagePage> {
  return api.get<ChatMessagePage>(`/exchanges/${seg(exchangeId)}/messages`, { query: params, signal });
}

/**
 * Send a message. A closed exchange answers 409 and sending too fast answers
 * 429 (see ApiError.retryAfterSeconds).
 */
export function sendMessage(
  exchangeId: string,
  body: string,
  signal?: AbortSignal,
): Promise<ChatMessage> {
  const problem = checkMessageBody(body);
  if (problem) return Promise.reject(new ApiError(400, 'VALIDATION_FAILED', problem));
  return api.post<ChatMessage>(`/exchanges/${seg(exchangeId)}/messages`, { body: { body }, signal });
}
