import { useState, type FormEvent } from 'react';
import { Link, Navigate, useNavigate, useParams } from 'react-router-dom';

import Button from '../../components/ui/Button';
import Input from '../../components/ui/Input';
import { useAuth } from '../../hooks/useAuth';
import type { SocialProvider } from '../../types';
import { errorMessage, isNotFound } from '../../utils/errors';
import { homeFor } from '../../utils/navigation';
import { validateDisplayName, validateEmail } from '../../utils/validation';
import { Alert, BackLink, linkClass } from '../PageParts';

export const SOCIAL_PROVIDER_NAMES: Record<SocialProvider, string> = {
  google: 'Google',
  microsoft: 'Microsoft',
  apple: 'Apple',
};

function isProvider(value: string): value is SocialProvider {
  return value in SOCIAL_PROVIDER_NAMES;
}

/**
 * Demo only. Stands in for the Google, Microsoft or Apple sign-in screen: nothing is sent to the provider,
 * and the server (in mock mode) signs in whoever types an email. Replace with the real provider redirect later.
 */
export default function SocialSignIn() {
  const { provider = '' } = useParams();
  const { socialSignIn } = useAuth();
  const navigate = useNavigate();
  const [email, setEmail] = useState('');
  const [displayName, setDisplayName] = useState('');
  const [fieldErrors, setFieldErrors] = useState<{ email?: string; displayName?: string }>({});
  const [formError, setFormError] = useState<string>();
  const [submitting, setSubmitting] = useState(false);

  if (!isProvider(provider)) return <Navigate to="/login" replace />;
  const name = SOCIAL_PROVIDER_NAMES[provider];

  async function handleSubmit(event: FormEvent) {
    event.preventDefault();
    const errors = { email: validateEmail(email), displayName: validateDisplayName(displayName) };
    setFieldErrors(errors);
    setFormError(undefined);
    if (errors.email || errors.displayName) return;

    setSubmitting(true);
    try {
      const user = await socialSignIn(provider as SocialProvider, { email: email.trim(), displayName: displayName.trim() });
      navigate(homeFor(user), { replace: true });
    } catch (error) {
      if (isNotFound(error)) {
        setFormError(`Sign-in with ${name} is not available right now. Log in with your email and password instead.`);
      } else {
        setFormError(errorMessage(error));
      }
      setSubmitting(false);
    }
  }

  return (
    <main className="mx-auto w-full max-w-md px-4 py-8">
      <BackLink to="/login" label="Back to log in" />
      <h1 className="mt-2 font-display text-3xl font-bold text-navy">Continue with {name}</h1>
      <div className="mt-4">
        <Alert tone="info">
          Demo sign-in. This is a stand-in for the real {name} screen: nothing is sent to {name}. Type any email and
          name to sign in, and use the same email next time to come back to the same account.
        </Alert>
      </div>
      <form onSubmit={handleSubmit} noValidate className="mt-6 space-y-4">
        <Input
          label={`${name} email`}
          type="email"
          name="email"
          autoComplete="off"
          value={email}
          onChange={(event) => setEmail(event.target.value)}
          error={fieldErrors.email}
        />
        <Input
          label="Name"
          name="displayName"
          autoComplete="off"
          value={displayName}
          onChange={(event) => setDisplayName(event.target.value)}
          error={fieldErrors.displayName}
          hint="Used only when this is your first time."
        />
        {formError && <Alert tone="error">{formError}</Alert>}
        <Button type="submit" fullWidth loading={submitting}>
          Continue
        </Button>
      </form>
      <p className="mt-6 text-center text-navy">
        Prefer a password?{' '}
        <Link to="/login" className={linkClass}>
          Log in
        </Link>
      </p>
    </main>
  );
}
