# AUREA multi-user: design

Approved in conversation on 2026-12-28 ("go ahead with this design and keep Oracle").

## Intent

The administrator and the employees run AUREA on different computers at the same time and share the same live data, with real accounts and the existing screens. Nothing important lives on a single PC any more.

## Where the app starts from

- C++17 / Qt 6.7.3 Widgets, about 30,000 lines, Oracle through ODBC. Not Python.
- Login is a constant in the code: `admin` and `employe`, one shared password. `employe` always opens the employee with the lowest id.
- The badge screen lists every badge, the administrator's included, and choosing one logs in without a password.
- Sessions, tasks, submissions, the access journal and settings are in a SQLite file on each PC. Attached files are copied to a local folder.
- Attendance and assignments are lists in the administrator's memory, copied to that SQLite file.
- A simulator generates activity for employees unless the app is started with `--live`.
- Every PC holds the Oracle password and connects to the database directly.

## Goals

1. One server is the only program that talks to Oracle.
2. Real accounts: administrator and employee roles, hashed passwords, expiring sessions, permissions checked on the server.
3. A change made on one PC appears on the others without a refresh.
4. "Connected" means an open, authenticated connection to the server.
5. Employees can submit work and requests; administrators get notifications, and the reverse.
6. The current `.ui` files, theme, navigation and animations stay as they are.
7. Clients recover on their own after a network cut or a server restart.

## Not goals

- No web interface, no Python rewrite, no redesign.
- No offline editing: without the server the app says so and waits.
- No access over the public internet. The target is a local network.

## What would make this a failure

- A client that can still reach the database, or a permission checked only in the interface.
- Online indicators, notifications or data that are simulated.
- Claiming a two-PC test that was not done on two PCs.

## Approaches considered

| Approach | For | Against |
|---|---|---|
| **C++/Qt server (chosen)** | Reuses the existing business classes and Oracle queries as they are; one toolchain; Qt already ships the HTTP and WebSocket parts | Qt's HTTP server module is a technical preview in 6.7 |
| Python FastAPI server | Mature web framework, named in the request | Every rule and query rewritten in a second language, then kept in step with the C++ side |
| Keep direct Oracle access and add database notifications | Fewest changes | Database password on every PC and no server-side permissions, which the request forbids |

Database: Oracle is kept, because tables, triggers and queries are written for it. PostgreSQL would be easier to install but means converting and rechecking every query.

## Design

**Server** (`Serveur/`, program `AUREA_Server`). A console program on one PC. It compiles the existing business classes with their SQL and exposes named operations, such as "add employee" or "review submission". It never accepts SQL from a client. Requests are handled one at a time in transactions, so two PCs cannot interleave a stock update.

**Client.** The existing app. The business classes keep the same public functions, but on the client they call the server instead of the database, so the screens keep working unchanged. Reads are kept in memory until the server announces a change to that data.

**Live updates.** One WebSocket per logged-in client. After each successful change the server sends a numbered event naming the data that changed. A client that misses a number, or reconnects, reloads. Change requests carry a unique id, so a retry is applied once.

**Accounts.** The administrator creates each employee's login from the employee screen with a temporary password that must be changed at first login. Passwords are stored with PBKDF2-SHA256 and a random salt. Repeated failures lock the login for a short time. The first administrator is created on the server PC from the command line; no password is in the code.

**Permissions.** Administrator: everything. Employee: own profile, own tasks, own sessions, own requests and notifications. Clients, orders, materials and production are administrator-only, as in the current interface.

**Simultaneous edits.** An edit carries the version of the record it started from. If someone else changed it meanwhile, the server refuses and the app says so.

**Requests and notifications.** A small employee form: new task, leave, hours correction. The administrator accepts or refuses. Both sides receive notifications, stored centrally and marked read.

**Badges.** The reader stays on the PC it is plugged into; the server decides who the badge belongs to. Badge login is accepted only from a PC the administrator approved. The on-screen badge list is removed from login.

**Simulator.** Not started any more.

**Attached files.** Uploaded to the server and stored in the database, with the current type and 10 MB limits checked on the server.

**Security.** Encrypted connections with a certificate created at server setup; clients accept only that certificate. The database password exists only on the server PC.

## Limits known today

- Oracle is not installed on the development PC, so nothing can be claimed as tested on Oracle until it is available.
- Several clients can be tested on one PC. The final check on separate computers needs the user.

## Left to the builder

Table names, operation names, file layout, test tooling and the order of work inside each stage.
