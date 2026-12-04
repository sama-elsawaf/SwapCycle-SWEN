// Exchange proposals: make an offer, answer it, cancel it, list yours.
import { api, seg } from './client';
import type { Exchange, ExchangePage } from '../types';
import type { PageParams } from './types';

/**
 * Offer a swap. `copyIds` lists 2 or 3 books in giving order: the owner of the
 * first gives it to the owner of the second, and so on; the last gives to the
 * first. Exactly one must be yours. The books are held from this moment.
 */
export function proposeExchange(copyIds: string[], signal?: AbortSignal): Promise<Exchange> {
  return api.post<Exchange>('/exchanges', { body: { copyIds }, signal });
}

/** Your exchanges: `open` (waiting, accepted or in dispute) or `closed` (everything else). */
export function listExchanges(
  state: 'open' | 'closed',
  params: PageParams = {},
  signal?: AbortSignal,
): Promise<ExchangePage> {
  return api.get<ExchangePage>('/exchanges', { query: { state, ...params }, signal });
}

/** One exchange you take part in. 404 for anyone else. */
export function getExchange(exchangeId: string, signal?: AbortSignal): Promise<Exchange> {
  return api.get<Exchange>(`/exchanges/${seg(exchangeId)}`, { signal });
}

export function acceptExchange(exchangeId: string, signal?: AbortSignal): Promise<Exchange> {
  return api.post<Exchange>(`/exchanges/${seg(exchangeId)}/accept`, { signal });
}

export function rejectExchange(exchangeId: string, signal?: AbortSignal): Promise<Exchange> {
  return api.post<Exchange>(`/exchanges/${seg(exchangeId)}/reject`, { signal });
}

/** Cancel a waiting or accepted exchange. Not possible once a book has been handed over. */
export function withdrawExchange(exchangeId: string, signal?: AbortSignal): Promise<Exchange> {
  return api.post<Exchange>(`/exchanges/${seg(exchangeId)}/withdraw`, { signal });
}

/** Replace a waiting or cancelled exchange with a new one; the others must agree again. */
export function reviseExchange(exchangeId: string, copyIds: string[], signal?: AbortSignal): Promise<Exchange> {
  return api.post<Exchange>(`/exchanges/${seg(exchangeId)}/revise`, { body: { copyIds }, signal });
}
