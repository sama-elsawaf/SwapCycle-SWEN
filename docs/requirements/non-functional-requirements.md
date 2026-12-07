# non-functional-requirements

# Non-Functional Requirements

- **Usability:** The responsive interface provides clear validation, loading, empty and error states.
- **Security:** Passwords are hashed; session cookies are HTTP-only and revocable; server endpoints enforce authorization.
- **Privacy:** Private profile fields and exact meeting locations are exposed only to authorized readers.
- **Reliability:** Database constraints protect copy reservations, unique messages, notifications and handover states.
- **Maintainability:** Frontend and backend modules use typed contracts and separated controllers, services and repositories.
- **Performance:** Matching and search use database indexes and bounded pagination.
- **Availability:** Docker Compose runs PostgreSQL and the API consistently across development machines.
