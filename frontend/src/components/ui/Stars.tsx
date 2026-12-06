/** A star rating shown as text: "★★★★☆" for sighted readers, "4 out of 5 stars" for screen readers. */
export default function Stars({ rating, className = '' }: { rating: number; className?: string }) {
  const whole = Math.max(0, Math.min(5, Math.round(rating)));
  return (
    <span className={`whitespace-nowrap ${className}`}>
      <span aria-hidden="true" className="text-rose-deep">
        {'★'.repeat(whole)}
        <span className="text-slate">{'☆'.repeat(5 - whole)}</span>
      </span>
      <span className="sr-only">{`${rating} out of 5 stars`}</span>
    </span>
  );
}
