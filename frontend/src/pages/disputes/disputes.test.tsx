import { render, screen, waitFor } from '@testing-library/react';
import userEvent from '@testing-library/user-event';
import { MemoryRouter, Route, Routes } from 'react-router-dom';
import { beforeEach, describe, expect, it, vi } from 'vitest';

import * as disputesApi from '../../api/disputes';
import * as handoverApi from '../../api/handover';
import type { DisputeDetail, HandoverTransfer } from '../../types';
import DisputeReview from '../moderator/DisputeReview';
import ModeratorDashboard from '../moderator/ModeratorDashboard';
import DisputeStatus from './DisputeStatus';
import ReportProblem, { problemsFor } from './ReportProblem';

vi.mock('../../api/disputes', async (importOriginal) => ({
  ...(await importOriginal<typeof import('../../api/disputes')>()),
  reportProblem: vi.fn(),
  getDispute: vi.fn(),
  listExchangeDisputes: vi.fn(),
  addDisputeStatement: vi.fn(),
  uploadDisputeEvidence: vi.fn(),
  getModerationQueue: vi.fn(),
  getModeratedDispute: vi.fn(),
  startDisputeReview: vi.fn(),
  closeDispute: vi.fn(),
}));
vi.mock('../../api/handover', () => ({ getHandover: vi.fn() }));

const api = vi.mocked(disputesApi);
const handover = vi.mocked(handoverApi);
const EX = '11111111-1111-4111-8111-111111111111';
const DID = '33333333-3333-4333-8333-333333333333';

function transfer(overrides: Partial<HandoverTransfer> = {}): HandoverTransfer {
  return {
    id: 't1',
    bookTitle: 'Dune',
    bookAuthor: 'Herbert',
    giverName: 'Sara',
    receiverName: 'You',
    role: 'RECEIVER',
    status: 'PENDING',
    dueAt: '2026-12-10T10:00:00Z',
    completedAt: null,
    ...overrides,
  };
}

function detail(overrides: Partial<DisputeDetail> = {}): DisputeDetail {
  return {
    id: DID,
    kind: 'NOT_RECEIVED',
    status: 'OPEN',
    bookTitle: 'Dune',
    description: 'Never arrived <b>at all</b>.',
    reportedBy: 'You',
    reportedByMe: true,
    resolution: null,
    resolvedAt: null,
    createdAt: '2026-12-06T10:00:00Z',
    updatedAt: '2026-12-06T10:00:00Z',
    open: true,
    evidence: [],
    timeline: [{ type: 'OPENED', by: 'You', mine: true, note: null, createdAt: '2026-12-06T10:00:00Z' }],
    exchange: { status: 'DISPUTED', agreed: null },
    ...overrides,
  };
}

function renderAt(path: string) {
  return render(
    <MemoryRouter initialEntries={[path]}>
      <Routes>
        <Route path="/exchanges/:exchangeId/disputes" element={<DisputeStatus />} />
        <Route path="/exchanges/:exchangeId/disputes/new" element={<ReportProblem />} />
        <Route path="/exchanges/:exchangeId/disputes/:disputeId" element={<DisputeStatus />} />
        <Route path="/moderator" element={<ModeratorDashboard />} />
        <Route path="/moderator/disputes/:disputeId" element={<DisputeReview />} />
      </Routes>
    </MemoryRouter>,
  );
}

beforeEach(() => {
  vi.resetAllMocks();
});

describe('problemsFor', () => {
  it('follows the server rules for each side of a handover', () => {
    expect(problemsFor(transfer())).toEqual(['NOT_RECEIVED', 'OTHER']);
    expect(problemsFor(transfer({ status: 'COMPLETED' }))).toEqual(['CONDITION', 'WRONG_BOOK', 'OTHER']);
    expect(problemsFor(transfer({ role: 'GIVER' }))).toEqual(['OTHER']);
    expect(problemsFor(transfer({ role: 'OBSERVER' }))).toEqual([]);
  });
});

describe('ReportProblem', () => {
  it('sends the chosen book, problem and trimmed description, then opens the report', async () => {
    handover.getHandover.mockResolvedValue({
      exchangeId: EX,
      state: 'PENDING',
      completedCount: 0,
      totalCount: 2,
      transfers: [transfer(), transfer({ id: 't2', role: 'OBSERVER', bookTitle: 'Emma' })],
    });
    api.reportProblem.mockResolvedValue(detail());
    api.getDispute.mockResolvedValue(detail());
    const user = userEvent.setup();
    renderAt(`/exchanges/${EX}/disputes/new`);

    await user.click(await screen.findByLabelText(/“Dune” from Sara to You/));
    expect(screen.queryByText(/Emma/)).not.toBeInTheDocument(); // Handovers you only watch are left out.
    expect(screen.queryByLabelText(/Worse condition/)).not.toBeInTheDocument();
    await user.click(screen.getByLabelText(/Book not received/));
    await user.type(screen.getByLabelText('What happened?'), '  Sara did not come.  ');
    await user.click(screen.getByRole('button', { name: 'Send report' }));

    await waitFor(() =>
      expect(api.reportProblem).toHaveBeenCalledWith(EX, {
        transferId: 't1',
        kind: 'NOT_RECEIVED',
        description: 'Sara did not come.',
      }),
    );
    expect(await screen.findByText(/Your report was sent/)).toBeInTheDocument();
  });

  it('asks for a longer description before sending', async () => {
    handover.getHandover.mockResolvedValue({
      exchangeId: EX,
      state: 'PENDING',
      completedCount: 0,
      totalCount: 1,
      transfers: [transfer()],
    });
    const user = userEvent.setup();
    renderAt(`/exchanges/${EX}/disputes/new?transfer=t1`);
    await user.click(await screen.findByLabelText(/Something else/));
    await user.type(screen.getByLabelText('What happened?'), 'short');
    await user.click(screen.getByRole('button', { name: 'Send report' }));
    expect(await screen.findByText(/10 to 2000 characters/)).toBeInTheDocument();
    expect(api.reportProblem).not.toHaveBeenCalled();
  });
});

describe('DisputeStatus', () => {
  it('shows the report as plain text with its record, and adds a statement', async () => {
    api.getDispute.mockResolvedValue(detail());
    api.addDisputeStatement.mockResolvedValue(
      detail({
        timeline: [
          ...detail().timeline,
          { type: 'STATEMENT', by: 'Sara', mine: false, note: 'I was there.', createdAt: '2026-12-06T11:00:00Z' },
        ],
      }),
    );
    const user = userEvent.setup();
    const { container } = renderAt(`/exchanges/${EX}/disputes/${DID}`);

    expect(await screen.findByText('Never arrived <b>at all</b>.')).toBeInTheDocument();
    expect(container.querySelector('b')).toBeNull();
    expect(screen.getByText('On hold while a problem is reviewed')).toBeInTheDocument();
    await user.type(screen.getByLabelText('Your statement'), 'Still waiting.');
    await user.click(screen.getByRole('button', { name: 'Add statement' }));
    await waitFor(() => expect(api.addDisputeStatement).toHaveBeenCalledWith(EX, DID, 'Still waiting.'));
    expect(await screen.findByText('I was there.')).toBeInTheDocument();
  });

  it('shows the decision and no forms once closed', async () => {
    api.getDispute.mockResolvedValue(
      detail({
        status: 'RESOLVED',
        open: false,
        resolution: 'Sara keeps Dune.',
        exchange: { status: 'PARTIALLY_COMPLETED', agreed: null },
      }),
    );
    renderAt(`/exchanges/${EX}/disputes/${DID}`);
    expect(await screen.findByText('Sara keeps Dune.')).toBeInTheDocument();
    expect(screen.getByText(/Partly completed/)).toBeInTheDocument();
    expect(screen.queryByRole('button', { name: 'Add statement' })).not.toBeInTheDocument();
    expect(screen.queryByRole('button', { name: 'Add a photo' })).not.toBeInTheDocument();
  });

  it('says not found for someone outside the exchange', async () => {
    api.getDispute.mockRejectedValue(new (await import('../../api/client')).ApiError(404, 'NOT_FOUND', 'x'));
    renderAt(`/exchanges/${EX}/disputes/${DID}`);
    expect(await screen.findByText(/not part of the exchange/)).toBeInTheDocument();
  });
});

describe('moderator pages', () => {
  it('lists open reports and filters by status', async () => {
    api.getModerationQueue.mockResolvedValue({
      items: [detail({ reportedBy: 'Ali' })],
      page: 1,
      pageSize: 20,
      total: 1,
    });
    const user = userEvent.setup();
    renderAt('/moderator');
    expect(await screen.findByRole('link', { name: /Book not received: “Dune”/ })).toBeInTheDocument();
    expect(api.getModerationQueue).toHaveBeenLastCalledWith({ status: undefined, page: 1, pageSize: 20 });
    await user.click(screen.getByRole('tab', { name: 'Resolved' }));
    await waitFor(() =>
      expect(api.getModerationQueue).toHaveBeenLastCalledWith({ status: 'RESOLVED', page: 1, pageSize: 20 }),
    );
  });

  it('takes a report into review and records a decision', async () => {
    api.getModeratedDispute.mockResolvedValue(
      detail({
        reportedBy: 'Ali',
        exchange: { status: 'DISPUTED', agreed: null, readers: ['Sara', 'Ali'], transfers: [] },
      }),
    );
    api.startDisputeReview.mockResolvedValue(detail({ status: 'IN_REVIEW' }));
    api.closeDispute.mockResolvedValue(
      detail({ status: 'DISMISSED', open: false, resolution: 'No problem found here.' }),
    );
    const user = userEvent.setup();
    renderAt(`/moderator/disputes/${DID}`);

    expect(await screen.findByText('Readers: Sara, Ali')).toBeInTheDocument();
    await user.click(screen.getByRole('button', { name: 'Start review' }));
    await waitFor(() => expect(api.startDisputeReview).toHaveBeenCalledWith(DID));
    expect(await screen.findByText('With a moderator')).toBeInTheDocument();

    await user.click(screen.getByLabelText(/Dismiss/));
    await user.type(screen.getByLabelText('Explain the decision to the readers'), 'No problem found here.');
    await user.click(screen.getByRole('button', { name: 'Record decision' }));
    await waitFor(() =>
      expect(api.closeDispute).toHaveBeenCalledWith(DID, {
        outcome: 'DISMISSED',
        resolution: 'No problem found here.',
      }),
    );
    expect(await screen.findByText('No problem found here.', { selector: 'p' })).toBeInTheDocument();
  });
});
