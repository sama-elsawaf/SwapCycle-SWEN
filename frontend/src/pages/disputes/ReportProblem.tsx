import { useState, type FormEvent } from 'react';
import { useNavigate, useParams, useSearchParams } from 'react-router-dom';

import { isApiError } from '../../api/client';
import { MIN_DESCRIPTION_LENGTH, MAX_DISPUTE_TEXT_LENGTH, reportProblem } from '../../api/disputes';
import { getHandover } from '../../api/handover';
import type { HandoverTransfer, ReportableProblem } from '../../types';
import Button from '../../components/ui/Button';
import Card from '../../components/ui/Card';
import { useAsync } from '../../hooks/useAsync';
import { errorMessage } from '../../utils/errors';
import { Alert, BackLink, EmptyState, LoadingState, PageHeading } from '../PageParts';
import { PROBLEM_LABELS, TextBox, charCount } from './DisputeParts';

const PROBLEM_HINTS: Record<ReportableProblem, string> = {
  NOT_RECEIVED: 'You were meant to receive this book but never got it.',
  CONDITION: 'The book arrived in a worse condition than the one agreed.',
  WRONG_BOOK: 'A different book was handed over.',
  OTHER: 'Anything else about this handover.',
};

/** The problems this reader can report for this book: the same rules as the server. */
export function problemsFor(transfer: HandoverTransfer): ReportableProblem[] {
  if (transfer.role === 'OBSERVER') return [];
  if (transfer.role === 'GIVER') return ['OTHER'];
  return transfer.status === 'COMPLETED' ? ['CONDITION', 'WRONG_BOOK', 'OTHER'] : ['NOT_RECEIVED', 'OTHER'];
}

/** Report a problem with one book in an agreed exchange. A moderator reviews it. */
export default function ReportProblem() {
  const { exchangeId = '' } = useParams();
  const [search] = useSearchParams();
  const navigate = useNavigate();
  const { data, error, loading } = useAsync(() => getHandover(exchangeId), [exchangeId]);
  const [chosenId, setChosenId] = useState(search.get('transfer') ?? '');
  const [problem, setProblem] = useState<ReportableProblem | ''>('');
  const [description, setDescription] = useState('');
  const [busy, setBusy] = useState(false);
  const [failure, setFailure] = useState<string>();
  const gone = isApiError(error) && error.status === 404;

  const mine = data?.transfers.filter((transfer) => transfer.role !== 'OBSERVER') ?? [];
  const chosen = mine.find((transfer) => transfer.id === chosenId);
  const choices = chosen ? problemsFor(chosen) : [];

  async function submit(event: FormEvent) {
    event.preventDefault();
    const length = charCount(description.trim());
    if (!chosen) return setFailure('Choose the book with the problem.');
    if (!problem || !choices.includes(problem)) return setFailure('Choose what went wrong.');
    if (length < MIN_DESCRIPTION_LENGTH || length > MAX_DISPUTE_TEXT_LENGTH) {
      return setFailure(`Describe the problem in ${MIN_DESCRIPTION_LENGTH} to ${MAX_DISPUTE_TEXT_LENGTH} characters.`);
    }
    setBusy(true);
    setFailure(undefined);
    try {
      const report = await reportProblem(exchangeId, {
        transferId: chosen.id,
        kind: problem,
        description: description.trim(),
      });
      navigate(`/exchanges/${exchangeId}/disputes/${report.id}`, { state: { reported: true } });
    } catch (caught) {
      setFailure(errorMessage(caught));
    } finally {
      setBusy(false);
    }
  }

  return (
    <div className="mx-auto max-w-2xl space-y-6">
      <BackLink to={`/exchanges/${exchangeId}/disputes`} label="Back to problem reports" />
      <PageHeading
        title="Report a problem"
        subtitle="A moderator will look at it. Books already handed over stay with their new readers while they do."
      />

      {loading && <LoadingState label="Loading the exchange…" />}
      {!loading && gone && <Alert tone="error">This exchange was not found, or you are not part of it.</Alert>}
      {!loading && error !== undefined && !gone && <Alert tone="error">{errorMessage(error)}</Alert>}
      {data && mine.length === 0 && (
        <EmptyState title="Nothing to report">You don’t give or receive a book in this exchange.</EmptyState>
      )}

      {mine.length > 0 && (
        <Card>
          <form onSubmit={(event) => void submit(event)} className="space-y-6" aria-label="Report a problem">
            <fieldset className="space-y-2">
              <legend className="mb-1 text-sm font-medium text-navy">Which book?</legend>
              {mine.map((transfer) => (
                <label key={transfer.id} className="flex cursor-pointer items-start gap-3 text-navy">
                  <input
                    type="radio"
                    name="transfer"
                    value={transfer.id}
                    checked={chosenId === transfer.id}
                    onChange={() => {
                      setChosenId(transfer.id);
                      setProblem('');
                    }}
                    className="mt-1 accent-rose-deep"
                  />
                  <span>
                    “{transfer.bookTitle}” from {transfer.giverName} to {transfer.receiverName}
                    <span className="block text-sm text-slate">
                      {transfer.status === 'COMPLETED' ? 'Handed over' : 'Not handed over yet'}
                    </span>
                  </span>
                </label>
              ))}
            </fieldset>

            {chosen && (
              <fieldset className="space-y-2">
                <legend className="mb-1 text-sm font-medium text-navy">What went wrong?</legend>
                {choices.map((choice) => (
                  <label key={choice} className="flex cursor-pointer items-start gap-3 text-navy">
                    <input
                      type="radio"
                      name="problem"
                      value={choice}
                      checked={problem === choice}
                      onChange={() => setProblem(choice)}
                      className="mt-1 accent-rose-deep"
                    />
                    <span>
                      {PROBLEM_LABELS[choice]}
                      <span className="block text-sm text-slate">{PROBLEM_HINTS[choice]}</span>
                    </span>
                  </label>
                ))}
              </fieldset>
            )}

            <TextBox
              label="What happened?"
              value={description}
              onChange={setDescription}
              minLength={MIN_DESCRIPTION_LENGTH}
              placeholder="Say what you expected and what happened. Don’t include phone numbers or addresses."
            />
            <p className="text-sm text-slate">
              Everyone in the exchange can read your report. You can add photos and statements after sending it.
            </p>
            {failure && <Alert tone="error">{failure}</Alert>}
            <Button type="submit" loading={busy}>
              Send report
            </Button>
          </form>
        </Card>
      )}
    </div>
  );
}
