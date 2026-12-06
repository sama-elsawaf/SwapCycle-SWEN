import { useRef, useState, type ChangeEvent } from 'react';
import { Link, useLocation, useParams } from 'react-router-dom';

import { isApiError } from '../../api/client';
import {
  MAX_EVIDENCE_FILES,
  addDisputeStatement,
  disputeEvidenceUrl,
  getDispute,
  listExchangeDisputes,
  uploadDisputeEvidence,
} from '../../api/disputes';
import Button from '../../components/ui/Button';
import Card from '../../components/ui/Card';
import { useAsync } from '../../hooks/useAsync';
import { errorMessage } from '../../utils/errors';
import { formatDate } from '../../utils/format';
import { Alert, BackLink, EmptyState, LoadingState, PageHeading, linkClass } from '../PageParts';
import {
  AgreedConditionCard,
  DisputeSummary,
  EvidenceGallery,
  FormProblem,
  PROBLEM_LABELS,
  StateBadge,
  TextBox,
  Timeline,
  TransferLine,
  exchangeStatusLabel,
  useTextSubmit,
} from './DisputeParts';

function NotFoundOrError({ error }: { error: unknown }) {
  const gone = isApiError(error) && error.status === 404;
  return (
    <Alert tone="error">
      {gone ? 'This problem report was not found, or you are not part of the exchange.' : errorMessage(error)}
    </Alert>
  );
}

/** Every problem report for an exchange. */
function DisputeList({ exchangeId }: { exchangeId: string }) {
  const { data, error, loading } = useAsync(() => listExchangeDisputes(exchangeId), [exchangeId]);
  return (
    <div className="mx-auto max-w-2xl space-y-6">
      <BackLink to={`/exchanges/${exchangeId}/handover`} label="Back to the handover" />
      <PageHeading
        title="Problem reports"
        subtitle="Problems reported in this exchange, and what moderators decided."
        action={
          <Link to={`/exchanges/${exchangeId}/disputes/new`} className={linkClass}>
            Report a problem
          </Link>
        }
      />
      {loading && <LoadingState label="Loading reports…" />}
      {!loading && error !== undefined && <NotFoundOrError error={error} />}
      {data && data.length === 0 && (
        <EmptyState title="No problems reported">Nobody has reported a problem.</EmptyState>
      )}
      {data && data.length > 0 && (
        <ul className="space-y-3" aria-label="Problem reports">
          {data.map((dispute) => (
            <li key={dispute.id}>
              <Card className="flex flex-wrap items-center justify-between gap-3">
                <div>
                  <Link to={`/exchanges/${exchangeId}/disputes/${dispute.id}`} className={linkClass}>
                    {PROBLEM_LABELS[dispute.kind]}: “{dispute.bookTitle}”
                  </Link>
                  <p className="text-sm text-slate">
                    Reported by {dispute.reportedBy} on {formatDate(dispute.createdAt)}
                  </p>
                </div>
                <StateBadge state={dispute.status} />
              </Card>
            </li>
          ))}
        </ul>
      )}
    </div>
  );
}

/** One report: what was reported, the agreed condition, photos, the record, and ways to add to it. */
function DisputeView({ exchangeId, disputeId }: { exchangeId: string; disputeId: string }) {
  const location = useLocation();
  const justReported = (location.state as { reported?: boolean } | null)?.reported === true;
  const { data, error, loading, setData } = useAsync(() => getDispute(exchangeId, disputeId), [exchangeId, disputeId]);
  const fileInput = useRef<HTMLInputElement>(null);
  const [uploading, setUploading] = useState(false);
  const [uploadProblem, setUploadProblem] = useState<string>();
  const statement = useTextSubmit(1, async (note) => setData(await addDisputeStatement(exchangeId, disputeId, note)));

  async function upload(event: ChangeEvent<HTMLInputElement>) {
    const file = event.target.files?.[0];
    event.target.value = '';
    if (!file) return;
    setUploading(true);
    setUploadProblem(undefined);
    try {
      await uploadDisputeEvidence(exchangeId, disputeId, file);
      setData(await getDispute(exchangeId, disputeId));
    } catch (failure) {
      setUploadProblem(errorMessage(failure));
    } finally {
      setUploading(false);
    }
  }

  return (
    <div className="mx-auto max-w-2xl space-y-6">
      <BackLink to={`/exchanges/${exchangeId}/disputes`} label="All problem reports" />
      <PageHeading title="Problem report" subtitle="Everyone in the exchange and the moderators can see this page." />
      {justReported && (
        <Alert tone="success">
          Your report was sent. A moderator will review it; you can add photos or a statement.
        </Alert>
      )}
      {loading && <LoadingState label="Loading the report…" />}
      {!loading && error !== undefined && <NotFoundOrError error={error} />}

      {data && (
        <>
          <DisputeSummary dispute={data} />
          <Card className="space-y-2">
            <h2 className="font-display text-lg font-semibold text-navy">The exchange</h2>
            <p className="text-navy">{exchangeStatusLabel(data.exchange.status)}</p>
            {data.exchange.transfer && <TransferLine transfer={data.exchange.transfer} />}
          </Card>
          {data.exchange.agreed && <AgreedConditionCard agreed={data.exchange.agreed} />}

          <Card className="space-y-3">
            <h2 className="font-display text-lg font-semibold text-navy">Photos</h2>
            <EvidenceGallery dispute={data} urlFor={(id) => disputeEvidenceUrl(exchangeId, disputeId, id)} />
            {data.open && data.evidence.length < MAX_EVIDENCE_FILES && (
              <div className="space-y-2">
                <input
                  ref={fileInput}
                  type="file"
                  accept="image/jpeg,image/png"
                  className="sr-only"
                  aria-label="Choose a photo to add"
                  onChange={(event) => void upload(event)}
                />
                <Button
                  type="button"
                  variant="secondary"
                  loading={uploading}
                  onClick={() => fileInput.current?.click()}
                >
                  Add a photo
                </Button>
                <p className="text-sm text-slate">
                  JPEG or PNG, up to 5 MB, {MAX_EVIDENCE_FILES} photos per report. Avoid showing addresses or faces.
                </p>
                <FormProblem problem={uploadProblem} />
              </div>
            )}
          </Card>

          <Card className="space-y-4">
            <h2 className="font-display text-lg font-semibold text-navy">What has happened</h2>
            <Timeline steps={data.timeline} />
            {data.open ? (
              <form
                onSubmit={(event) => void statement.submit(event)}
                className="space-y-3"
                aria-label="Add a statement"
              >
                <TextBox label="Your statement" value={statement.text} onChange={statement.setText} rows={3} />
                <FormProblem problem={statement.problem} />
                <Button type="submit" loading={statement.busy}>
                  Add statement
                </Button>
              </form>
            ) : (
              <p className="text-slate">This report is closed. Its record is kept and can’t be changed.</p>
            )}
          </Card>
        </>
      )}
    </div>
  );
}

/** /exchanges/:exchangeId/disputes and /exchanges/:exchangeId/disputes/:disputeId */
export default function DisputeStatus() {
  const { exchangeId = '', disputeId } = useParams();
  return disputeId ? (
    <DisputeView exchangeId={exchangeId} disputeId={disputeId} />
  ) : (
    <DisputeList exchangeId={exchangeId} />
  );
}
