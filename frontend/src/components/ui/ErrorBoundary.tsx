import { Component, type ErrorInfo, type ReactNode } from 'react';

import Button from './Button';

interface Props {
  children: ReactNode;
}

interface State {
  hasError: boolean;
}

/**
 * Catches errors thrown while rendering so the reader sees a friendly message
 * instead of a blank page. It never shows the error itself, because details
 * could reveal how the app works; they go to the developer console in dev only.
 */
export default class ErrorBoundary extends Component<Props, State> {
  state: State = { hasError: false };

  static getDerivedStateFromError(): State {
    return { hasError: true };
  }

  componentDidCatch(error: Error, info: ErrorInfo) {
    if (import.meta.env.DEV) console.error(error, info.componentStack);
  }

  render() {
    if (!this.state.hasError) return this.props.children;

    return (
      <main role="alert" className="mx-auto flex min-h-screen max-w-md flex-col items-center justify-center px-6 text-center">
        <h1 className="font-display text-3xl font-bold text-navy">Something went wrong</h1>
        <p className="mt-3 text-slate">
          Sorry about that. Please reload the page. If it keeps happening, try again a little later.
        </p>
        <Button className="mt-6" onClick={() => window.location.reload()}>
          Reload the page
        </Button>
      </main>
    );
  }
}
