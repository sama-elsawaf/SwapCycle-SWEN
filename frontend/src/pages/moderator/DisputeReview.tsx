import { useState } from 'react';
import { useParams } from 'react-router-dom';

import { isApiError } from '../../api/client';
import {
  MIN_DESCRIPTION_LENGTH,
  closeDispute,
  getModeratedDispute,
  moderatorEvidenceUrl,
  startDisputeReview,
} from '../../api/disputes';
import type { DisputeDecision } from '../../types';
import Button from '../../components/ui/Button';
import Card from '../../components/ui/Card';
import { useAsync } from '../../hooks/useAsync';
import { errorMessage } from '../../utils/errors';
import {
  AgreedConditionCard,
  DisputeSummary,
  EvidenceGallery,
  FormProblem,
  TextBox,
  Timeline,
  TransferLine,
  exchangeStatusLabel,
  useTextSubmit,
} from '../disputes/DisputeParts';
import { Alert, BackLink, LoadingState, PageHeading } from '../PageParts';

/** One report for a moderator: everything in the exchange, then take it into review and decide. */
export default function DisputeReview() {
  const { disputeId = '' } = useParams();
  const { data, error, loading, setData } = useAsync(() => getModeratedDispute(disputeId), [disputeId]);
  const [outcome, setOutcome] = useState<DisputeDecision['outcome']>('RESOLVED');
  const [starting, setStarting] = useState(false);
  const [startProblem, setStartProblem] = useState<string>();
  const decision = useTextSubmit(MIN_DESCRIPTION_LENGTH, async (resolution) =>
    setData(await closeDispute(disputeId, { outcome, resolution })),
  );
  const gone = isApiError(error) && error.status === 404;

  async function start() {
    setStarting(true);
    setStartProblem(undefined);
    try {
      setData(await startDisputeReview(disputeId));
    } catch (failure) {
      setStartProblem(errorMessage(failure));
    } finally {
      setStarting(false);
    }
  }

  return (
    <div className="mx-auto max-w-3xl space-y-6">
      <BackLink to="/moderator" label="Back to the queue" />
      <PageHeading title="Review a problem report" />
      {loading && <LoadingState label="Loading the report…" />}
      {!loading && gone && <Alert tone="error">This report was not found.</Alert>}
      {!loading && error !== undefined && !gone && <Alert tone="error">{errorMessage(error)}</Alert>}

      {data && (
        <>
          <DisputeSummary dispute={data} />

          <Card className="space-y-2">
            <h2 className="font-display text-lg font-semibold text-navy">The exchange</h2>
            <p className="text-navy">{exchangeStatusLabel(data.exchange.status)}</p>
            {data.exchange.readers && <p className="text-slate">Readers: {data.exchange.readers.join(', ')}</p>}
            <ul className="space-y-1" aria-label="Every handover in the exchange">
              {(data.exchange.transfers ?? []).map((transfer) => (
                <li key={transfer.id}>
                  <TransferLine transfer={transfer} />
                </li>
              ))}
            </ul>
          </Card>
          {data.exchange.agreed && <AgreedConditionCard agreed={data.exchange.agreed} />}

          <Card className="space-y-3">
            <h2 className="font-display text-lg font-semibold text-navy">Photos</h2>
            <EvidenceGallery dispute={data} urlFor={(id) => moderatorEvidenceUrl(disputeId, id)} />
          </Card>

          <Card className="space-y-4">
            <h2 className="font-display text-lg font-semibold text-navy">Record</h2>
            <Timeline steps={data.timeline} />
          </Card>

          {data.status === 'OPEN' && (
            <Card className="space-y-3">
              <p className="text-navy">Take the report into review so the readers know someone is looking at it.</p>
              <FormProblem problem={startProblem} />
              <Button type="button" variant="secondary" loading={starting} onClick={() => void start()}>
                Start review
              </Button>
            </Card>
          )}

          {data.open && (
            <Card>
              <form onSubmit={(event) => void decision.submit(event)} className="space-y-4" aria-label="Decision">
                <h2 className="font-display text-lg font-semibold text-navy">Decision</h2>
                <fieldset className="flex flex-wrap gap-6">
                  <legend className="sr-only">Outcome</legend>
                  {(['RESOLVED', 'DISMISSED'] as const).map((value) => (
                    <label key={value} className="flex cursor-pointer items-center gap-2 text-navy">
                      <input
                        type="radio"
                        name="outcome"
                        value={value}
                        checked={outcome === value}
                        onChange={() => setOutcome(value)}
                        className="accent-rose-deep"
                      />
                      {value === 'RESOLVED' ? 'Resolve: the problem was real' : 'Dismiss: no problem found'}
                    </label>
                  ))}
                </fieldset>
                <TextBox
                  label="Explain the decision to the readers"
                  value={decision.text}
                  onChange={decision.setText}
                  minLength={MIN_DESCRIPTION_LENGTH}
                />
                <p className="text-sm text-slate">
                  When the last open report in this exchange is closed, the exchange is settled from the books actually
                  handed over: books that never changed hands go back to their owners, and handed-over books stay with
                  their new readers. Decisions can’t be changed later.
                </p>
                <FormProblem problem={decision.problem} />
                <Button type="submit" loading={decision.busy}>
                  Record decision
                </Button>
              </form>
            </Card>
          )}
        </>
      )}
    </div>
  );
}
