import { useState } from 'react';
import { Link, useNavigate, useSearchParams } from 'react-router-dom';

import { proposeExchange } from '../../api/proposals';
import BookCard from '../../components/books/BookCard';
import Button from '../../components/ui/Button';
import { useBook, useMyBooks } from '../../hooks/useBooks';
import { errorMessage, isNotFound } from '../../utils/errors';
import { Alert, BackLink, EmptyState, LoadingState, PageHeading, linkClass } from '../PageParts';

/**
 * Offer one of your books for someone else's: /exchanges/new?want=<copyId>.
 * (Three-way cycles are proposed by the matching module, not from this page.)
 */
export default function CreateOffer() {
  const navigate = useNavigate();
  const [params] = useSearchParams();
  const wantedId = params.get('want') ?? '';
  const wanted = useBook(wantedId || undefined);
  const mine = useMyBooks(1);
  const [chosen, setChosen] = useState<string>();
  const [submitting, setSubmitting] = useState(false);
  const [error, setError] = useState<string>();

  // Reload-safe: only AVAILABLE books can be offered.
  const available = (mine.data?.items ?? []).filter((book) => book.status === 'AVAILABLE');
  const loading = wanted.loading || mine.loading;

  async function submit() {
    if (!chosen || !wanted.data) {
      setError('Choose the book you want to give.');
      return;
    }
    setSubmitting(true);
    setError(undefined);
    try {
      const exchange = await proposeExchange([chosen, wanted.data.id]);
      navigate(`/exchanges/${exchange.id}`, { replace: true, state: { created: true } });
    } catch (failure) {
      setError(errorMessage(failure));
      setSubmitting(false);
    }
  }

  if (!wantedId) {
    return (
      <EmptyState title="Choose a book first">
        <Link to="/search" className={linkClass}>Find a book</Link> and press "Offer a swap" on its page.
      </EmptyState>
    );
  }
  if (loading) return <LoadingState />;
  if (wanted.error !== undefined || !wanted.data) {
    return isNotFound(wanted.error) ? (
      <EmptyState title="This book is no longer available">
        <Link to="/search" className={linkClass}>Find another book</Link>
      </EmptyState>
    ) : (
      <Alert tone="error">{errorMessage(wanted.error)}</Alert>
    );
  }

  return (
    <div className="mx-auto max-w-3xl space-y-6">
      <BackLink />
      <PageHeading
        title="Offer a swap"
        subtitle="Choose one of your books to give. The other reader has 48 hours to answer, and both books are held for you until then."
      />
      <section aria-label="The book you want" className="space-y-2">
        <h2 className="font-display text-xl font-semibold text-navy">You would receive</h2>
        <BookCard listing={wanted.data} />
      </section>

      <section aria-label="Your books" className="space-y-3">
        <h2 className="font-display text-xl font-semibold text-navy">You would give</h2>
        {mine.error !== undefined && <Alert tone="error">{errorMessage(mine.error)}</Alert>}
        {available.length === 0 && mine.error === undefined && (
          <EmptyState title="You have no available books to offer">
            <Link to="/books/new" className={linkClass}>List a book</Link> first.
          </EmptyState>
        )}
        <ul className="grid gap-3 sm:grid-cols-2">
          {available.map((book) => (
            <li key={book.id}>
              <label className="block cursor-pointer">
                <input
                  type="radio"
                  name="give"
                  className="sr-only peer"
                  checked={chosen === book.id}
                  onChange={() => setChosen(book.id)}
                />
                <span className="block rounded-card peer-checked:ring-2 peer-checked:ring-rose-deep peer-focus-visible:ring-2 peer-focus-visible:ring-navy">
                  <BookCard listing={book} />
                </span>
                <span className="sr-only">Give {book.title}</span>
              </label>
            </li>
          ))}
        </ul>
      </section>

      {error && <Alert tone="error">{error}</Alert>}
      <Button variant="primary" loading={submitting} disabled={available.length === 0} onClick={submit}>
        Send offer
      </Button>
    </div>
  );
}
