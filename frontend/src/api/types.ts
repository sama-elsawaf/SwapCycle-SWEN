// Types for the Sprint 1 API contract (docs/api/openapi.yaml).
// If the spec changes, change this file in the same commit.

/** Wire format: every success is { data }, every failure is { error }. */
export interface ApiSuccess<T> {
  data: T;
}

export const ERROR_CODES = [
  'VALIDATION_FAILED',
  'UNAUTHORIZED',
  'FORBIDDEN',
  'NOT_FOUND',
  'CONFLICT',
  'RATE_LIMITED',
  'PAYLOAD_TOO_LARGE',
  'UNSUPPORTED_MEDIA_TYPE',
  'INTERNAL',
] as const;
export type ServerErrorCode = (typeof ERROR_CODES)[number];

/** Codes the client itself can produce when no usable server reply exists. */
export type ClientErrorCode = 'NETWORK_ERROR' | 'UNKNOWN';
export type ApiErrorCode = ServerErrorCode | ClientErrorCode;

// ---- Enums (as const arrays so the UI can build dropdowns and chips) ----

export const ROLES = ['READER', 'MODERATOR'] as const;
export type Role = (typeof ROLES)[number];

export const INTEREST_CATEGORIES = [
  'FICTION',
  'NON_FICTION',
  'SCIENCE',
  'TECHNOLOGY',
  'ART_DESIGN',
  'SELF_HELP',
  'BUSINESS',
  'OTHER',
] as const;
export type InterestCategory = (typeof INTEREST_CATEGORIES)[number];

export const GENRES = [
  'FICTION',
  'MYSTERY',
  'SCIENCE_FICTION',
  'FANTASY',
  'ROMANCE',
  'THRILLER',
  'BIOGRAPHY',
  'HISTORY',
  'TRAVEL',
  'SCIENCE',
  'TECHNOLOGY',
  'ART_DESIGN',
  'SELF_HELP',
  'BUSINESS',
  'POETRY',
  'OTHER',
] as const;
export type Genre = (typeof GENRES)[number];

/** Ordered best to worst. */
export const BOOK_CONDITIONS = ['NEW', 'LIKE_NEW', 'GOOD', 'FAIR', 'POOR'] as const;
export type BookCondition = (typeof BOOK_CONDITIONS)[number];

export const COPY_STATUSES = ['AVAILABLE', 'RESERVED', 'TRANSFERRED', 'WITHDRAWN'] as const;
export type CopyStatus = (typeof COPY_STATUSES)[number];

/** ISO 639-1, lower case, e.g. "en". */
export type LanguageCode = string;

// ---- Accounts ----

export interface MeetingArea {
  id: number;
  name: string;
}

export interface PrivacySettings {
  showMeetingArea: boolean;
  showInterests: boolean;
}

export interface RegisterRequest {
  email: string;
  password: string;
  displayName: string;
  dateOfBirth: string; // YYYY-MM-DD
}

export interface LoginRequest {
  email: string;
  password: string;
}

/** Your own account. Only ever returned to you. */
export interface CurrentUser {
  id: string;
  email: string;
  displayName: string;
  role: Role;
  meetingArea: MeetingArea | null;
  interests: InterestCategory[];
  privacy: PrivacySettings;
  onboardingCompleted: boolean;
}

/** What other readers see. Hidden fields are null. */
export interface PublicProfile {
  id: string;
  displayName: string;
  meetingArea: MeetingArea | null;
  interests: InterestCategory[] | null;
  memberSince: string;
}

/** Every field is optional; only the ones sent are changed. */
export interface ProfileUpdate {
  displayName?: string;
  meetingAreaId?: number | null;
  interests?: InterestCategory[];
  privacy?: PrivacySettings;
  onboardingCompleted?: boolean;
}

export interface PasswordResetConfirm {
  token: string;
  newPassword: string;
}

// ---- Books ----

export interface BookInput {
  title: string;
  author: string;
  edition?: string;
  language: LanguageCode;
  genre: Genre;
  condition: BookCondition;
  conditionNotes?: string;
  exchangeAreaId?: number | null;
}

export interface BookPhoto {
  id: string;
  /** Server path such as /api/photos/<uuid>. Pass it through assetUrl() before use. */
  url: string;
}

/** Only the display name of the owner is public. */
export interface OwnerSummary {
  id: string;
  displayName: string;
}

export interface BookListing {
  /** The BookCopy id. */
  id: string;
  title: string;
  author: string;
  edition: string;
  language: LanguageCode;
  genre: Genre;
  condition: BookCondition;
  conditionNotes: string;
  status: CopyStatus;
  exchangeArea: MeetingArea | null;
  owner: OwnerSummary;
  photos: BookPhoto[];
  createdAt: string;
}

export interface Page<T> {
  items: T[];
  page: number;
  pageSize: number;
  total: number;
}
export type BookListingPage = Page<BookListing>;

/** Pagination query. page is 1-based, pageSize is at most 50 (server default 20). */
export interface PageParams {
  page?: number;
  pageSize?: number;
}

export interface BookSearchParams extends PageParams {
  /** Matches title or author. */
  q?: string;
  title?: string;
  author?: string;
  genre?: Genre;
  language?: LanguageCode;
  minCondition?: BookCondition;
  areaId?: number;
}

// ---- Wish list ----

export type WishItemKind = 'TITLE' | 'INTEREST';

export const WISH_PRIORITIES = ['HIGH', 'MEDIUM', 'LOW'] as const;
export type WishPriority = (typeof WISH_PRIORITIES)[number];

/** TITLE needs a title (author optional). INTEREST needs a genre and no title. */
export type WishItemInput =
  | {
      kind: 'TITLE';
      title: string;
      author?: string;
      language?: LanguageCode | null;
      minCondition?: BookCondition | null;
      /** Defaults to MEDIUM on the server. */
      priority?: WishPriority;
    }
  | {
      kind: 'INTEREST';
      genre: Genre;
      language?: LanguageCode | null;
      minCondition?: BookCondition | null;
      priority?: WishPriority;
    };

/** PATCH /wishlist/{id}: send at least one field. */
export interface WishItemUpdate {
  priority?: WishPriority;
  /** true = "Got it" (found); false = still wanted. */
  fulfilled?: boolean;
}

export interface WishItem {
  id: string;
  kind: WishItemKind;
  title: string | null;
  author: string | null;
  genre: Genre | null;
  language: LanguageCode | null;
  minCondition: BookCondition | null;
  priority: WishPriority;
  /** True once the reader marked it "Got it". */
  fulfilled: boolean;
  fulfilledAt: string | null;
  createdAt: string;
}

// ---- Matching and recommendations ----

export const MATCH_REASON_CODES = ['WISHLIST_TITLE', 'WISHLIST_INTEREST', 'LANGUAGE', 'CONDITION'] as const;
export type MatchReasonCode = (typeof MATCH_REASON_CODES)[number];

export interface MatchReason {
  code: MatchReasonCode;
  /** Plain-language reason, already written for the viewer. */
  text: string;
}

export interface MatchBook {
  copyId: string;
  title: string;
  author: string;
  edition: string;
  language: LanguageCode;
  genre: Genre;
  condition: BookCondition;
  exchangeArea: MeetingArea | null;
}

/** One hand-over. The viewer appears with displayName "You". */
export interface MatchLeg {
  giver: OwnerSummary;
  receiver: OwnerSummary;
  book: MatchBook;
  reasons: MatchReason[];
}

/** A suggested 2- or 3-way swap, from the viewer's point of view. */
export interface Match {
  /** The swap's dedupe key (64 hex characters). */
  id: string;
  size: 2 | 3;
  summary: string;
  youGive: MatchBook;
  youReceive: MatchBook;
  /** Hand-overs in order, starting with the viewer's. */
  legs: MatchLeg[];
}
export type MatchPage = Page<Match>;

export interface Recommendation {
  listing: BookListing;
  reasons: string[];
}
export type RecommendationPage = Page<Recommendation>;

// ---- Handover (meeting, time poll, handover codes) ----

export interface MeetingPoint {
  id: number;
  name: string;
  description: string;
  area: MeetingArea;
}

export interface MeetingTimeOption {
  id: string;
  /** ISO-8601 UTC. */
  startsAt: string;
  votes: number;
  votedByMe: boolean;
  proposedByMe: boolean;
}

/** The meeting for one exchange, from the viewer's point of view. */
export interface Meeting {
  exchangeId: string;
  meetingPoint: MeetingPoint | null;
  /** Set once the meeting is confirmed. */
  scheduledAt: string | null;
  confirmed: boolean;
  participantCount: number;
  timeOptions: MeetingTimeOption[];
}

export type TransferStatus = 'PENDING' | 'COMPLETED' | 'OVERDUE';
export type TransferRole = 'GIVER' | 'RECEIVER' | 'OBSERVER';
/** PARTIAL: some books have changed hands and some have not. */
export type HandoverState = 'PENDING' | 'PARTIAL' | 'COMPLETE';

export interface HandoverTransfer {
  id: string;
  bookTitle: string;
  bookAuthor: string;
  /** "You" when the viewer is the giver. */
  giverName: string;
  /** "You" when the viewer is the receiver. */
  receiverName: string;
  role: TransferRole;
  status: TransferStatus;
  dueAt: string;
  completedAt: string | null;
}

export interface HandoverStatus {
  exchangeId: string;
  state: HandoverState;
  completedCount: number;
  totalCount: number;
  transfers: HandoverTransfer[];
}

/** The giver's one-time code. Shown once; the server keeps only a hash. */
export interface IssuedCode {
  code: string;
  expiresAt: string;
}

// ---- reviews ----------------------------------------------------------------

/** A rating (1 to 5 stars) and optional comment one reader left about another. */
export interface Review {
  id: string;
  rating: number;
  comment: string;
  reviewerName: string;
  createdAt: string;
}

/** Someone you swapped with in one exchange. Identified by a transfer id, never a user id. */
export interface ReviewTarget {
  transferId: string;
  readerName: string;
  bookTitles: string[];
  /** At least one book has changed hands between you. Reviews are allowed only then. */
  handedOver: boolean;
  canReview: boolean;
  myReview: Review | null;
}

export interface ExchangeReviews {
  targets: ReviewTarget[];
}

/** Reviews about one reader, newest first. averageRating is null while there are none. */
export interface ReaderReviews {
  items: Review[];
  page: number;
  pageSize: number;
  total: number;
  averageRating: number | null;
}

export interface NewReview {
  transferId: string;
  rating: number;
  comment?: string;
}

// ---- disputes and moderation -------------------------------------------------

/** Problems a reader can report. OVERDUE reports are opened by SwapCycle when a handover is late. */
export const REPORTABLE_PROBLEMS = ['NOT_RECEIVED', 'CONDITION', 'WRONG_BOOK', 'OTHER'] as const;
export type ReportableProblem = (typeof REPORTABLE_PROBLEMS)[number];
export type DisputeKind = ReportableProblem | 'OVERDUE';
export const DISPUTE_STATES = ['OPEN', 'IN_REVIEW', 'RESOLVED', 'DISMISSED'] as const;
export type DisputeState = (typeof DISPUTE_STATES)[number];
export type DisputeStepType = 'OPENED' | 'STATEMENT' | 'EVIDENCE_ADDED' | 'IN_REVIEW' | 'RESOLVED' | 'DISMISSED';

/** A photo attached to a problem report. Load it with disputeEvidenceUrl(). */
export interface DisputeEvidence {
  id: string;
  /** "You" for your own uploads. */
  uploadedBy: string;
  mine: boolean;
  contentType: 'image/jpeg' | 'image/png';
  createdAt: string;
}

/** One step in a report's record. Nothing is ever edited or removed. */
export interface DisputeStep {
  type: DisputeStepType;
  /** "You", a reader's name, "A moderator" (for readers) or "SwapCycle" (the overdue check). */
  by: string;
  mine: boolean;
  note: string | null;
  createdAt: string;
}

export interface Dispute {
  id: string;
  kind: DisputeKind;
  status: DisputeState;
  bookTitle: string;
  description: string;
  reportedBy: string;
  reportedByMe: boolean;
  resolution: string | null;
  resolvedAt: string | null;
  createdAt: string;
  updatedAt: string;
  /** OPEN or IN_REVIEW. */
  open: boolean;
  /** Moderators only. */
  exchangeId?: string;
  evidence: DisputeEvidence[];
  timeline: DisputeStep[];
}

export interface DisputeTransfer {
  id: string;
  bookTitle: string;
  bookAuthor: string;
  giverName: string;
  receiverName: string;
  status: TransferStatus;
  dueAt: string;
  completedAt: string | null;
}

/** The book as everyone agreed it when the exchange was accepted. Never changed. */
export interface AgreedCondition {
  title: string;
  author: string;
  condition: BookCondition;
  conditionNotes: string;
  photoIds: string[];
}

export interface DisputeDetail extends Dispute {
  exchange: {
    status: string;
    transfer?: DisputeTransfer;
    agreed: AgreedCondition | null;
    /** Moderators only. */
    readers?: string[];
    /** Moderators only: every handover in the exchange. */
    transfers?: DisputeTransfer[];
  };
}

export interface DisputePage {
  items: Dispute[];
  page: number;
  pageSize: number;
  total: number;
}

export interface NewDispute {
  transferId: string;
  kind: ReportableProblem;
  description: string;
}

export interface DisputeDecision {
  outcome: 'RESOLVED' | 'DISMISSED';
  resolution: string;
}
