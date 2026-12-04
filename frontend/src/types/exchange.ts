// Exchange types. They mirror the Exchange schemas in docs/api/openapi.yaml.

export type ExchangeStatus =
  | 'PROPOSED'
  | 'ACTIVE'
  | 'COMPLETED'
  | 'PARTIALLY_COMPLETED'
  | 'REJECTED'
  | 'EXPIRED'
  | 'CANCELLED'
  | 'DISPUTED';

export type ParticipantResponse = 'PENDING' | 'ACCEPTED' | 'REJECTED';

export type ExchangeEventType =
  | 'PROPOSED'
  | 'ACCEPTED'
  | 'ACTIVATED'
  | 'REJECTED'
  | 'WITHDRAWN'
  | 'REVISED'
  | 'EXPIRED';

/** A book as it was when the exchange was proposed (condition and photos are frozen). */
export interface ExchangeBook {
  copyId: string;
  title: string;
  author: string;
  edition: string;
  language: string;
  genre: string;
  condition: string;
  conditionNotes: string;
  photos: { id: string; url: string }[];
}

/** One reader's side of an exchange: gives one book, receives another. */
export interface ExchangeParticipant {
  user: { id: string; displayName: string };
  gives: ExchangeBook;
  receives: ExchangeBook;
  response: ParticipantResponse;
  /** True once this reader's book has been handed over (set by the handover module). */
  transferred: boolean;
}

export interface ExchangeEvent {
  type: ExchangeEventType;
  userId: string | null;
  at: string;
}

export interface Exchange {
  id: string;
  status: ExchangeStatus;
  /** Plain-language reason this exchange was proposed. */
  explanation: string;
  proposerId: string;
  previousExchangeId: string | null;
  replacedByExchangeId: string | null;
  /** Only set while the proposal is waiting for answers. */
  expiresAt: string | null;
  createdAt: string;
  acceptedAt: string | null;
  closedAt: string | null;
  participants: ExchangeParticipant[];
  events: ExchangeEvent[];
}

export interface ExchangePage {
  items: Exchange[];
  page: number;
  pageSize: number;
  total: number;
}

export const STATUS_LABELS: Record<ExchangeStatus, string> = {
  PROPOSED: 'Waiting for responses',
  ACTIVE: 'Everyone accepted',
  COMPLETED: 'Completed',
  PARTIALLY_COMPLETED: 'Partly completed',
  REJECTED: 'Declined',
  EXPIRED: 'Expired',
  CANCELLED: 'Cancelled',
  DISPUTED: 'In dispute',
};

export const EVENT_LABELS: Record<ExchangeEventType, string> = {
  PROPOSED: 'Offer made',
  ACCEPTED: 'Accepted',
  ACTIVATED: 'Everyone accepted',
  REJECTED: 'Declined',
  WITHDRAWN: 'Cancelled',
  REVISED: 'Replaced by a new offer',
  EXPIRED: 'Expired, books released',
};
