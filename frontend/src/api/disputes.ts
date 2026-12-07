// Problem reports (disputes) for readers, and the moderation queue.
// Endpoints are documented in docs/api/openapi.yaml.
import { checkPhotoFile } from './books';
import { api, ApiError, assetUrl, seg } from './client';
import type {
  Dispute,
  DisputeDecision,
  DisputeDetail,
  DisputeEvidence,
  DisputePage,
  DisputeState,
  NewDispute,
} from './types';

const UUID = /^[0-9a-f]{8}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{12}$/i;

/** Same limits as the server, counted in characters. */
export const MIN_DESCRIPTION_LENGTH = 10;
export const MAX_DISPUTE_TEXT_LENGTH = 2000;
export const MAX_EVIDENCE_FILES = 5;

/** An id that cannot be an id is refused here, without a request, the same way the server would. */
function checkId(id: string, message: string): string {
  if (!UUID.test(id)) throw new ApiError(404, 'NOT_FOUND', message);
  return seg(id);
}

function exchangePath(exchangeId: string): string {
  return `/exchanges/${checkId(exchangeId, 'This exchange was not found.')}/disputes`;
}

function disputePath(exchangeId: string, disputeId: string): string {
  return `${exchangePath(exchangeId)}/${checkId(disputeId, 'This problem report was not found.')}`;
}

function moderationPath(disputeId: string): string {
  return `/moderation/disputes/${checkId(disputeId, 'This problem report was not found.')}`;
}

// ---- readers ----

export async function listExchangeDisputes(exchangeId: string, signal?: AbortSignal): Promise<Dispute[]> {
  return api.get<Dispute[]>(exchangePath(exchangeId), { signal });
}

export async function reportProblem(exchangeId: string, report: NewDispute): Promise<DisputeDetail> {
  return api.post<DisputeDetail>(exchangePath(exchangeId), { body: report });
}

export async function getDispute(exchangeId: string, disputeId: string, signal?: AbortSignal): Promise<DisputeDetail> {
  return api.get<DisputeDetail>(disputePath(exchangeId, disputeId), { signal });
}

export async function addDisputeStatement(exchangeId: string, disputeId: string, note: string): Promise<DisputeDetail> {
  return api.post<DisputeDetail>(`${disputePath(exchangeId, disputeId)}/statements`, { body: { note } });
}

/** One JPEG or PNG, up to 5 MB. The server checks the real file type too. */
export async function uploadDisputeEvidence(
  exchangeId: string,
  disputeId: string,
  file: File,
): Promise<DisputeEvidence> {
  const problem = checkPhotoFile(file);
  if (problem) throw new ApiError(400, 'VALIDATION_FAILED', problem);
  const formData = new FormData();
  formData.append('file', file);
  return api.post<DisputeEvidence>(`${disputePath(exchangeId, disputeId)}/evidence`, { formData });
}

/** For <img src>. The server checks that you take part in the exchange before sending the photo. */
export function disputeEvidenceUrl(exchangeId: string, disputeId: string, evidenceId: string): string {
  return assetUrl(`/api${disputePath(exchangeId, disputeId)}/evidence/${checkId(evidenceId, 'Photo not found.')}`);
}

// ---- moderators ----

/** The queue, oldest first. Without a status: every report that is still open. */
export async function getModerationQueue(
  params: { status?: DisputeState; page?: number; pageSize?: number } = {},
  signal?: AbortSignal,
): Promise<DisputePage> {
  return api.get<DisputePage>('/moderation/disputes', { query: params, signal });
}

export async function getModeratedDispute(disputeId: string, signal?: AbortSignal): Promise<DisputeDetail> {
  return api.get<DisputeDetail>(moderationPath(disputeId), { signal });
}

export async function startDisputeReview(disputeId: string): Promise<DisputeDetail> {
  return api.post<DisputeDetail>(`${moderationPath(disputeId)}/review`);
}

export async function closeDispute(disputeId: string, decision: DisputeDecision): Promise<DisputeDetail> {
  return api.post<DisputeDetail>(`${moderationPath(disputeId)}/resolve`, { body: decision });
}

export function moderatorEvidenceUrl(disputeId: string, evidenceId: string): string {
  return assetUrl(`/api${moderationPath(disputeId)}/evidence/${checkId(evidenceId, 'Photo not found.')}`);
}
