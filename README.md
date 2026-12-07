# SwapCycle-SWEN

A community platform where student readers exchange physical books through direct two-way swaps and three-person exchange cycles, so that everyone receives a book they actually want.

Course: SWEN360 – Software Design & Engineering

## Project vision

Readers accumulate books they no longer use while buying others that someone nearby already owns. Direct swaps often fail because two people do not want each other's books. SwapCycle solves this by matching readers into two-way and three-way cycles.

Example: Sara offers a mystery novel, Ali offers a travel book, and Noor offers a biography. No direct swap works between any two of them, but a three-person cycle gives each reader a book they want.

SwapCycle makes matching, agreement, and handover visible to everyone involved.

## Current stage: Phase 3, integrated application

| Area | Status |
|---|---|
| Accounts: registration, sessions, password reset, onboarding, profiles and privacy | Done |
| Listings, photos, wish lists, search and saved preferences | Done |
| Matching, direct and three-reader exchanges, proposals and reservations | Done |
| Meeting polls, handover confirmation and transfer tracking | Done |
| Exchange chat and in-app notifications | Done |
| Reviews, dispute reports and moderator resolution | Done |

### Team

- Sama Elsawaf
- Lujain Mirza
- Amna Traif
- Nujood Bahlool
- Shahad Ayman

### Not built

- Social sign-in with Google, Apple or Microsoft (the login buttons are disabled placeholders).
- Password-reset email delivery is optional and requires an external email API; without its environment settings, reset requests are logged only.

## Tech stack

- **Backend:** C++20, Drogon, PostgreSQL 16, libsodium (argon2id passwords, signed session tokens), CMake, GoogleTest, Docker
- **Frontend:** React 18, TypeScript, Vite, Tailwind CSS, React Router, Vitest
- **API contract:** [`docs/api/openapi.yaml`](docs/api/openapi.yaml) is the source of truth
- **CI:** GitHub Actions (`.github/workflows/ci.yml`) runs hygiene checks, migrations, the backend build and tests, and the frontend tests, typecheck, build and `npm audit` on every pull request

## Getting started

**New here?** Follow the step-by-step guide: [`docs/running-the-app.md`](docs/running-the-app.md). It covers installing the tools, cloning, settings, demo data, phones and troubleshooting. The short version:

Needs [Docker Desktop](https://www.docker.com/products/docker-desktop/) (running) and Node.js 20.19+ or 22.12+ (CI uses 22).

1. **Settings.** Copy `.env.example` to `.env`, then set `SESSION_SECRET` (at least 32 random characters) and
   `POSTGRES_PASSWORD`. The backend refuses to start without a secret.
   ```bash
   cp .env.example .env
   ```
2. **Database and API.** Starts PostgreSQL 16 (runs every migration on first start) and the backend on
   http://localhost:8080. The first build takes a few minutes.
   ```bash
   docker compose up -d --build
   ```
3. **Demo data (optional).** Adds Sara, Ali, Noor and a moderator, all with the password `password123`, plus books and
   wish lists that form a three-way swap. Local development only.
   ```bash
   docker compose exec -T db sh -c 'psql -U "$POSTGRES_USER" -d "$POSTGRES_DB"' < database/seeds/dev_seed.sql
   ```
4. **Frontend.** Open http://localhost:5173. Calls to `/api` are proxied to the backend.
   ```bash
   cd frontend
   npm ci
   npm run dev
   ```

Useful commands:

| Task | Command |
|---|---|
| Backend logs | `docker compose logs -f backend` |
| Stop everything (keeps data) | `docker compose down` |
| Start again with an empty database (needed after pulling a new migration) | `docker compose down -v` then `docker compose up -d --build` |
| Connect with psql or a GUI | `localhost:5433` (set `POSTGRES_HOST_PORT` in `.env` to change it) |

If you already started the stack while the duplicate `015_disputes_reviews.sql` migration was present, back up any data you need and recreate the local database with `docker compose down -v` before starting it again.

## Testing

```bash
cd frontend && npm run check                                  # typecheck + Vitest + build
cd frontend && npm audit                                      # dependency vulnerabilities
docker build backend -f backend/DockerFile --target build \
  --build-arg WARNINGS_AS_ERRORS=ON                           # compile + GoogleTest
scripts/api-smoke.sh                                          # end-to-end API checks (running backend, empty DB)
scripts/api-probe.sh                                          # abuse and edge-case probes
```

See [`docs/testing.md`](docs/testing.md) for the full test plan, including the sanitizer build.

## Repository layout

```
backend/     Drogon API (src/common, src/middleware, src/modules/*, src/jobs, tests)
frontend/    React app (src/api, components, context, hooks, pages, utils)
database/    Numbered SQL migrations (never edit a merged one; add a new number)
docs/        API spec, requirements, design system, architecture, sprints, minutes
scripts/     API smoke and probe scripts
```

## Team rules

- Work on a feature branch and open a pull request; never push to `main`.
- PR titles start with the author's name and student ID.
- Only change files in your own area; explain any change to a shared file in the PR.
- Never commit secrets or `.env` files. Configuration comes from the environment.

## Key design decisions

1. Book descriptions are modelled separately from physical copies, so different editions and conditions match correctly.
2. Matching searches only cycles of length two or three and avoids duplicate proposals.
3. Reservations use database transactions and expiry, so one copy cannot join two confirmed exchanges.
4. Each physical transfer is recorded separately, because handing over books cannot be atomic.
5. Contact and meeting details are visible only to exchange participants.
6. Matching is explainable, and new readers are never penalised for having no history.
