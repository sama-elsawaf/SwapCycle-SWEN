# High-Level Architecture

SwapCycle is a three-tier application with background jobs and private file storage:

```mermaid
flowchart LR
    Reader[Reader or moderator]
    UI[React and TypeScript frontend]
    Controllers[Drogon controllers]
    Filters[Authentication, role and participant filters]
    Services[Application services]
    Repositories[PostgreSQL repositories]
    DB[(PostgreSQL)]
    Jobs[Matching, expiry and overdue-handover jobs]
    Files[Private photo and dispute-evidence storage]
    Bridges[Notification bridges]

    Reader --> UI --> Controllers
    Controllers --> Filters --> Services
    Services --> Repositories --> DB
    Jobs --> Services
    Services --> Bridges --> DB
    Services <--> Files
```

## Layers and modules

- **Frontend:** React pages, reusable components, API clients and hooks. Session cookies are HTTP-only; the client does not store bearer tokens.
- **HTTP/API:** Drogon controllers translate requests and responses. Authentication, role and exchange-participant filters enforce access before protected operations reach services.
- **Application services:** Accounts, catalog, wish-list/search, matching, exchange, handover, messaging, notifications, reviews and disputes/moderation modules own business rules.
- **Persistence:** Repository interfaces separate services from PostgreSQL implementations. Database constraints and transactions protect reservations, transfers, reviews and dispute state.
- **Background work:** Matching discovers cycles, expiry releases unanswered proposals, and overdue handovers open disputes.
- **Private files:** Book photos and dispute evidence are stored outside the public web root.

## Exchange and handover sequence

```mermaid
sequenceDiagram
    actor Reader
    participant UI as React frontend
    participant API as Drogon controller and filters
    participant Exchange as Exchange service
    participant Repo as Exchange repository
    participant DB as PostgreSQL
    participant Notice as Notification bridge
    participant Handover as Handover service
    participant HandoverRepo as Handover repository

    Reader->>UI: Propose exchange
    UI->>API: POST exchange (session cookie)
    API->>Exchange: Validate identity and request
    Exchange->>Repo: Create proposal and reservations
    Repo->>DB: Commit proposal, participants and held copies
    DB-->>Repo: Created
    Repo-->>Exchange: Exchange view
    Exchange->>Notice: Notify participants
    Notice->>DB: Store in-app notifications
    API-->>UI: Proposal response
    Reader->>UI: Accept proposal
    UI->>API: POST accept
    API->>Exchange: Record participant response
    Exchange->>Repo: Activate when all have accepted
    Repo->>DB: Persist active exchange
    Reader->>UI: Confirm a book handover
    UI->>API: Submit transfer code
    API->>Handover: Validate transfer and code
    Handover->>HandoverRepo: Complete transfer
    HandoverRepo->>DB: Record completed transfer
    DB-->>HandoverRepo: Updated transfer state
    HandoverRepo-->>Handover: Updated handover state
    Handover-->>API: Updated handover state
    API-->>UI: Updated handover state
```
