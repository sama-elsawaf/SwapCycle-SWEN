// Arranging and confirming a handover: the meeting place, the time poll and
// the one-time handover codes. Endpoints are documented in docs/api/openapi.yaml.
import { api, ApiError, seg } from './client';
import type { HandoverStatus, IssuedCode, Meeting, MeetingPoint } from './types';

const UUID = /^[0-9a-f]{8}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{12}$/i;
const CODE = /^[0-9]{6}$/;

/** An id that cannot be an id is refused here, without a request, the same way the server would. */
function checkId(id: string, message: string): void {
  if (!UUID.test(id)) throw new ApiError(404, 'NOT_FOUND', message);
}

function exchangePath(exchangeId: string): string {
  checkId(exchangeId, 'This exchange was not found.');
  return `/exchanges/${seg(exchangeId)}`;
}

/** Public campus spots where a handover can happen. */
export function listMeetingPoints(signal?: AbortSignal): Promise<MeetingPoint[]> {
  return api.get<MeetingPoint[]>('/meeting-points', { signal });
}

/** The meeting for an exchange. The server answers 404 if you are not in the exchange. */
export async function getMeeting(exchangeId: string, signal?: AbortSignal): Promise<Meeting> {
  return api.get<Meeting>(`${exchangePath(exchangeId)}/meeting`, { signal });
}

export async function chooseMeetingPoint(exchangeId: string, meetingPointId: number): Promise<Meeting> {
  return api.patch<Meeting>(`${exchangePath(exchangeId)}/meeting`, { body: { meetingPointId } });
}

/** startsAt is ISO-8601 UTC, like "2026-12-06T10:00:00Z". */
export async function proposeTime(exchangeId: string, startsAt: string): Promise<Meeting> {
  return api.post<Meeting>(`${exchangePath(exchangeId)}/meeting/times`, { body: { startsAt } });
}

export async function voteForTime(exchangeId: string, optionId: string): Promise<Meeting> {
  const base = exchangePath(exchangeId);
  checkId(optionId, 'That time was not found.');
  return api.post<Meeting>(`${base}/meeting/times/${seg(optionId)}/vote`);
}

/** Progress of every book handover in the exchange. */
export async function getHandover(exchangeId: string, signal?: AbortSignal): Promise<HandoverStatus> {
  return api.get<HandoverStatus>(`${exchangePath(exchangeId)}/handover`, { signal });
}

/** Giver only. The code is returned once and never stored on the server. */
export async function createHandoverCode(exchangeId: string, transferId: string): Promise<IssuedCode> {
  const base = exchangePath(exchangeId);
  checkId(transferId, 'This transfer was not found.');
  return api.post<IssuedCode>(`${base}/handover/transfers/${seg(transferId)}/code`);
}

/** Receiver only. The code is checked on the server; a wrong one is counted. */
export async function confirmHandover(exchangeId: string, transferId: string, code: string): Promise<HandoverStatus> {
  const base = exchangePath(exchangeId);
  checkId(transferId, 'This transfer was not found.');
  if (!CODE.test(code)) throw new ApiError(400, 'VALIDATION_FAILED', 'Enter the 6-digit code.');
  return api.post<HandoverStatus>(`${base}/handover/transfers/${seg(transferId)}/confirm`, { body: { code } });
}
