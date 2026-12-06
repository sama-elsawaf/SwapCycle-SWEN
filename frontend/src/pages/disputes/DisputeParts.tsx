// Pieces shared by the reader and moderator dispute pages.
import { useId, useState, type FormEvent } from 'react';

import { assetUrl } from '../../api/client';
import { MAX_DISPUTE_TEXT_LENGTH } from '../../api/disputes';
import type { AgreedCondition, Dispute, DisputeKind, DisputeState, DisputeStep, DisputeTransfer } from '../../types';
import Badge from '../../components/ui/Badge';
import Card from '../../components/ui/Card';
import { errorMessage } from '../../utils/errors';
import { conditionLabel, formatDate, formatDateTime } from '../../utils/format';
import { Alert } from '../PageParts';

export const PROBLEM_LABELS: Record<DisputeKind, string> = {
  NOT_RECEIVED: 'Book not received',
  CONDITION: 'Worse condition than agreed',
  WRONG_BOOK: 'Wrong book handed over',
  OTHER: 'Something else',
  OVERDUE: 'Handover overdue',
};

export const STATE_LABELS: Record<DisputeState, string> = {
  OPEN: 'Open',
  IN_REVIEW: 'With a moderator',
  RESOLVED: 'Resolved',
  DISMISSED: 'Dismissed',
};

const STATE_TONES: Record<DisputeState, 'warning' | 'neutral' | 'success'> = {
  OPEN: 'warning',
  IN_REVIEW: 'warning',
  RESOLVED: 'success',
  DISMISSED: 'neutral',
};

const STEP_LABELS: Record<DisputeStep['type'], string> = {
  OPENED: 'reported the problem',
  STATEMENT: 'added a statement',
  EVIDENCE_ADDED: 'added a photo',
  IN_REVIEW: 'started reviewing',
  RESOLVED: 'resolved the report',
  DISMISSED: 'dismissed the report',
};

const EXCHANGE_STATUS_LABELS: Record<string, string> = {
  DISPUTED: 'On hold while a problem is reviewed',
  COMPLETED: 'Completed',
  PARTIALLY_COMPLETED: 'Partly completed: some books changed hands',
  CANCELLED: 'Cancelled: no books changed hands',
  ACTIVE: 'Agreed',
};

export function exchangeStatusLabel(status: string): string {
  return EXCHANGE_STATUS_LABELS[status] ?? status;
}

export function charCount(text: string): number {
  return Array.from(text).length;
}

export function StateBadge({ state }: { state: DisputeState }) {
  return <Badge tone={STATE_TONES[state]}>{STATE_LABELS[state]}</Badge>;
}

/** What was reported, by whom, and the decision once there is one. */
export function DisputeSummary({ dispute }: { dispute: Dispute }) {
  return (
    <Card className="space-y-3">
      <div className="flex flex-wrap items-center justify-between gap-2">
        <h2 className="font-display text-xl font-semibold text-navy">{PROBLEM_LABELS[dispute.kind]}</h2>
        <StateBadge state={dispute.status} />
      </div>
      <p className="text-sm text-slate">
        “{dispute.bookTitle}” · reported by {dispute.reportedBy} on {formatDate(dispute.createdAt)}
      </p>
      <p className="whitespace-pre-line break-words text-navy">{dispute.description}</p>
      {dispute.resolution && (
        <div className="rounded-card bg-pink-light p-4">
          <p className="text-sm font-semibold text-navy">
            Moderator’s decision{dispute.resolvedAt ? `, ${formatDate(dispute.resolvedAt)}` : ''}
          </p>
          <p className="whitespace-pre-line break-words text-navy">{dispute.resolution}</p>
        </div>
      )}
    </Card>
  );
}

export function TransferLine({ transfer }: { transfer: DisputeTransfer }) {
  return (
    <p className="text-navy">
      “{transfer.bookTitle}” from {transfer.giverName} to {transfer.receiverName}:{' '}
      {transfer.status === 'COMPLETED' && transfer.completedAt
        ? `handed over ${formatDateTime(transfer.completedAt)}`
        : transfer.status === 'OVERDUE'
          ? `overdue since ${formatDateTime(transfer.dueAt)}`
          : `not handed over yet (due ${formatDateTime(transfer.dueAt)})`}
    </p>
  );
}

/** The condition everyone agreed to. Kept unchanged so it can be compared with what arrived. */
export function AgreedConditionCard({ agreed }: { agreed: AgreedCondition }) {
  return (
    <Card className="space-y-2">
      <h2 className="font-display text-lg font-semibold text-navy">Condition agreed in the exchange</h2>
      <p className="text-navy">
        {agreed.title} by {agreed.author}: <strong>{conditionLabel(agreed.condition)}</strong>
      </p>
      {agreed.conditionNotes && <p className="whitespace-pre-line break-words text-slate">{agreed.conditionNotes}</p>}
      {agreed.photoIds.length > 0 && (
        <ul className="flex flex-wrap gap-2" aria-label="Photos from the listing">
          {agreed.photoIds.map((id, index) => (
            <li key={id}>
              <img
                src={assetUrl(`/api/photos/${encodeURIComponent(id)}`)}
                alt={`Listing photo ${index + 1} of ${agreed.title}`}
                className="h-24 w-24 rounded-card border border-soft object-cover"
              />
            </li>
          ))}
        </ul>
      )}
    </Card>
  );
}

export function EvidenceGallery({ dispute, urlFor }: { dispute: Dispute; urlFor: (evidenceId: string) => string }) {
  if (dispute.evidence.length === 0) return <p className="text-slate">No photos yet.</p>;
  return (
    <ul className="flex flex-wrap gap-3" aria-label="Photos added to the report">
      {dispute.evidence.map((item, index) => (
        <li key={item.id} className="space-y-1">
          <a
            href={urlFor(item.id)}
            target="_blank"
            rel="noreferrer"
            className="block rounded-card focus-visible:outline focus-visible:outline-2 focus-visible:outline-rose-deep"
          >
            <img
              src={urlFor(item.id)}
              alt={`Photo ${index + 1}, added by ${item.uploadedBy}`}
              className="h-28 w-28 rounded-card border border-soft object-cover"
            />
          </a>
          <p className="text-xs text-slate">
            {item.uploadedBy}, {formatDate(item.createdAt)}
          </p>
        </li>
      ))}
    </ul>
  );
}

export function Timeline({ steps }: { steps: DisputeStep[] }) {
  return (
    <ol className="space-y-3 border-l-2 border-soft pl-4" aria-label="What has happened so far">
      {steps.map((step, index) => (
        <li key={`${step.createdAt}-${index}`}>
          <p className="text-sm text-navy">
            <strong>{step.by}</strong> {STEP_LABELS[step.type]}
            <span className="text-slate"> · {formatDateTime(step.createdAt)}</span>
          </p>
          {step.note && step.type !== 'OPENED' && (
            <p className="whitespace-pre-line break-words text-navy">{step.note}</p>
          )}
        </li>
      ))}
    </ol>
  );
}

/** A textarea with a character counter and the server's limit. */
export function TextBox({
  label,
  value,
  onChange,
  rows = 4,
  placeholder,
  minLength = 0,
}: {
  label: string;
  value: string;
  onChange: (value: string) => void;
  rows?: number;
  placeholder?: string;
  minLength?: number;
}) {
  const id = useId();
  const length = charCount(value.trim());
  const tooLong = length > MAX_DISPUTE_TEXT_LENGTH;
  return (
    <div>
      <label htmlFor={id} className="mb-1 block text-sm font-medium text-navy">
        {label}
      </label>
      <textarea
        id={id}
        rows={rows}
        value={value}
        onChange={(event) => onChange(event.target.value)}
        aria-describedby={`${id}-count`}
        aria-invalid={tooLong || undefined}
        placeholder={placeholder}
        className="w-full rounded-card border border-soft bg-white px-4 py-3 text-navy placeholder:text-slate focus:outline-none focus-visible:ring-2 focus-visible:ring-rose-deep"
      />
      <p id={`${id}-count`} className={`text-sm ${tooLong ? 'font-medium text-danger' : 'text-slate'}`}>
        {length}/{MAX_DISPUTE_TEXT_LENGTH}
        {minLength > 0 && length < minLength && ` · at least ${minLength} characters`}
      </p>
    </div>
  );
}

/** A statement form: submit trims, checks the limits, and reports server errors. */
export function useTextSubmit(minLength: number, send: (text: string) => Promise<void>) {
  const [text, setText] = useState('');
  const [busy, setBusy] = useState(false);
  const [problem, setProblem] = useState<string>();
  const length = charCount(text.trim());
  const valid = length >= Math.max(1, minLength) && length <= MAX_DISPUTE_TEXT_LENGTH;

  async function submit(event: FormEvent) {
    event.preventDefault();
    if (!valid) {
      setProblem(
        minLength > 1
          ? `Write ${minLength} to ${MAX_DISPUTE_TEXT_LENGTH} characters.`
          : `Write up to ${MAX_DISPUTE_TEXT_LENGTH} characters.`,
      );
      return;
    }
    setBusy(true);
    setProblem(undefined);
    try {
      await send(text.trim());
      setText('');
    } catch (failure) {
      setProblem(errorMessage(failure));
    } finally {
      setBusy(false);
    }
  }

  return { text, setText, busy, problem, submit };
}

export function FormProblem({ problem }: { problem?: string }) {
  return problem ? <Alert tone="error">{problem}</Alert> : null;
}
