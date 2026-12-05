import { useState } from 'react';
import { Link, useParams } from 'react-router-dom';

import { isApiError } from '../../api/client';
import { getMeeting, proposeTime, voteForTime } from '../../api/handover';
import Badge from '../../components/ui/Badge';
import Button from '../../components/ui/Button';
import Card from '../../components/ui/Card';
import Input from '../../components/ui/Input';
import { useAsync } from '../../hooks/useAsync';
import type { Meeting } from '../../types';
import { errorMessage } from '../../utils/errors';
import { formatDateTime, pluralize } from '../../utils/format';
import { Alert, BackLink, LoadingState, PageHeading, linkClass } from '../PageParts';
import HandoverNav from './HandoverNav';

/** The picker gives local time ("2026-12-06T10:00"); the server wants UTC ("2026-12-06T07:00:00Z"). */
function toUtcIso(localValue: string): string | undefined {
  const date = new Date(localValue);
  if (Number.isNaN(date.getTime())) return undefined;
  return date.toISOString().replace(/\.\d{3}Z$/, 'Z');
}

/** Agreeing a time: anyone proposes times, everyone votes, the first time all agree is the meeting. */
export default function TimePoll() {
  const { exchangeId = '' } = useParams();
  const { data: meeting, error, loading, setData } = useAsync(() => getMeeting(exchangeId), [exchangeId]);
  const [proposed, setProposed] = useState('');
  const [busy, setBusy] = useState(false);
  const [actionError, setActionError] = useState<string>();
  const gone = isApiError(error) && error.status === 404;

  async function run(action: () => Promise<Meeting>) {
    setBusy(true);
    setActionError(undefined);
    try {
      setData(await action());
    } catch (failure) {
      setActionError(errorMessage(failure));
    } finally {
      setBusy(false);
    }
  }

  async function propose() {
    const startsAt = toUtcIso(proposed);
    if (!startsAt) {
      setActionError('Choose a date and time.');
      return;
    }
    await run(() => proposeTime(exchangeId, startsAt));
    setProposed('');
  }

  return (
    <div>
      <div className="mb-2">
        <BackLink to={`/exchanges/${exchangeId}/meeting`} label="Back to the meeting place" />
      </div>
      <PageHeading title="Agree a time" subtitle="Suggest times that suit you and vote for every time you could make." />
      <HandoverNav exchangeId={exchangeId} />
      <div className="space-y-4">
        {loading && <LoadingState label="Loading the times…" />}
        {!loading && gone && <Alert tone="error">This exchange was not found, or you are not part of it.</Alert>}
        {!loading && error !== undefined && !gone && <Alert tone="error">{errorMessage(error)}</Alert>}
        {actionError && <Alert tone="error">{actionError}</Alert>}

        {meeting?.confirmed && meeting.scheduledAt && (
          <Alert tone="success">
            Meeting confirmed for {formatDateTime(meeting.scheduledAt)}
            {meeting.meetingPoint ? ` at ${meeting.meetingPoint.name}` : ''}.{' '}
            <Link to={`/exchanges/${exchangeId}/handover`} className={linkClass}>
              Go to the handover
            </Link>
          </Alert>
        )}
        {meeting && !meeting.confirmed && !meeting.meetingPoint && (
          <Alert tone="info">
            No meeting point is chosen yet. The meeting is confirmed once there is one and everyone has voted for the
            same time.{' '}
            <Link to={`/exchanges/${exchangeId}/meeting`} className={linkClass}>
              Choose a place
            </Link>
          </Alert>
        )}

        {meeting && (
          <>
            <Card>
              <h2 className="font-display text-xl font-semibold text-navy">Proposed times</h2>
              {meeting.timeOptions.length === 0 ? (
                <p className="mt-2 text-slate">Nobody has suggested a time yet.</p>
              ) : (
                <ul className="mt-3 space-y-3" aria-label="Proposed times">
                  {meeting.timeOptions.map((option) => (
                    <li
                      key={option.id}
                      className="flex flex-wrap items-center justify-between gap-3 rounded-card border border-soft p-3"
                    >
                      <div>
                        <p className="font-semibold text-navy">{formatDateTime(option.startsAt)}</p>
                        <p className="text-sm text-slate">
                          {option.votes} of {pluralize(meeting.participantCount, 'reader')} can make it
                        </p>
                      </div>
                      {option.votedByMe ? (
                        <Badge tone="success">You voted</Badge>
                      ) : (
                        <Button
                          variant="secondary"
                          disabled={busy || meeting.confirmed}
                          onClick={() => run(() => voteForTime(exchangeId, option.id))}
                          aria-label={`Vote for ${formatDateTime(option.startsAt)}`}
                        >
                          I can make this
                        </Button>
                      )}
                    </li>
                  ))}
                </ul>
              )}
            </Card>

            {!meeting.confirmed && (
              <Card>
                <h2 className="font-display text-xl font-semibold text-navy">Suggest a time</h2>
                <p className="mt-1 text-sm text-slate">Pick a time in the next 60 days. Up to 10 times can be suggested.</p>
                <div className="mt-3 max-w-sm">
                  <Input
                    label="Date and time"
                    type="datetime-local"
                    value={proposed}
                    onChange={(event) => setProposed(event.target.value)}
                  />
                </div>
                <div className="mt-4">
                  <Button onClick={propose} loading={busy} disabled={!proposed}>
                    Suggest this time
                  </Button>
                </div>
              </Card>
            )}
          </>
        )}
      </div>
    </div>
  );
}
