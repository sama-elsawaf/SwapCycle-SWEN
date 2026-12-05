import { fireEvent, render, screen, waitFor } from '@testing-library/react';
import userEvent from '@testing-library/user-event';
import { MemoryRouter, Route, Routes } from 'react-router-dom';
import { beforeEach, describe, expect, it, vi } from 'vitest';

import { ApiError } from '../../api/client';
import * as handoverApi from '../../api/handover';
import type { HandoverStatus, HandoverTransfer, Meeting, MeetingPoint } from '../../types';
import ExchangeCompleted from './ExchangeCompleted';
import HandoverConfirmation from './HandoverConfirmation';
import MeetingArrangement from './MeetingArrangement';
import TimePoll from './TimePoll';

vi.mock('../../api/handover', () => ({
  listMeetingPoints: vi.fn(),
  getMeeting: vi.fn(),
  chooseMeetingPoint: vi.fn(),
  proposeTime: vi.fn(),
  voteForTime: vi.fn(),
  getHandover: vi.fn(),
  createHandoverCode: vi.fn(),
  confirmHandover: vi.fn(),
}));

const api = vi.mocked(handoverApi);
const EX = '11111111-1111-4111-8111-111111111111';

const points: MeetingPoint[] = [
  { id: 1, name: 'Library front desk', description: 'Staffed and well lit.', area: { id: 1, name: 'Main Library' } },
  { id: 2, name: 'Union desk', description: '', area: { id: 2, name: 'Student Union' } },
];

function meeting(overrides: Partial<Meeting> = {}): Meeting {
  return {
    exchangeId: EX,
    meetingPoint: null,
    scheduledAt: null,
    confirmed: false,
    participantCount: 2,
    timeOptions: [],
    ...overrides,
  };
}

function transfer(overrides: Partial<HandoverTransfer> = {}): HandoverTransfer {
  return {
    id: 't1',
    bookTitle: 'Dune',
    bookAuthor: 'Frank Herbert',
    giverName: 'You',
    receiverName: 'Bob',
    role: 'GIVER',
    status: 'PENDING',
    dueAt: '2026-12-11T12:00:00Z',
    completedAt: null,
    ...overrides,
  };
}

function handover(transfers: HandoverTransfer[], state: HandoverStatus['state'] = 'PENDING'): HandoverStatus {
  return {
    exchangeId: EX,
    state,
    completedCount: transfers.filter((t) => t.status === 'COMPLETED').length,
    totalCount: transfers.length,
    transfers,
  };
}

function renderAt(path: string) {
  return render(
    <MemoryRouter initialEntries={[path]}>
      <Routes>
        <Route path="/exchanges/:exchangeId/meeting" element={<MeetingArrangement />} />
        <Route path="/exchanges/:exchangeId/meeting/times" element={<TimePoll />} />
        <Route path="/exchanges/:exchangeId/handover" element={<HandoverConfirmation />} />
        <Route path="/exchanges/:exchangeId/completed" element={<ExchangeCompleted />} />
      </Routes>
    </MemoryRouter>,
  );
}

beforeEach(() => {
  vi.resetAllMocks();
  api.listMeetingPoints.mockResolvedValue(points);
});

describe('MeetingArrangement', () => {
  it('lists the meeting points by area and saves the one you pick', async () => {
    api.getMeeting.mockResolvedValue(meeting());
    api.chooseMeetingPoint.mockResolvedValue(meeting({ meetingPoint: points[1] }));
    renderAt(`/exchanges/${EX}/meeting`);

    expect(await screen.findByText('Main Library')).toBeInTheDocument();
    expect(screen.getByText('Student Union')).toBeInTheDocument();
    expect(screen.getByRole('button', { name: 'Save meeting point' })).toBeDisabled();

    await userEvent.click(screen.getByLabelText(/Union desk/));
    await userEvent.click(screen.getByRole('button', { name: 'Save meeting point' }));

    expect(api.chooseMeetingPoint).toHaveBeenCalledWith(EX, 2);
    expect(await screen.findByText(/Meeting point:/)).toHaveTextContent('Union desk');
  });

  it('shows the confirmed meeting instead of the picker', async () => {
    api.getMeeting.mockResolvedValue(
      meeting({ meetingPoint: points[0], confirmed: true, scheduledAt: '2026-12-06T10:00:00Z' }),
    );
    renderAt(`/exchanges/${EX}/meeting`);
    expect(await screen.findByText('Meeting confirmed')).toBeInTheDocument();
    expect(screen.getByRole('link', { name: 'Go to the handover' })).toBeInTheDocument();
    expect(screen.queryByRole('button', { name: 'Save meeting point' })).not.toBeInTheDocument();
  });

  it('tells a stranger the exchange was not found', async () => {
    api.getMeeting.mockRejectedValue(new ApiError(404, 'NOT_FOUND', 'Exchange not found.'));
    renderAt(`/exchanges/${EX}/meeting`);
    expect(await screen.findByRole('alert')).toHaveTextContent('not found');
  });
});

describe('TimePoll', () => {
  const option = { id: 'o1', startsAt: '2026-12-06T10:00:00Z', votes: 1, votedByMe: false, proposedByMe: false };

  it('lets you vote for a proposed time', async () => {
    api.getMeeting.mockResolvedValue(meeting({ meetingPoint: points[0], timeOptions: [option] }));
    api.voteForTime.mockResolvedValue(meeting({ meetingPoint: points[0], timeOptions: [{ ...option, votes: 2, votedByMe: true }] }));
    renderAt(`/exchanges/${EX}/meeting/times`);

    expect(await screen.findByText(/1 of 2 readers can make it/)).toBeInTheDocument();
    await userEvent.click(screen.getByRole('button', { name: /Vote for/ }));

    expect(api.voteForTime).toHaveBeenCalledWith(EX, 'o1');
    expect(await screen.findByText('You voted')).toBeInTheDocument();
    expect(screen.getByText(/2 of 2 readers can make it/)).toBeInTheDocument();
  });

  it('sends a suggested time as UTC', async () => {
    api.getMeeting.mockResolvedValue(meeting());
    api.proposeTime.mockResolvedValue(meeting({ timeOptions: [option] }));
    renderAt(`/exchanges/${EX}/meeting/times`);

    const local = '2026-12-06T10:00';
    fireEvent.change(await screen.findByLabelText('Date and time'), { target: { value: local } });
    await userEvent.click(screen.getByRole('button', { name: 'Suggest this time' }));

    const expected = new Date(local).toISOString().replace(/\.\d{3}Z$/, 'Z');
    expect(api.proposeTime).toHaveBeenCalledWith(EX, expected);
  });

  it('shows a server error when a time is refused', async () => {
    api.getMeeting.mockResolvedValue(meeting());
    api.proposeTime.mockRejectedValue(new ApiError(400, 'VALIDATION_FAILED', 'Choose a time in the future.'));
    renderAt(`/exchanges/${EX}/meeting/times`);

    fireEvent.change(await screen.findByLabelText('Date and time'), { target: { value: '2020-01-01T10:00' } });
    await userEvent.click(screen.getByRole('button', { name: 'Suggest this time' }));
    expect(await screen.findByRole('alert')).toHaveTextContent('Choose a time in the future.');
  });

  it('says so when the meeting is confirmed', async () => {
    api.getMeeting.mockResolvedValue(
      meeting({ meetingPoint: points[0], confirmed: true, scheduledAt: '2026-12-06T10:00:00Z', timeOptions: [option] }),
    );
    renderAt(`/exchanges/${EX}/meeting/times`);
    expect(await screen.findByText(/Meeting confirmed for/)).toHaveTextContent('Library front desk');
    expect(screen.queryByRole('button', { name: 'Suggest this time' })).not.toBeInTheDocument();
  });
});

describe('HandoverConfirmation', () => {
  it('shows the giver a code to show the receiver', async () => {
    api.getHandover.mockResolvedValue(handover([transfer()]));
    api.createHandoverCode.mockResolvedValue({ code: '482913', expiresAt: '2026-12-06T12:00:00Z' });
    renderAt(`/exchanges/${EX}/handover`);

    await userEvent.click(await screen.findByRole('button', { name: 'Show my code' }));
    expect(api.createHandoverCode).toHaveBeenCalledWith(EX, 't1');
    expect(await screen.findByText('482913')).toBeInTheDocument();
    expect(screen.getByRole('button', { name: 'Make a new code' })).toBeInTheDocument();
  });

  it('lets the receiver confirm with the code and goes to the finish page', async () => {
    const mine = transfer({ role: 'RECEIVER', giverName: 'Bob', receiverName: 'You' });
    const finished = handover([{ ...mine, status: 'COMPLETED', completedAt: '2026-12-06T10:05:00Z' }], 'COMPLETE');
    api.confirmHandover.mockResolvedValue(finished);
    // First load: still waiting. Every load after the confirmation: finished.
    api.getHandover.mockResolvedValueOnce(handover([mine])).mockResolvedValue(finished);
    renderAt(`/exchanges/${EX}/handover`);

    const confirm = await screen.findByRole('button', { name: 'I received this book' });
    expect(confirm).toBeDisabled();
    await userEvent.type(screen.getByLabelText('Code from the giver'), '12a345b6');  // Letters are dropped.
    await userEvent.click(confirm);

    expect(api.confirmHandover).toHaveBeenCalledWith(EX, 't1', '123456');
    await waitFor(() => expect(screen.getByRole('heading', { name: 'Exchange completed' })).toBeInTheDocument());
  });

  it('shows the server message for a wrong code and stays on the page', async () => {
    api.getHandover.mockResolvedValue(handover([transfer({ role: 'RECEIVER' })]));
    api.confirmHandover.mockRejectedValue(new ApiError(400, 'VALIDATION_FAILED', 'That code is not right. 4 tries left.'));
    renderAt(`/exchanges/${EX}/handover`);

    await userEvent.type(await screen.findByLabelText('Code from the giver'), '000000');
    await userEvent.click(screen.getByRole('button', { name: 'I received this book' }));
    expect(await screen.findByRole('alert')).toHaveTextContent('4 tries left');
  });

  it('shows partial progress and an overdue book', async () => {
    api.getHandover.mockResolvedValue(
      handover(
        [
          transfer({ id: 't1', status: 'COMPLETED', completedAt: '2026-12-06T10:05:00Z' }),
          transfer({ id: 't2', bookTitle: 'Emma', role: 'RECEIVER', status: 'OVERDUE' }),
        ],
        'PARTIAL',
      ),
    );
    renderAt(`/exchanges/${EX}/handover`);
    expect(await screen.findByText(/1 of 2 books handed over/)).toHaveTextContent('only partly done');
    expect(screen.getByText('Overdue')).toBeInTheDocument();
    expect(screen.getByText('Handed over')).toBeInTheDocument();
    expect(screen.getByText(/still finish it with a code/)).toBeInTheDocument();
  });
});

describe('ExchangeCompleted', () => {
  it('lists the books once everything has changed hands', async () => {
    api.getHandover.mockResolvedValue(
      handover([transfer({ status: 'COMPLETED', completedAt: '2026-12-06T10:05:00Z' })], 'COMPLETE'),
    );
    renderAt(`/exchanges/${EX}/completed`);
    expect(await screen.findByRole('heading', { name: 'Exchange completed' })).toBeInTheDocument();
    expect(screen.getByText('Dune')).toBeInTheDocument();
    expect(screen.getByRole('link', { name: 'Find another swap' })).toHaveAttribute('href', '/matches');
  });

  it('does not claim success while books are still to come', async () => {
    api.getHandover.mockResolvedValue(handover([transfer()], 'PENDING'));
    renderAt(`/exchanges/${EX}/completed`);
    expect(await screen.findByRole('heading', { name: 'Not finished yet' })).toBeInTheDocument();
    expect(screen.queryByRole('heading', { name: 'Exchange completed' })).not.toBeInTheDocument();
  });
});
