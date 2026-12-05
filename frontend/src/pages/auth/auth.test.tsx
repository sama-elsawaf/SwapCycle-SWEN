import { render, screen, waitFor } from '@testing-library/react';
import userEvent from '@testing-library/user-event';
import { MemoryRouter, Route, Routes } from 'react-router-dom';
import { beforeEach, describe, expect, it, vi } from 'vitest';

import * as authApi from '../../api/auth';
import { AuthProvider } from '../../context/AuthContext';
import { resetMeetingAreasCache } from '../../hooks/useMeetingAreas';
import { apiError, makeUser } from '../../utils/testHelpers';
import Login from './Login';
import Onboarding from './Onboarding';
import Register from './Register';
import SocialSignIn from './SocialSignIn';

vi.mock('../../api/auth', () => ({
  getCurrentUser: vi.fn(),
  login: vi.fn(),
  register: vi.fn(),
  socialSignIn: vi.fn(),
  logout: vi.fn(),
  updateProfile: vi.fn(),
  listMeetingAreas: vi.fn(),
}));

const api = vi.mocked(authApi);

function renderAt(path: string, state?: unknown) {
  return render(
    <MemoryRouter initialEntries={[{ pathname: path, state }]}>
      <AuthProvider>
        <Routes>
          <Route path="/login" element={<Login />} />
          <Route path="/register" element={<Register />} />
          <Route path="/auth/:provider" element={<SocialSignIn />} />
          <Route path="/onboarding" element={<Onboarding />} />
          <Route path="/home" element={<p>home page</p>} />
          <Route path="/books/new" element={<p>add book page</p>} />
          <Route path="/my-books" element={<p>my books page</p>} />
        </Routes>
      </AuthProvider>
    </MemoryRouter>,
  );
}

beforeEach(() => {
  vi.clearAllMocks();
  resetMeetingAreasCache();
  api.getCurrentUser.mockRejectedValue(apiError(401, 'UNAUTHORIZED', 'Please log in.'));
  api.listMeetingAreas.mockResolvedValue([
    { id: 1, name: 'Main Library' },
    { id: 2, name: 'Student Union' },
  ]);
});

describe('Login', () => {
  it('validates before calling the server', async () => {
    renderAt('/login');
    await userEvent.click(screen.getByRole('button', { name: 'Log In' }));
    expect(screen.getByText('Enter your email address.')).toBeInTheDocument();
    expect(screen.getByText('Enter your password.')).toBeInTheDocument();
    expect(api.login).not.toHaveBeenCalled();
  });

  it('clears a field error as soon as the reader fixes that field', async () => {
    renderAt('/login');
    await userEvent.click(screen.getByRole('button', { name: 'Log In' }));
    await userEvent.type(screen.getByPlaceholderText('Email'), 's');
    expect(screen.queryByText('Enter your email address.')).not.toBeInTheDocument();
    expect(screen.getByText('Enter your password.')).toBeInTheDocument();
  });

  it('shows the generic server message on bad credentials', async () => {
    api.login.mockRejectedValue(apiError(401, 'UNAUTHORIZED', 'Invalid email or password'));
    renderAt('/login');
    await userEvent.type(screen.getByLabelText('Email'), 'sara@example.com');
    await userEvent.type(screen.getByLabelText('Password'), 'wrong-password');
    await userEvent.click(screen.getByRole('button', { name: 'Log In' }));
    expect(await screen.findByRole('alert')).toHaveTextContent('Invalid email or password');
  });

  it('returns to the page the reader came from', async () => {
    api.login.mockResolvedValue(makeUser());
    renderAt('/login', { from: '/my-books' });
    await userEvent.type(screen.getByLabelText('Email'), 'sara@example.com');
    await userEvent.type(screen.getByLabelText('Password'), 'password123');
    await userEvent.click(screen.getByRole('button', { name: 'Log In' }));
    expect(await screen.findByText('my books page')).toBeInTheDocument();
    expect(api.login).toHaveBeenCalledWith({ email: 'sara@example.com', password: 'password123' });
  });

  it('never follows an off-site return path', async () => {
    api.login.mockResolvedValue(makeUser());
    renderAt('/login', { from: '//evil.example/phish' });
    await userEvent.type(screen.getByLabelText('Email'), 'sara@example.com');
    await userEvent.type(screen.getByLabelText('Password'), 'password123');
    await userEvent.click(screen.getByRole('button', { name: 'Log In' }));
    expect(await screen.findByText('home page')).toBeInTheDocument();
  });

  it('toggles password visibility with an accessible button', async () => {
    renderAt('/login');
    const password = screen.getByLabelText('Password');
    expect(password).toHaveAttribute('type', 'password');
    await userEvent.click(screen.getByRole('button', { name: 'Show password' }));
    expect(password).toHaveAttribute('type', 'text');
    expect(screen.getByRole('button', { name: 'Hide password' })).toHaveAttribute('aria-pressed', 'true');
  });

  it('links the Google, Apple and Microsoft buttons to the demo sign-in', () => {
    renderAt('/login');
    expect(screen.getByRole('link', { name: 'Continue with Google' })).toHaveAttribute('href', '/auth/google');
    expect(screen.getByRole('link', { name: 'Continue with Apple' })).toHaveAttribute('href', '/auth/apple');
    expect(screen.getByRole('link', { name: 'Continue with Microsoft' })).toHaveAttribute('href', '/auth/microsoft');
  });
});

describe('SocialSignIn (demo)', () => {
  it('says it is a demo and signs in with the typed email', async () => {
    api.socialSignIn.mockResolvedValue(makeUser({ onboardingCompleted: true }));
    renderAt('/auth/google');
    expect(screen.getByRole('heading', { name: 'Continue with Google' })).toBeInTheDocument();
    expect(screen.getByText(/nothing is sent to Google/)).toBeInTheDocument();

    await userEvent.type(screen.getByLabelText('Google email'), 'sara@example.com');
    await userEvent.type(screen.getByLabelText('Name'), 'Sara');
    await userEvent.click(screen.getByRole('button', { name: 'Continue' }));

    await waitFor(() =>
      expect(api.socialSignIn).toHaveBeenCalledWith('google', { email: 'sara@example.com', displayName: 'Sara' }),
    );
    expect(await screen.findByText('home page')).toBeInTheDocument();
  });

  it('sends a first-time reader to onboarding', async () => {
    api.socialSignIn.mockResolvedValue(makeUser({ onboardingCompleted: false }));
    renderAt('/auth/apple');
    await userEvent.type(screen.getByLabelText('Apple email'), 'new@example.com');
    await userEvent.type(screen.getByLabelText('Name'), 'Newcomer');
    await userEvent.click(screen.getByRole('button', { name: 'Continue' }));
    expect(await screen.findByRole('heading', { name: /interests|reading/i })).toBeInTheDocument();
  });

  it('checks the fields before calling the server', async () => {
    renderAt('/auth/microsoft');
    await userEvent.click(screen.getByRole('button', { name: 'Continue' }));
    expect(screen.getByText('Enter your email address.')).toBeInTheDocument();
    expect(api.socialSignIn).not.toHaveBeenCalled();
  });

  it('says so when sign-in with a provider is switched off on the server', async () => {
    api.socialSignIn.mockRejectedValue(apiError(404, 'NOT_FOUND', 'Not found.'));
    renderAt('/auth/google');
    await userEvent.type(screen.getByLabelText('Google email'), 'sara@example.com');
    await userEvent.type(screen.getByLabelText('Name'), 'Sara');
    await userEvent.click(screen.getByRole('button', { name: 'Continue' }));
    expect(await screen.findByRole('alert')).toHaveTextContent('not available right now');
  });

  it('shows the server message when the email belongs to a password account', async () => {
    api.socialSignIn.mockRejectedValue(
      apiError(409, 'CONFLICT', 'An account with this email already exists. Log in the way you signed up.'),
    );
    renderAt('/auth/google');
    await userEvent.type(screen.getByLabelText('Google email'), 'sara@example.com');
    await userEvent.type(screen.getByLabelText('Name'), 'Sara');
    await userEvent.click(screen.getByRole('button', { name: 'Continue' }));
    expect(await screen.findByRole('alert')).toHaveTextContent('already exists');
  });

  it('sends an unknown provider back to log in', () => {
    renderAt('/auth/facebook');
    expect(screen.getByRole('heading', { name: 'Welcome Back' })).toBeInTheDocument();
  });
});

describe('Register', () => {
  it('checks the password length and then creates the account', async () => {
    api.register.mockResolvedValue(makeUser({ onboardingCompleted: false }));
    renderAt('/register');
    await userEvent.type(screen.getByLabelText('Display name'), 'Sara');
    await userEvent.type(screen.getByLabelText('Email'), 'sara@example.com');
    await userEvent.type(screen.getByLabelText('Date of birth'), '2000-01-15');
    await userEvent.type(screen.getByLabelText('Password'), 'short');
    await userEvent.click(screen.getByRole('button', { name: 'Sign Up' }));
    expect(screen.getByText('Password must be at least 8 characters.')).toBeInTheDocument();
    expect(api.register).not.toHaveBeenCalled();

    await userEvent.type(screen.getByLabelText('Password'), '-and-longer');
    await userEvent.click(screen.getByRole('button', { name: 'Sign Up' }));
    await waitFor(() =>
      expect(api.register).toHaveBeenCalledWith({
        displayName: 'Sara',
        email: 'sara@example.com',
        password: 'short-and-longer',
        dateOfBirth: '2000-01-15',
      }),
    );
  });
});

describe('Onboarding', () => {
  it('saves interests, meeting area and privacy, then offers next steps', async () => {
    api.getCurrentUser.mockResolvedValue(makeUser({ onboardingCompleted: false }));
    api.updateProfile.mockResolvedValue(makeUser({ onboardingCompleted: true }));
    renderAt('/onboarding');

    await userEvent.click(await screen.findByRole('button', { name: 'Fiction' }));
    await userEvent.click(screen.getByRole('button', { name: 'Science' }));
    await userEvent.click(screen.getByRole('button', { name: 'Science' }));
    expect(screen.getByRole('button', { name: 'Fiction' })).toHaveAttribute('aria-pressed', 'true');
    expect(screen.getByRole('button', { name: 'Science' })).toHaveAttribute('aria-pressed', 'false');

    await screen.findByRole('option', { name: 'Student Union' });
    await userEvent.selectOptions(screen.getByLabelText('Preferred Meeting Area'), '2');
    expect(screen.getByRole('progressbar')).toHaveAttribute('aria-valuenow', '1');
    await userEvent.click(screen.getByRole('button', { name: /Next/ }));

    await userEvent.click(screen.getByLabelText('Show my reading interests'));
    await userEvent.click(screen.getByRole('button', { name: /Save and continue/ }));

    await waitFor(() =>
      expect(api.updateProfile).toHaveBeenCalledWith({
        interests: ['FICTION'],
        meetingAreaId: 2,
        privacy: { showMeetingArea: true, showInterests: false },
        onboardingCompleted: true,
      }),
    );
    await userEvent.click(await screen.findByRole('button', { name: 'List a book' }));
    expect(screen.getByText('add book page')).toBeInTheDocument();
  });
});
