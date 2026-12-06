import { render, screen, waitFor, within } from '@testing-library/react';
import userEvent from '@testing-library/user-event';
import { MemoryRouter, Route, Routes } from 'react-router-dom';
import { beforeEach, describe, expect, it, vi } from 'vitest';

import { ApiError } from '../../api/client';
import * as reviewsApi from '../../api/reviews';
import type { Review, ReviewTarget } from '../../types';
import ReaderReviewList from '../profile/ReaderReviewList';
import LeaveReview from './LeaveReview';

vi.mock('../../api/reviews', () => ({
  getExchangeReviews: vi.fn(),
  leaveReview: vi.fn(),
  getReaderReviews: vi.fn(),
}));

const api = vi.mocked(reviewsApi);
const EX = '11111111-1111-4111-8111-111111111111';
const READER = '33333333-3333-4333-8333-333333333333';

function target(overrides: Partial<ReviewTarget> = {}): ReviewTarget {
  return {
    transferId: 't1',
    readerName: 'Ali',
    bookTitles: ['Dune', 'Emma'],
    handedOver: true,
    canReview: true,
    myReview: null,
    ...overrides,
  };
}

function review(overrides: Partial<Review> = {}): Review {
  return {
    id: 'r1',
    rating: 4,
    comment: 'Lovely copy',
    reviewerName: 'Sara',
    createdAt: '2026-12-06T10:00:00Z',
    ...overrides,
  };
}

function renderLeaveReview() {
  return render(
    <MemoryRouter initialEntries={[`/exchanges/${EX}/review`]}>
      <Routes>
        <Route path="/exchanges/:exchangeId/review" element={<LeaveReview />} />
      </Routes>
    </MemoryRouter>,
  );
}

beforeEach(() => {
  vi.resetAllMocks();
});

describe('LeaveReview', () => {
  it('posts a star rating and trimmed comment, then shows the review', async () => {
    api.getExchangeReviews.mockResolvedValue({ targets: [target()] });
    api.leaveReview.mockResolvedValue(review({ rating: 4, comment: 'Lovely copy', reviewerName: 'You' }));
    const user = userEvent.setup();
    renderLeaveReview();

    expect(await screen.findByRole('heading', { name: 'Ali' })).toBeInTheDocument();
    expect(screen.getByText(/Dune, Emma/)).toBeInTheDocument();
    await user.click(screen.getByLabelText(/4 stars/));
    await user.type(screen.getByLabelText('Comment (optional)'), '  Lovely copy  ');
    await user.click(screen.getByRole('button', { name: 'Post review' }));

    await waitFor(() =>
      expect(api.leaveReview).toHaveBeenCalledWith(EX, { transferId: 't1', rating: 4, comment: 'Lovely copy' }),
    );
    expect(await screen.findByText('Thanks! Your review of Ali is posted.')).toBeInTheDocument();
    expect(screen.queryByRole('button', { name: 'Post review' })).not.toBeInTheDocument();
    expect(screen.getByText('4 out of 5 stars')).toBeInTheDocument();
  });

  it('asks for a rating before posting', async () => {
    api.getExchangeReviews.mockResolvedValue({ targets: [target()] });
    const user = userEvent.setup();
    renderLeaveReview();
    await user.click(await screen.findByRole('button', { name: 'Post review' }));
    expect(screen.getByText('Choose a rating from 1 to 5 stars.')).toBeInTheDocument();
    expect(api.leaveReview).not.toHaveBeenCalled();
  });

  it('blocks a comment over 500 characters', async () => {
    api.getExchangeReviews.mockResolvedValue({ targets: [target()] });
    const user = userEvent.setup();
    renderLeaveReview();
    const box = await screen.findByLabelText('Comment (optional)');
    await user.click(box);
    await user.paste('x'.repeat(501));
    expect(screen.getByText('501/500')).toBeInTheDocument();
    expect(screen.getByRole('button', { name: 'Post review' })).toBeDisabled();
  });

  it('explains when a book has not changed hands yet, and shows reviews already left', async () => {
    api.getExchangeReviews.mockResolvedValue({
      targets: [
        target({ transferId: 't1', readerName: 'Noor', handedOver: false, canReview: false }),
        target({ transferId: 't2', readerName: 'Ali', canReview: false, myReview: review({ rating: 5 }) }),
      ],
    });
    renderLeaveReview();
    expect(
      await screen.findByText('You can review Noor once a book has changed hands between you.'),
    ).toBeInTheDocument();
    expect(screen.getByText('5 out of 5 stars')).toBeInTheDocument();
    expect(screen.queryByRole('button', { name: 'Post review' })).not.toBeInTheDocument();
  });

  it('shows the server message when posting fails', async () => {
    api.getExchangeReviews.mockResolvedValue({ targets: [target()] });
    api.leaveReview.mockRejectedValue(
      new ApiError(409, 'CONFLICT', 'You have already reviewed Ali for this exchange.'),
    );
    const user = userEvent.setup();
    renderLeaveReview();
    await user.click(await screen.findByLabelText(/5 stars/));
    await user.click(screen.getByRole('button', { name: 'Post review' }));
    expect(await screen.findByText('You have already reviewed Ali for this exchange.')).toBeInTheDocument();
  });

  it('says so when you are not part of the exchange', async () => {
    api.getExchangeReviews.mockRejectedValue(new ApiError(404, 'NOT_FOUND', 'Exchange not found.'));
    renderLeaveReview();
    expect(await screen.findByText('This exchange was not found, or you are not part of it.')).toBeInTheDocument();
  });
});

describe('ReaderReviewList', () => {
  it('shows the average and reviews, with comments as plain text', async () => {
    api.getReaderReviews.mockResolvedValue({
      items: [review({ comment: '<img src=x onerror=alert(1)>' }), review({ id: 'r2', rating: 5, comment: '' })],
      page: 1,
      pageSize: 10,
      total: 2,
      averageRating: 4.5,
    });
    render(<ReaderReviewList userId={READER} displayName="Ali" />);
    expect(await screen.findByText('4.5 from 2 reviews')).toBeInTheDocument();
    const list = screen.getByRole('list');
    expect(within(list).getAllByRole('listitem')).toHaveLength(2);
    expect(within(list).getByText('<img src=x onerror=alert(1)>')).toBeInTheDocument();
    expect(document.querySelector('img')).toBeNull();
    expect(api.getReaderReviews).toHaveBeenCalledWith(READER, { page: 1, pageSize: 10 });
  });

  it('shows a reader with no reviews neutrally', async () => {
    api.getReaderReviews.mockResolvedValue({ items: [], page: 1, pageSize: 10, total: 0, averageRating: null });
    render(<ReaderReviewList userId={READER} displayName="Noor" />);
    expect(await screen.findByText(/No reviews yet/)).toBeInTheDocument();
    expect(screen.queryByText(/out of 5 stars/)).not.toBeInTheDocument();
  });
});
