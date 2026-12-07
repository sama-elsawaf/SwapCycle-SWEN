import { useState } from 'react';

import { getReaderReviews } from '../../api/reviews';
import Card from '../../components/ui/Card';
import Stars from '../../components/ui/Stars';
import { useAsync } from '../../hooks/useAsync';
import { errorMessage } from '../../utils/errors';
import { formatDate } from '../../utils/format';
import { Alert, LoadingState, Pagination } from '../PageParts';

const PAGE_SIZE = 10;

/**
 * The reviews other readers left about this reader, newest first.
 * A reader with no reviews is shown neutrally: having no history is not a bad sign.
 */
export default function ReaderReviewList({ userId, displayName }: { userId: string; displayName: string }) {
  const [page, setPage] = useState(1);
  const { data, error, loading } = useAsync(
    () => getReaderReviews(userId, { page, pageSize: PAGE_SIZE }),
    [userId, page],
  );

  return (
    <section aria-labelledby="reader-reviews" className="space-y-4">
      <div className="flex flex-wrap items-baseline justify-between gap-2">
        <h2 id="reader-reviews" className="font-display text-2xl font-semibold text-navy">
          Reviews
        </h2>
        {data && data.averageRating !== null && (
          <p className="flex items-center gap-2 text-navy">
            <Stars rating={data.averageRating} />
            <span>
              {data.averageRating.toFixed(1)} from {data.total} {data.total === 1 ? 'review' : 'reviews'}
            </span>
          </p>
        )}
      </div>

      {loading && !data && <LoadingState label="Loading reviews…" />}
      {error !== undefined && <Alert tone="error">{errorMessage(error)}</Alert>}
      {data && data.total === 0 && (
        <Card>
          <p className="text-navy">No reviews yet. {displayName} has not been reviewed after a swap so far.</p>
        </Card>
      )}
      {data && data.items.length > 0 && (
        <ul className="space-y-3">
          {data.items.map((review) => (
            <li key={review.id}>
              <Card>
                <div className="flex flex-wrap items-center justify-between gap-2">
                  <Stars rating={review.rating} />
                  <p className="text-sm text-slate">
                    {review.reviewerName} · {formatDate(review.createdAt)}
                  </p>
                </div>
                {review.comment && <p className="mt-2 whitespace-pre-line break-words text-navy">{review.comment}</p>}
              </Card>
            </li>
          ))}
        </ul>
      )}
      {data && <Pagination page={page} pageSize={PAGE_SIZE} total={data.total} onChange={setPage} />}
    </section>
  );
}
