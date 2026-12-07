import { useId, useState, type FormEvent } from 'react';
import { Link, useParams } from 'react-router-dom';

import { isApiError } from '../../api/client';
import { getExchangeReviews, leaveReview } from '../../api/reviews';
import Button from '../../components/ui/Button';
import Card from '../../components/ui/Card';
import Stars from '../../components/ui/Stars';
import { useAsync } from '../../hooks/useAsync';
import type { Review, ReviewTarget } from '../../types';
import { errorMessage } from '../../utils/errors';
import { formatDate } from '../../utils/format';
import { Alert, BackLink, EmptyState, LoadingState, PageHeading, linkClass } from '../PageParts';

/** Same limit as the server. Counted in characters, like the server does. */
export const MAX_COMMENT_LENGTH = 500;
const RATING_WORDS = ['', 'Poor', 'Fair', 'Good', 'Very good', 'Excellent'];

function charCount(text: string): number {
  return Array.from(text).length;
}

/** Five radio buttons styled as stars. Arrow keys move between them, like any radio group. */
function StarPicker({ value, onChange, name }: { value: number; onChange: (rating: number) => void; name: string }) {
  return (
    <fieldset>
      <legend className="mb-1 text-sm font-medium text-navy">Rating</legend>
      <div className="flex items-center gap-1">
        {[1, 2, 3, 4, 5].map((star) => (
          <label key={star} className="cursor-pointer rounded-full p-1 focus-within:ring-2 focus-within:ring-rose-deep">
            <input
              type="radio"
              name={name}
              value={star}
              checked={value === star}
              onChange={() => onChange(star)}
              className="sr-only"
            />
            <span
              aria-hidden="true"
              className={`text-3xl leading-none ${star <= value ? 'text-rose-deep' : 'text-slate'}`}
            >
              {star <= value ? '★' : '☆'}
            </span>
            <span className="sr-only">{`${star} ${star === 1 ? 'star' : 'stars'}: ${RATING_WORDS[star]}`}</span>
          </label>
        ))}
        {value > 0 && <span className="ml-2 text-sm text-slate">{RATING_WORDS[value]}</span>}
      </div>
    </fieldset>
  );
}

function SubmittedReview({ review }: { review: Review }) {
  return (
    <div className="space-y-1">
      <p className="text-sm text-slate">Your review, {formatDate(review.createdAt)}</p>
      <Stars rating={review.rating} />
      {review.comment && <p className="whitespace-pre-line break-words text-navy">{review.comment}</p>}
    </div>
  );
}

function TargetCard({
  target,
  exchangeId,
  onReviewed,
}: {
  target: ReviewTarget;
  exchangeId: string;
  onReviewed: (transferId: string, review: Review) => void;
}) {
  const formId = useId();
  const [rating, setRating] = useState(0);
  const [comment, setComment] = useState('');
  const [busy, setBusy] = useState(false);
  const [problem, setProblem] = useState<string>();
  const length = charCount(comment.trim());
  const tooLong = length > MAX_COMMENT_LENGTH;

  async function submit(event: FormEvent) {
    event.preventDefault();
    if (rating === 0) {
      setProblem('Choose a rating from 1 to 5 stars.');
      return;
    }
    if (tooLong) return;
    setBusy(true);
    setProblem(undefined);
    try {
      const review = await leaveReview(exchangeId, {
        transferId: target.transferId,
        rating,
        comment: comment.trim() || undefined,
      });
      onReviewed(target.transferId, review);
    } catch (failure) {
      setProblem(errorMessage(failure));
    } finally {
      setBusy(false);
    }
  }

  return (
    <Card>
      <h2 className="font-display text-xl font-semibold text-navy">{target.readerName}</h2>
      <p className="mb-4 text-sm text-slate">
        {target.bookTitles.length === 1 ? 'Book' : 'Books'} swapped: {target.bookTitles.join(', ')}
      </p>

      {target.myReview && <SubmittedReview review={target.myReview} />}

      {!target.myReview && !target.handedOver && (
        <p className="text-navy">You can review {target.readerName} once a book has changed hands between you.</p>
      )}

      {target.canReview && (
        <form onSubmit={(event) => void submit(event)} className="space-y-4" aria-label={`Review ${target.readerName}`}>
          <StarPicker value={rating} onChange={setRating} name={`${formId}-rating`} />
          <div>
            <label htmlFor={`${formId}-comment`} className="mb-1 block text-sm font-medium text-navy">
              Comment (optional)
            </label>
            <textarea
              id={`${formId}-comment`}
              rows={3}
              value={comment}
              onChange={(event) => setComment(event.target.value)}
              aria-describedby={`${formId}-count`}
              aria-invalid={tooLong || undefined}
              placeholder="How did the swap go? Was the book as described?"
              className="w-full rounded-card border border-soft bg-white px-4 py-3 text-navy placeholder:text-slate focus:outline-none focus-visible:ring-2 focus-visible:ring-rose-deep"
            />
            <p id={`${formId}-count`} className={`text-sm ${tooLong ? 'font-medium text-danger' : 'text-slate'}`}>
              {length}/{MAX_COMMENT_LENGTH}
            </p>
          </div>
          <p className="text-sm text-slate">
            Reviews are shown on {target.readerName}'s profile and cannot be changed later.
          </p>
          {problem && <Alert tone="error">{problem}</Alert>}
          <Button type="submit" loading={busy} disabled={tooLong}>
            Post review
          </Button>
        </form>
      )}
    </Card>
  );
}

/** After a swap: rate and comment on each reader you exchanged a book with. */
export default function LeaveReview() {
  const { exchangeId = '' } = useParams();
  const { data, error, loading, setData } = useAsync(() => getExchangeReviews(exchangeId), [exchangeId]);
  const [justPosted, setJustPosted] = useState<string>();
  const gone = isApiError(error) && error.status === 404;

  function onReviewed(transferId: string, review: Review) {
    setData(
      (current) =>
        current && {
          targets: current.targets.map((target) =>
            target.transferId === transferId ? { ...target, myReview: review, canReview: false } : target,
          ),
        },
    );
    setJustPosted(
      `Thanks! Your review of ${data?.targets.find((t) => t.transferId === transferId)?.readerName ?? 'this reader'} is posted.`,
    );
  }

  return (
    <div className="mx-auto max-w-2xl space-y-6">
      <BackLink to={`/exchanges/${exchangeId}/completed`} label="Back to the exchange" />
      <PageHeading title="Leave a review" subtitle="Tell other readers how your swap went." />

      {loading && <LoadingState label="Loading the exchange…" />}
      {!loading && gone && <Alert tone="error">This exchange was not found, or you are not part of it.</Alert>}
      {!loading && error !== undefined && !gone && <Alert tone="error">{errorMessage(error)}</Alert>}
      {justPosted && <Alert tone="success">{justPosted}</Alert>}

      {data && data.targets.length === 0 && (
        <EmptyState title="Nobody to review">
          Reviews open once a book has changed hands.{' '}
          <Link to={`/exchanges/${exchangeId}/handover`} className={linkClass}>
            Go to the handover
          </Link>
        </EmptyState>
      )}
      {data && data.targets.length > 0 && (
        <ul className="space-y-4" aria-label="Readers you swapped with">
          {data.targets.map((target) => (
            <li key={target.transferId}>
              <TargetCard target={target} exchangeId={exchangeId} onReviewed={onReviewed} />
            </li>
          ))}
        </ul>
      )}
    </div>
  );
}
