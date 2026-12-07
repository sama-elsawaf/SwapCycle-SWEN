// Reviews after a swap, and the reviews on a reader's profile.
// Endpoints are documented in docs/api/openapi.yaml.
import { api, ApiError, seg } from './client';
import type { ExchangeReviews, NewReview, ReaderReviews, Review } from './types';

const UUID = /^[0-9a-f]{8}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{12}$/i;

/** An id that cannot be an id is refused here, without a request, the same way the server would. */
function checkId(id: string, message: string): string {
  if (!UUID.test(id)) throw new ApiError(404, 'NOT_FOUND', message);
  return seg(id);
}

/** Who you can review in this exchange, and the reviews you already left. 404 unless you took part. */
export async function getExchangeReviews(exchangeId: string, signal?: AbortSignal): Promise<ExchangeReviews> {
  return api.get<ExchangeReviews>(`/exchanges/${checkId(exchangeId, 'This exchange was not found.')}/reviews`, {
    signal,
  });
}

export async function leaveReview(exchangeId: string, review: NewReview): Promise<Review> {
  return api.post<Review>(`/exchanges/${checkId(exchangeId, 'This exchange was not found.')}/reviews`, {
    body: review,
  });
}

export async function getReaderReviews(
  userId: string,
  params: { page?: number; pageSize?: number } = {},
  signal?: AbortSignal,
): Promise<ReaderReviews> {
  return api.get<ReaderReviews>(`/users/${checkId(userId, 'Reader not found.')}/reviews`, {
    query: params,
    signal,
  });
}
