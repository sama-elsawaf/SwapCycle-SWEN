import { useEffect, useMemo, useRef, useState, type KeyboardEvent } from 'react';
import { useParams } from 'react-router-dom';

import { MAX_MESSAGE_LENGTH, listMessages, sendMessage } from '../../api/chat';
import type { ChatMessage } from '../../api/chat';
import { getExchange } from '../../api/proposals';
import Button from '../../components/ui/Button';
import Card from '../../components/ui/Card';
import { useAsync } from '../../hooks/useAsync';
import { useAuth } from '../../hooks/useAuth';
import { errorMessage, isNotFound } from '../../utils/errors';
import { Alert, BackLink, EmptyState, LoadingState, PageHeading } from '../PageParts';

/** How often the chat looks for new messages while the page is open and visible. */
const POLL_MS = 5000;
/** The server returns at most this many messages per page. */
const PAGE_SIZE = 50;
/** Same list as the server: finished and cancelled exchanges are read-only. */
const OPEN_STATUSES: readonly string[] = ['PROPOSED', 'ACTIVE', 'PARTIALLY_COMPLETED', 'DISPUTED'];
/** Within this many pixels of the bottom counts as "reading the newest messages". */
const STICK_TO_BOTTOM_PX = 80;

/** The chat of one exchange. Only people in the exchange can open it. */
export default function ExchangeChat() {
  const { exchangeId = '' } = useParams();
  const { user } = useAuth();
  const exchange = useAsync(() => getExchange(exchangeId), [exchangeId]);
  const messages = useAsync(() => listMessages(exchangeId, { pageSize: PAGE_SIZE }), [exchangeId]);
  const [text, setText] = useState('');
  const [sending, setSending] = useState(false);
  const [sendError, setSendError] = useState<string>();
  const sendingNow = useRef(false);
  const log = useRef<HTMLDivElement>(null);
  const wasAtBottom = useRef(true);
  const reloadMessages = messages.reload;

  // Look for new messages every few seconds, but not while the tab is hidden.
  useEffect(() => {
    const timer = window.setInterval(() => {
      if (document.visibilityState === 'visible') reloadMessages();
    }, POLL_MS);
    return () => window.clearInterval(timer);
  }, [reloadMessages]);

  // The server sends newest first; people read oldest first.
  const ordered = useMemo(() => [...(messages.data?.items ?? [])].reverse(), [messages.data]);

  // Follow new messages, unless the reader scrolled up to read older ones.
  useEffect(() => {
    const element = log.current;
    if (element && wasAtBottom.current) element.scrollTop = element.scrollHeight;
  }, [ordered.length]);

  if (exchange.loading && !exchange.data) return <LoadingState label="Loading chat…" />;
  if (!exchange.data) {
    return isNotFound(exchange.error) ? (
      <EmptyState title="Chat not found">It may not exist, or you may not be part of this exchange.</EmptyState>
    ) : (
      <Alert tone="error">{errorMessage(exchange.error)}</Alert>
    );
  }

  const open = OPEN_STATUSES.includes(exchange.data.status);
  const others = exchange.data.participants
    .filter((participant) => participant.user.id !== user?.id)
    .map((participant) => participant.user.displayName)
    .join(', ');
  // Count characters, not bytes, the same way the server does.
  const length = Array.from(text.trim()).length;
  const tooLong = length > MAX_MESSAGE_LENGTH;
  const canSend = open && !sending && length >= 1 && !tooLong;

  async function send() {
    if (!canSend || sendingNow.current) return;
    sendingNow.current = true;
    setSending(true);
    setSendError(undefined);
    try {
      const message = await sendMessage(exchangeId, text);
      wasAtBottom.current = true; // Show what you just wrote.
      messages.setData((current) =>
        current ? { ...current, items: [message, ...current.items], total: current.total + 1 } : current,
      );
      setText('');
      // Also asks the server, and makes any check already on its way count for nothing.
      reloadMessages();
    } catch (failure) {
      setSendError(errorMessage(failure));
      exchange.reload(); // The exchange may have been closed in the meantime.
    } finally {
      sendingNow.current = false;
      setSending(false);
    }
  }

  function onKeyDown(event: KeyboardEvent<HTMLTextAreaElement>) {
    if (event.key === 'Enter' && !event.shiftKey && !event.nativeEvent.isComposing) {
      event.preventDefault();
      void send();
    }
  }

  function onScroll() {
    const element = log.current;
    if (element) {
      wasAtBottom.current = element.scrollHeight - element.scrollTop - element.clientHeight < STICK_TO_BOTTOM_PX;
    }
  }

  function renderMessage(message: ChatMessage) {
    return (
      <li key={message.id} className={`flex ${message.mine ? 'justify-end' : 'justify-start'}`}>
        <div className={`max-w-[85%] rounded-card px-4 py-2 ${message.mine ? 'bg-pink-light' : 'border border-soft bg-white'}`}>
          <p className="text-xs font-semibold text-slate">{message.mine ? 'You' : message.senderName}</p>
          {/* Plain text only: React escapes it, so markup in a message is shown as typed. */}
          <p className="whitespace-pre-wrap break-words text-navy">{message.body}</p>
          <time dateTime={message.createdAt} className="mt-1 block text-xs text-slate">
            {new Date(message.createdAt).toLocaleString()}
          </time>
        </div>
      </li>
    );
  }

  return (
    <div className="mx-auto max-w-2xl space-y-4">
      <BackLink to={`/exchanges/${exchangeId}`} label="Back to the exchange" />
      <PageHeading title="Chat" subtitle={others ? `With ${others}` : undefined} />
      <Alert tone="info">Please do not share your home address. Agree a public place on campus to meet.</Alert>
      {!open && <Alert tone="info">This exchange is closed, so the chat is read-only.</Alert>}

      <Card>
        {messages.loading && !messages.data && <LoadingState label="Loading messages…" />}
        {!messages.loading && !messages.data && messages.error !== undefined && (
          <Alert tone="error">{errorMessage(messages.error)}</Alert>
        )}
        {messages.data && (
          <div
            ref={log}
            onScroll={onScroll}
            role="log"
            aria-label="Messages"
            aria-live="polite"
            className="max-h-[60vh] overflow-y-auto pr-1"
          >
            {messages.data.total > messages.data.items.length && (
              <p className="mb-3 text-center text-sm text-slate">Showing the latest {messages.data.items.length} messages.</p>
            )}
            {ordered.length === 0 ? (
              <p className="py-6 text-center text-slate">No messages yet. Say hello!</p>
            ) : (
              <ul className="space-y-3">{ordered.map(renderMessage)}</ul>
            )}
          </div>
        )}
        {messages.data && messages.error !== undefined && (
          <p role="status" className="mt-2 text-sm text-slate">
            Could not refresh just now. Trying again…
          </p>
        )}
      </Card>

      {open && (
        <div role="group" aria-label="Write a message" className="space-y-2">
          <label htmlFor="chat-message" className="sr-only">
            Message
          </label>
          <textarea
            id="chat-message"
            rows={3}
            value={text}
            placeholder="Write a message…"
            onChange={(event) => setText(event.target.value)}
            onKeyDown={onKeyDown}
            aria-describedby="chat-hint"
            className="w-full rounded-card border border-soft bg-white px-4 py-3 text-navy placeholder:text-slate focus:outline-none focus-visible:ring-2 focus-visible:ring-rose-deep"
          />
          <div className="flex flex-wrap items-center justify-between gap-3">
            <p id="chat-hint" className={`text-sm ${tooLong ? 'font-medium text-danger' : 'text-slate'}`}>
              {length}/{MAX_MESSAGE_LENGTH} · Enter to send, Shift+Enter for a new line
            </p>
            <Button variant="primary" loading={sending} disabled={!canSend} onClick={() => void send()}>
              Send
            </Button>
          </div>
          {sendError && <Alert tone="error">{sendError}</Alert>}
        </div>
      )}
    </div>
  );
}
