import { NavLink } from 'react-router-dom';

const link =
  'rounded-full px-4 py-2 text-sm font-semibold focus-visible:outline focus-visible:outline-2 ' +
  'focus-visible:outline-offset-2 focus-visible:outline-rose-deep';

/** The three steps of a handover, as links, so a reader can move between them. */
export default function HandoverNav({ exchangeId }: { exchangeId: string }) {
  const steps = [
    { to: `/exchanges/${exchangeId}/meeting`, label: '1. Meeting place' },
    { to: `/exchanges/${exchangeId}/meeting/times`, label: '2. Time' },
    { to: `/exchanges/${exchangeId}/handover`, label: '3. Hand over' },
  ];
  return (
    <nav aria-label="Handover steps" className="mb-6 flex flex-wrap gap-2">
      {steps.map((step) => (
        <NavLink
          key={step.to}
          to={step.to}
          end
          className={({ isActive }) =>
            `${link} ${isActive ? 'bg-navy text-white' : 'border border-soft bg-white text-navy hover:bg-pink-light'}`
          }
        >
          {step.label}
        </NavLink>
      ))}
    </nav>
  );
}
