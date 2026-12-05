import { useEffect, useState } from 'react';
import { Link, useParams } from 'react-router-dom';

import { chooseMeetingPoint, getMeeting, listMeetingPoints } from '../../api/handover';
import { isApiError } from '../../api/client';
import Badge from '../../components/ui/Badge';
import Button from '../../components/ui/Button';
import Card from '../../components/ui/Card';
import { useAsync } from '../../hooks/useAsync';
import type { Meeting, MeetingPoint } from '../../types';
import { errorMessage } from '../../utils/errors';
import { formatDateTime } from '../../utils/format';
import { Alert, BackLink, LoadingState, PageHeading, linkClass } from '../PageParts';
import HandoverNav from './HandoverNav';

/** Where the readers meet: one of the public campus spots. */
export default function MeetingArrangement() {
  const { exchangeId = '' } = useParams();
  const { data, error, loading, setData } = useAsync(
    async () => {
      const [meeting, points] = await Promise.all([getMeeting(exchangeId), listMeetingPoints()]);
      return { meeting, points };
    },
    [exchangeId],
  );
  const [selected, setSelected] = useState<number | null>(null);
  const [saving, setSaving] = useState(false);
  const [saveError, setSaveError] = useState<string>();

  const meeting = data?.meeting;
  const points = data?.points ?? [];
  const gone = isApiError(error) && error.status === 404;

  // Start with the point already chosen for this meeting, if any.
  useEffect(() => {
    if (meeting?.meetingPoint) setSelected(meeting.meetingPoint.id);
  }, [meeting?.meetingPoint]);

  async function save() {
    if (selected === null) return;
    setSaving(true);
    setSaveError(undefined);
    try {
      const updated = await chooseMeetingPoint(exchangeId, selected);
      setData((current) => (current ? { ...current, meeting: updated } : current));
    } catch (failure) {
      setSaveError(errorMessage(failure));
    } finally {
      setSaving(false);
    }
  }

  // Group the points by campus area, keeping the server's order.
  const areas: { name: string; points: MeetingPoint[] }[] = [];
  for (const point of points) {
    const area = areas.find((candidate) => candidate.name === point.area.name);
    if (area) area.points.push(point);
    else areas.push({ name: point.area.name, points: [point] });
  }

  return (
    <div>
      <div className="mb-2">
        <BackLink to="/matches" label="Back to suggested swaps" />
      </div>
      <PageHeading title="Arrange the meeting" subtitle="Choose a public spot on campus where you will hand over your books." />
      <HandoverNav exchangeId={exchangeId} />
      <div className="space-y-4">
        {loading && <LoadingState label="Loading the meeting…" />}
        {!loading && gone && <Alert tone="error">This exchange was not found, or you are not part of it.</Alert>}
        {!loading && error !== undefined && !gone && <Alert tone="error">{errorMessage(error)}</Alert>}

        {meeting && (
          <>
            <MeetingStatus meeting={meeting} exchangeId={exchangeId} />
            {!meeting.confirmed && (
              <Card>
                <fieldset>
                  <legend className="font-display text-xl font-semibold text-navy">Meeting point</legend>
                  <p className="mt-1 text-sm text-slate">
                    Meetings only happen at these public places. Anyone in the exchange can change the choice until the
                    meeting is confirmed.
                  </p>
                  <div className="mt-4 space-y-5">
                    {areas.map((area) => (
                      <div key={area.name}>
                        <h2 className="text-sm font-semibold uppercase tracking-wide text-slate">{area.name}</h2>
                        <ul className="mt-2 space-y-2">
                          {area.points.map((point) => (
                            <li key={point.id}>
                              <label className="flex cursor-pointer items-start gap-3 rounded-card border border-soft p-3 hover:bg-pink-light/40">
                                <input
                                  type="radio"
                                  name="meetingPoint"
                                  className="mt-1 h-4 w-4 accent-rose-deep"
                                  checked={selected === point.id}
                                  onChange={() => setSelected(point.id)}
                                />
                                <span>
                                  <span className="block font-semibold text-navy">{point.name}</span>
                                  {point.description && <span className="block text-sm text-slate">{point.description}</span>}
                                </span>
                              </label>
                            </li>
                          ))}
                        </ul>
                      </div>
                    ))}
                  </div>
                </fieldset>
                {saveError && (
                  <div className="mt-4">
                    <Alert tone="error">{saveError}</Alert>
                  </div>
                )}
                <div className="mt-5">
                  <Button
                    onClick={save}
                    loading={saving}
                    disabled={selected === null || selected === meeting.meetingPoint?.id}
                  >
                    Save meeting point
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

function MeetingStatus({ meeting, exchangeId }: { meeting: Meeting; exchangeId: string }) {
  if (meeting.confirmed && meeting.meetingPoint && meeting.scheduledAt) {
    return (
      <Card>
        <Badge tone="success">Meeting confirmed</Badge>
        <h2 className="mt-3 font-display text-xl font-semibold text-navy">{meeting.meetingPoint.name}</h2>
        <p className="text-slate">
          {meeting.meetingPoint.area.name} · {formatDateTime(meeting.scheduledAt)}
        </p>
        <p className="mt-3">
          <Link to={`/exchanges/${exchangeId}/handover`} className={linkClass}>
            Go to the handover
          </Link>
        </p>
      </Card>
    );
  }
  return (
    <Card>
      <Badge tone="warning">Not confirmed yet</Badge>
      <p className="mt-3 text-navy">
        {meeting.meetingPoint ? (
          <>
            Meeting point: <strong>{meeting.meetingPoint.name}</strong> ({meeting.meetingPoint.area.name}).{' '}
          </>
        ) : (
          'No meeting point chosen yet. '
        )}
        The meeting is confirmed once a point is chosen and everyone has voted for the same time.{' '}
        <Link to={`/exchanges/${exchangeId}/meeting/times`} className={linkClass}>
          Agree a time
        </Link>
      </p>
    </Card>
  );
}
