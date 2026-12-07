# High-level architecture

# High-Level Architecture

SwapCycle is a three-tier web application:

- **Frontend:** React, TypeScript and Vite provide the reader-facing pages and call only the backend API.
- **API:** C++20 with Drogon validates requests, enforces session and participant authorization, and runs exchange jobs.
- **Database:** PostgreSQL stores users, listings, wishes, matches, exchanges, handovers, chat and notifications.

The main data flow is browser -> Drogon controller -> service -> repository -> PostgreSQL. File uploads are stored outside the API container. Authentication uses an HTTP-only cookie, and service-layer code is isolated behind interfaces so it can be tested with fake repositories.
